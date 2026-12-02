#include <iostream>
#include <unistd.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <csignal>
#include <cerrno>
#include <sys/ipc.h>
#include <sys/msg.h>
#include "ipc_config.hpp"

#include "server.hpp"
#include "worker.hpp"

using namespace std;

// Global shutdown flag
volatile sig_atomic_t shutdownRequested = 0;

// Signal handler
void handleSignal(int signal)
{
    (void)signal;
    shutdownRequested = 1;
}

// Create System V message queue
int createMessageQueue()
{
    // Generate IPC key
    key_t key = ftok(IPC_KEY_PATH, IPC_PROJECT_ID);

    if (key == -1)
    {
        perror("ftok failed");
        return -1;
    }

    // Create a new message queue
    int queueId = msgget(
        key,
        IPC_CREAT | IPC_EXCL | IPC_PERMISSIONS
    );

    if (queueId == -1)
    {
        perror("msgget failed");
        return -1;
    }

    cout << "Message Queue created successfully."
         << " Queue ID: " << queueId << endl;

    return queueId;
}

void startServer()
{
    // Block SIGINT to prevent signal race condition
    sigset_t blockSet, oldSet;

    sigemptyset(&blockSet);
    sigaddset(&blockSet, SIGINT);

    if (sigprocmask(SIG_BLOCK, &blockSet, &oldSet) == -1)
    {
        cerr << "Failed to block SIGINT." << endl;
        return;
    }

    // Configure SIGINT handler
    struct sigaction sa;

    sa.sa_handler = handleSignal;
    sigemptyset(&sa.sa_mask);
    sa.sa_flags = 0;

    if (sigaction(SIGINT, &sa, nullptr) == -1)
    {
        cerr << "Failed to configure SIGINT handler." << endl;
        sigprocmask(SIG_SETMASK, &oldSet, nullptr);
        return;
    }

    cout << "Server started. PID: " << getpid() << endl;
    // Create message queue
    int queueId = createMessageQueue();

    if (queueId == -1)
    {
        cerr << "Server failed to create message queue."
             << endl;

        sigprocmask(SIG_SETMASK, &oldSet, nullptr);
        return;
    }

    pid_t workerPids[3];
    int workerCount = 0;

    // Create three worker processes
    for (int i = 1; i <= 3; i++)
    {
        pid_t pid = fork();

        if (pid == 0)
        {
            runWorker(i, queueId);
            _exit(0);
        }
        else if (pid > 0)
        {
            workerPids[workerCount] = pid;
            workerCount++;

            cout << "Created Worker " << i
                 << " with PID: " << pid << endl;
        }
        else
        {
            cerr << "Failed to create Worker " << i << endl;
            shutdownRequested = 1;
            break;
        }
    }

    cout << "\nTotal workers created: "
         << workerCount << endl;

    cout << "Server is waiting for shutdown instructions."
         << endl;

    // Wait for SIGINT unless worker creation failed
    while (!shutdownRequested)
    {
        sigsuspend(&oldSet);
    }

    cout << "\nShutdown signal received by server." << endl;

    // Send SIGTERM to all workers
    cout << "\nStopping workers..." << endl;

    for (int i = 0; i < workerCount; i++)
    {
        if (kill(workerPids[i], SIGTERM) == -1)
        {
            cerr << "Failed to stop Worker "
                 << i + 1 << endl;
        }
    }

    // Wait for all workers to terminate
    for (int i = 0; i < workerCount; i++)
    {
        int status;

        pid_t result;

        do
        {
            result = waitpid(workerPids[i], &status, 0);
        }
        while (result == -1 && errno == EINTR);

        if (result == -1)
        {
            cerr << "Failed to wait for Worker "
                 << i + 1 << endl;
        }
        else if (WIFEXITED(status))
        {
            if (WEXITSTATUS(status) == 0)
            {
                cout << "Worker " << i + 1
                     << " exited successfully." << endl;
            }
            else
            {
                cerr << "Worker " << i + 1
                     << " exited with error code: "
                     << WEXITSTATUS(status) << endl;
            }
        }
        else if (WIFSIGNALED(status))
        {
            cerr << "Worker " << i + 1
                 << " terminated by signal: "
                 << WTERMSIG(status) << endl;
        }
    }

    cout << "\nAll workers have been stopped." << endl;
        // Remove message queue
    if (msgctl(queueId, IPC_RMID, nullptr) == -1)
    {
        perror("Failed to remove message queue");
    }
    else
    {
        cout << "Message Queue removed successfully." << endl;
    }
    cout << "Server shutdown complete." << endl;

    // Restore original signal mask
    sigprocmask(SIG_SETMASK, &oldSet, nullptr);
}
