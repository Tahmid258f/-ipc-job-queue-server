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

volatile sig_atomic_t serverShutdownRequested = 0;

void handleServerShutdown(int signal)
{
    if (signal == SIGINT)
    {
        serverShutdownRequested = 1;
    }
}

int createMessageQueue()
{
    key_t key = ftok(IPC_KEY_PATH, IPC_PROJECT_ID);

    if (key == -1)
    {
        perror("ftok failed");
        return -1;
    }

    int queueId = msgget(key, IPC_CREAT | IPC_PERMISSIONS);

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
    serverShutdownRequested = 0;

    struct sigaction sa{};

sa.sa_handler = handleServerShutdown;
sigemptyset(&sa.sa_mask);
sa.sa_flags = 0;

if (sigaction(SIGINT, &sa, nullptr) == -1)
{
    perror("Failed to register Server signal handler");
    return;
}

    cout << "Server started. PID: " << getpid() << endl;

    // Create Message Queue
int queueId = createMessageQueue();

if (queueId == -1)
{
    cerr << "Server could not create Message Queue." << endl;
    return;
}
    // Create Shared Memory
int shmid = createSharedMemory();

if (shmid == -1)
{
    cerr << "Server could not create Shared Memory." << endl;
    return;
}

// Attach Shared Memory
SharedMemoryData *sharedData = attachSharedMemory(shmid);

if (sharedData == nullptr)
{
    cerr << "Server could not attach Shared Memory." << endl;
    return;
}

// Initialize Shared Memory
sharedData->jobCount = 0;
// Initialize Worker Information
for (int i = 0; i < MAX_WORKERS; i++)
{
    sharedData->workers[i].workerId = i + 1;
    sharedData->workers[i].pid = 0;
    sharedData->workers[i].status = WORKER_IDLE;
    sharedData->workers[i].currentJobId = 0;
    sharedData->workers[i].completedJobs = 0;
}

// Create Semaphore
int semid = createSemaphore();

if (semid == -1)
{
    cerr << "Server could not create Semaphore." << endl;
    detachSharedMemory(sharedData);
    return;
}

    pid_t workerPids[3];
    int workerCount = 0;

    for (int i = 1; i <= 3; i++)
    {
        pid_t pid = fork();

       if (pid == 0)
{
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
        }
    }

    bool shutdownSent = false;
    int terminatedWorkers = 0;

    while (terminatedWorkers < workerCount)
    {
        if (serverShutdownRequested && !shutdownSent)
        {
            cout << "\nServer shutting down Workers..." << endl;

            for (int i = 0; i < workerCount; i++)
            {
                if (kill(workerPids[i], SIGTERM) == -1
                    && errno != ESRCH)
                {
                    perror("Failed to send SIGTERM");
                }
            }

            shutdownSent = true;
        }

        int status;
        pid_t result = waitpid(-1, &status, 0);

        if (result == -1)
        {
            if (errno == EINTR)
                continue;

            perror("waitpid failed");
            break;
        }

        terminatedWorkers++;

        cout << "Worker PID " << result
             << " terminated." << endl;
    }
// Detach Shared Memory
detachSharedMemory(sharedData);

// Remove Shared Memory
if (shmctl(shmid, IPC_RMID, nullptr) == -1)
{
    perror("Shared Memory removal failed");
}
else
{
    cout << "Shared Memory removed successfully." << endl;
}

// Remove Semaphore
removeSemaphore(semid);

// Remove Message Queue
if (msgctl(queueId, IPC_RMID, nullptr) == -1)
{
    perror("Message Queue removal failed");
}
else
{
    cout << "Message Queue removed successfully." << endl;
}

    cout << "Server shutdown complete." << endl;
}