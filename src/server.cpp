#include <iostream>
#include <unistd.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <sys/ipc.h>
#include <sys/msg.h>
#include <sys/shm.h>
#include <csignal>
#include <cerrno>
#include <cstdio>
#include <vector>
#include <sys/time.h>

#include "server.hpp"
#include "worker.hpp"
#include "ipc_config.hpp"
#include "shared_memory.hpp"
#include "semaphore.hpp"
#include "cleanup.hpp"
#include "logger.hpp"
#include "job_manager.hpp"

using namespace std;

// Global server shutdown flag
volatile sig_atomic_t serverShutdownRequested = 0;

volatile sig_atomic_t agingTick = 0;

// SIGINT handler
void handleServerShutdown(int signal)
{
    if (signal == SIGINT)
    {
        serverShutdownRequested = 1;
    }

    if (signal == SIGALRM)
    {
        agingTick = 1;
    }
}

void setAgingTimer(int milliseconds)
{
    struct itimerval timer{};

    timer.it_value.tv_sec = milliseconds / 1000;
    timer.it_value.tv_usec = (milliseconds % 1000) * 1000;
    timer.it_interval = timer.it_value;

    setitimer(ITIMER_REAL, &timer, nullptr);
}

void ageWaitingJobs(int queueId)
{
    long long now = currentTimeMs();

    for (long level = MEDIUM; level <= LOW; level++)
    {
        vector<JobMessage> waiting;
        JobMessage message{};

        while (msgrcv(queueId, &message, sizeof(Job), level, IPC_NOWAIT) != -1)
        {
            waiting.push_back(message);
        }

        for (JobMessage &job : waiting)
        {
            long target = job.job.priority - (now - job.job.submitMs) / AGING_MS;

            if (target < HIGH)
                target = HIGH;

            if (target < job.mtype)
            {
                writeLog("Aging moved Job " + to_string(job.job.jobId) + " from " +
                         priorityName(job.mtype) + " to " + priorityName(target));

                job.mtype = target;
            }

            while (msgsnd(queueId, &job, sizeof(Job), 0) == -1)
            {
                if (errno != EINTR)
                {
                    perror("Aging could not put a job back");
                    break;
                }
            }
        }
    }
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

    int queueId = msgget(key, IPC_CREAT | IPC_PERMISSIONS);

    if (queueId == -1)
    {
        perror("msgget failed");
        return -1;
    }

    cout << "Message Queue created successfully."
         << " Queue ID: " << queueId << endl;

    return queueId;
}

int createResultQueue()
{
    key_t key = ftok(IPC_KEY_PATH, RESULT_PROJECT_ID);

    if (key == -1)
    {
        perror("Result Queue ftok failed");
        return -1;
    }

    int resultQueueId = msgget(key, IPC_CREAT | IPC_PERMISSIONS);

    if (resultQueueId == -1)
    {
        perror("Result Queue msgget failed");
        return -1;
    }

    cout << "Result Queue created successfully."
         << " Queue ID: " << resultQueueId << endl;

    return resultQueueId;
}

const int MAX_RESTARTS = 5;

pid_t startWorker(int workerNumber, SharedMemoryData *sharedData, int semid)
{
    pid_t pid = fork();

    if (pid == 0)
    {
        runWorker(workerNumber, sharedData, semid);
        _exit(0);
    }

    return pid;
}

void failRunningJob(SharedMemoryData *sharedData, int semid, int resultQueueId, int workerNumber)
{
    int index = workerNumber - 1;
    Job job{};
    bool found = false;

    if (!lockSharedMemory(semid))
        return;

    if (sharedData->workers[index].status == WORKER_BUSY)
    {
        int jobId = sharedData->workers[index].currentJobId;

        for (int i = 0; i < sharedData->jobCount; i++)
        {
            if (sharedData->jobs[i].jobId == jobId)
            {
                sharedData->jobs[i].status = FAILED;
                snprintf(sharedData->jobs[i].result, sizeof(sharedData->jobs[i].result),
                         "Worker crashed while running this job");
                job = sharedData->jobs[i];
                found = true;
                break;
            }
        }

        if (found)
            sharedData->workers[index].failedJobs++;

        sharedData->workers[index].status = WORKER_IDLE;
        sharedData->workers[index].currentJobId = 0;
    }

    unlockSharedMemory(semid);

    if (found)
    {
        sendResult(resultQueueId, job);

        cout << "Job " << job.jobId << " marked as FAILED." << endl;
        writeLog("Job " + to_string(job.jobId) + " failed because Worker " + to_string(workerNumber) + " crashed");
    }
}

