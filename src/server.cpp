
#include <iostream>
#include <unistd.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <sys/ipc.h>
#include <sys/msg.h>
#include <sys/shm.h>
#include <csignal>
#include <cerrno>

#include "server.hpp"
#include "worker.hpp"
#include "ipc_config.hpp"
#include "shared_memory.hpp"
#include "semaphore.hpp"

using namespace std;

volatile sig_atomic_t shutdownRequested = 0;

void handleSignal(int signal)
{
    (void)signal;
    shutdownRequested = 1;
}

int createMessageQueue()
{
    key_t key = ftok(IPC_KEY_PATH, IPC_PROJECT_ID);

    if (key == -1)
    {
        perror("ftok failed");
        return -1;
    }

    int queueId = msgget(
        key,
        IPC_CREAT | IPC_EXCL | IPC_PERMISSIONS
    );

    if (queueId == -1)
    {
        perror("msgget failed");
        return -1;
    }

    cout << "Message Queue created. ID: "
         << queueId << endl;

    return queueId;
}

void startServer()
{
    shutdownRequested = 0;

    sigset_t blockSet, oldSet;
    sigemptyset(&blockSet);
    sigaddset(&blockSet, SIGINT);

    if (sigprocmask(SIG_BLOCK, &blockSet, &oldSet) == -1)
    {
        perror("Failed to block SIGINT");
        return;
    }

    struct sigaction sa{};
    sa.sa_handler = handleSignal;
    sigemptyset(&sa.sa_mask);
    sa.sa_flags = 0;

    if (sigaction(SIGINT, &sa, nullptr) == -1)
    {
        perror("Failed to configure SIGINT handler");
        sigprocmask(SIG_SETMASK, &oldSet, nullptr);
        return;
    }

    cout << "Server started. PID: " << getpid() << endl;

    int queueId = createMessageQueue();

    if (queueId == -1)
    {
        sigprocmask(SIG_SETMASK, &oldSet, nullptr);
        return;
    }

    int shmid = createSharedMemory();

    if (shmid == -1)
    {
        msgctl(queueId, IPC_RMID, nullptr);
        sigprocmask(SIG_SETMASK, &oldSet, nullptr);
        return;
    }

    SharedMemoryData *sharedData = attachSharedMemory(shmid);

    if (sharedData == nullptr)
    {
        shmctl(shmid, IPC_RMID, nullptr);
        msgctl(queueId, IPC_RMID, nullptr);
        sigprocmask(SIG_SETMASK, &oldSet, nullptr);
        return;
    }

    sharedData->jobCount = 0;

    for (int i = 0; i < MAX_WORKERS; i++)
    {
        sharedData->workers[i].workerId = i + 1;
        sharedData->workers[i].pid = 0;
        sharedData->workers[i].status = WORKER_IDLE;
        sharedData->workers[i].currentJobId = 0;
        sharedData->workers[i].completedJobs = 0;
    }

    int semid = createSemaphore();

    if (semid == -1)
    {
        detachSharedMemory(sharedData);
        shmctl(shmid, IPC_RMID, nullptr);
        msgctl(queueId, IPC_RMID, nullptr);
        sigprocmask(SIG_SETMASK, &oldSet, nullptr);
        return;
    }

    pid_t workerPids[MAX_WORKERS];
    int workerCount = 0;

    for (int i = 1; i <= MAX_WORKERS; i++)
    {
        pid_t pid = fork();

        if (pid == 0)
        {
            sigprocmask(SIG_SETMASK, &oldSet, nullptr);
            runWorker(i, sharedData, semid);
            _exit(0);
        }
        else if (pid > 0)
        {
            workerPids[workerCount++] = pid;

            cout << "Created Worker " << i
                 << " with PID: " << pid << endl;
        }
        else
        {
            perror("fork failed");
            shutdownRequested = 1;
            break;
        }
    }

    cout << "\nTotal workers created: "
         << workerCount << endl;

    cout << "Server waiting for shutdown signal..." << endl;

    while (!shutdownRequested)
    {
        sigsuspend(&oldSet);
    }

    cout << "\nShutdown signal received." << endl;

    for (int i = 0; i < workerCount; i++)
    {
        if (kill(workerPids[i], SIGTERM) == -1 && errno != ESRCH)
            perror("Failed to stop worker");
    }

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
            perror("waitpid failed");
        else
            cout << "Worker " << i + 1
                 << " stopped." << endl;
    }

    detachSharedMemory(sharedData);

    if (shmctl(shmid, IPC_RMID, nullptr) == -1)
        perror("Shared Memory removal failed");
    else
        cout << "Shared Memory removed." << endl;

    removeSemaphore(semid);

    if (msgctl(queueId, IPC_RMID, nullptr) == -1)
        perror("Message Queue removal failed");
    else
        cout << "Message Queue removed." << endl;

    cout << "Server shutdown complete." << endl;

    sigprocmask(SIG_SETMASK, &oldSet, nullptr);
}