void reportUnfinishedJobs(int queueId)
{
    JobMessage message{};
    int count = 0;

    while (msgrcv(queueId, &message, sizeof(Job), 0, IPC_NOWAIT) != -1)
    {
        cout << "Job " << message.job.jobId
             << " was not run because the server is shutting down." << endl;

        writeLog("Job " + to_string(message.job.jobId) + " from client " +
                 to_string(message.job.clientId) + " was not run (server shut down)");
        count++;
    }

    if (count > 0)
    {
        cout << count << " waiting jobs were not run." << endl;
        writeLog(to_string(count) + " waiting jobs were not run");
    }
}

void startServer()
{
    serverShutdownRequested = 0;

    // Configure SIGINT handler
    struct sigaction sa{};

    sa.sa_handler = handleServerShutdown;
    sigemptyset(&sa.sa_mask);
    sa.sa_flags = 0;

    if (sigaction(SIGINT, &sa, nullptr) == -1 ||
        sigaction(SIGALRM, &sa, nullptr) == -1)
    {
        perror("Failed to register Server signal handler");
        return;
    }

    cout << "Server started. PID: " << getpid() << endl;

    createLogFolder();
    writeLog("Server started");

    if (!removeOldIpc())
    {
        cerr << "Server could not start." << endl;
        writeLog("Server could not start: old server or workers still running");
        return;
    }

    // Create Message Queue
    int queueId = createMessageQueue();

    if (queueId == -1)
    {
        cerr << "Server could not create Message Queue." << endl;
        return;
    }

    int resultQueueId = createResultQueue();

    if (resultQueueId == -1)
    {
        cerr << "Server could not create Result Queue." << endl;
        cleanupIpc(queueId, -1, -1, nullptr, -1);
        return;
    }

    // Create Shared Memory
    int shmid = createSharedMemory();

    if (shmid == -1)
    {
        cerr << "Server could not create Shared Memory." << endl;
        cleanupIpc(queueId, resultQueueId, -1, nullptr, -1);
        return;
    }

    // Attach Shared Memory
    SharedMemoryData *sharedData = attachSharedMemory(shmid);

    if (sharedData == nullptr)
    {
        cerr << "Server could not attach Shared Memory." << endl;
        cleanupIpc(queueId, resultQueueId, shmid, nullptr, -1);
        return;
    }

    // Initialize Shared Memory
    sharedData->jobCount = 0;
    sharedData->raceCounter = 0;
    sharedData->raceReady = 0;
    sharedData->schedulerMode = SCHEDULER_PRIORITY;

    // Initialize Worker Information
    for (int i = 0; i < MAX_WORKERS; i++)
    {
        sharedData->workers[i].workerId = i + 1;
        sharedData->workers[i].pid = 0;
        sharedData->workers[i].status = WORKER_IDLE;
        sharedData->workers[i].currentJobId = 0;
        sharedData->workers[i].completedJobs = 0;
        sharedData->workers[i].failedJobs = 0;
        sharedData->workers[i].cancelJobId = 0;
    }

    // Create Semaphore
    int semid = createSemaphore();

    if (semid == -1)
    {
        cerr << "Server could not create Semaphore." << endl;
        cleanupIpc(queueId, resultQueueId, shmid, sharedData, -1);
        return;
    }

    pid_t workerPids[MAX_WORKERS];
    int restartCount[MAX_WORKERS] = {0};
    int workerCount = 0;

    // Create three worker processes
    for (int i = 1; i <= MAX_WORKERS; i++)
    {
        pid_t pid = startWorker(i, sharedData, semid);

        if (pid > 0)
        {
            workerPids[workerCount++] = pid;

            cout << "Created Worker " << i
                 << " with PID: " << pid << endl;

            writeLog("Created Worker " + to_string(i) + " with PID " + to_string(pid));
        }
        else
        {
            cerr << "Failed to create Worker " << i << endl;
            writeLog("Failed to create Worker " + to_string(i));
            serverShutdownRequested = 1;
            break;
        }
    }

    cout << "\nTotal workers created: "
         << workerCount << endl;

    cout << "Server is waiting for shutdown instructions."
         << endl;

    bool shutdownSent = false;
    int terminatedWorkers = 0;

    setAgingTimer(500);

    // Wait for SIGINT, then stop and collect all workers
    while (terminatedWorkers < workerCount)
    {
        if (serverShutdownRequested && !shutdownSent)
        {
            cout << "\nServer shutting down Workers..." << endl;
            writeLog("Ctrl+C received, shutting down workers");

            for (int i = 0; i < workerCount; i++)
            {
                if (kill(workerPids[i], SIGTERM) == -1
                    && errno != ESRCH)
                {
                    perror("Failed to send SIGTERM");
                }
            }

            shutdownSent = true;
            setAgingTimer(0);
        }

        int status;
        pid_t result = waitpid(-1, &status, 0);

        if (result == -1)
        {
            if (errno == EINTR)
            {
                if (agingTick)
                {
                    agingTick = 0;

                    if (sharedData->schedulerMode == SCHEDULER_AGING && !serverShutdownRequested)
                        ageWaitingJobs(queueId);
                }

                continue;
            }

            perror("waitpid failed");
            break;
        }

        terminatedWorkers++;

        // Find which worker exited
        int workerNumber = 0;

        for (int i = 0; i < workerCount; i++)
        {
            if (workerPids[i] == result)
            {
                workerNumber = i + 1;
                break;
            }
        }

        if (WIFEXITED(status))
        {
            if (WEXITSTATUS(status) == 0)
            {
                cout << "Worker " << workerNumber
                     << " (PID " << result
                     << ") exited successfully." << endl;

                writeLog("Worker " + to_string(workerNumber) + " exited successfully");
            }
            else
            {
                cerr << "Worker " << workerNumber
                     << " (PID " << result
                     << ") exited with error code: "
                     << WEXITSTATUS(status) << endl;

                writeLog("Worker " + to_string(workerNumber) + " exited with error code " + to_string(WEXITSTATUS(status)));
            }
        }
        else if (WIFSIGNALED(status))
        {
            cerr << "Worker " << workerNumber
                 << " (PID " << result
                 << ") terminated by signal: "
                 << WTERMSIG(status) << endl;

            writeLog("Worker " + to_string(workerNumber) + " terminated by signal " + to_string(WTERMSIG(status)));
        }

        bool crashed = WIFSIGNALED(status) ||
                       (WIFEXITED(status) && WEXITSTATUS(status) != 0);

        if (crashed && !serverShutdownRequested && workerNumber > 0)
        {
            failRunningJob(sharedData, semid, resultQueueId, workerNumber);

            int index = workerNumber - 1;

            if (restartCount[index] >= MAX_RESTARTS)
            {
                cerr << "Worker " << workerNumber
                     << " crashed too many times. Not restarting." << endl;

                writeLog("Worker " + to_string(workerNumber) + " crashed too many times, not restarted");
                continue;
            }

            pid_t pid = startWorker(workerNumber, sharedData, semid);

            if (pid > 0)
            {
                workerPids[index] = pid;
                restartCount[index]++;
                terminatedWorkers--;

                cout << "Restarted Worker " << workerNumber
                     << " with PID: " << pid << endl;

                writeLog("Restarted Worker " + to_string(workerNumber) + " with PID " + to_string(pid) +
                         " (restart " + to_string(restartCount[index]) + " of " + to_string(MAX_RESTARTS) + ")");
            }
            else
            {
                cerr << "Failed to restart Worker " << workerNumber << endl;
                writeLog("Failed to restart Worker " + to_string(workerNumber));
            }
        }
    }

    cout << "\nAll workers have been stopped." << endl;

    reportUnfinishedJobs(queueId);

    cleanupIpc(queueId, resultQueueId, shmid, sharedData, semid);

    cout << "Server shutdown complete." << endl;
    writeLog("Server shutdown complete");
}
