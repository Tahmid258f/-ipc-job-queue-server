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

void releaseWaitingJobs(SharedMemoryData *sharedData, int semid, int queueId, int resultQueueId)
{
    vector<Job> ready;
    vector<Job> blocked;

    if (!lockSharedMemory(semid))
        return;

    for (int i = 0; i < sharedData->jobCount; i++)
    {
        Job &job = sharedData->jobs[i];

        if (job.status != WAITING)
            continue;

        int parent = -1;

        for (int j = 0; j < sharedData->jobCount; j++)
        {
            if (sharedData->jobs[j].jobId == job.dependsOn)
                parent = j;
        }

        if (parent != -1 && sharedData->jobs[parent].status == COMPLETED)
        {
            job.status = PENDING;
            job.result[0] = '\0';
            ready.push_back(job);
        }
        else if (parent == -1 ||
                 (sharedData->jobs[parent].status != PENDING &&
                  sharedData->jobs[parent].status != RUNNING &&
                  sharedData->jobs[parent].status != WAITING))
        {
            job.status = FAILED;
            job.endMs = currentTimeMs();
            snprintf(job.result, sizeof(job.result), "Not run because Job %d did not complete", job.dependsOn);
            blocked.push_back(job);
        }
    }

    unlockSharedMemory(semid);

    for (Job &job : ready)
    {
        JobMessage message{};
        message.mtype = job.priority;
        message.job = job;

        if (msgsnd(queueId, &message, sizeof(Job), IPC_NOWAIT) == -1)
        {
            if (lockSharedMemory(semid))
            {
                for (int i = 0; i < sharedData->jobCount; i++)
                {
                    if (sharedData->jobs[i].jobId == job.jobId)
                    {
                        sharedData->jobs[i].status = WAITING;
                        snprintf(sharedData->jobs[i].result, sizeof(sharedData->jobs[i].result), "Waiting for Job %d", job.dependsOn);
                    }
                }

                unlockSharedMemory(semid);
            }

            continue;
        }

        writeLog("Job " + to_string(job.dependsOn) + " completed, sent Job " + to_string(job.jobId) + " to the queue");
    }

    for (Job &job : blocked)
    {
        JobMessage message{};
        message.mtype = job.clientId;
        message.job = job;

        msgsnd(resultQueueId, &message, sizeof(Job), IPC_NOWAIT);

        writeLog("Job " + to_string(job.jobId) + " was not run because Job " + to_string(job.dependsOn) + " did not complete");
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

string exitReason(int status)
{
    if (WIFSIGNALED(status))
        return "Killed by signal " + to_string(WTERMSIG(status));

    if (WIFEXITED(status))
        return "Exited with code " + to_string(WEXITSTATUS(status));

    return "Stopped";
}

void markWorkerExit(SharedMemoryData *sharedData, int semid, int index, WorkerStatus status,
                    const string &reason, long long restartAtMs)
{
    if (!lockSharedMemory(semid))
        return;

    WorkerInfo &worker = sharedData->workers[index];

    worker.status = status;
    worker.currentJobId = 0;
    worker.lastExitMs = currentTimeMs();
    worker.restartAtMs = restartAtMs;
    snprintf(worker.lastExitReason, sizeof(worker.lastExitReason), "%s", reason.c_str());

    unlockSharedMemory(semid);
}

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

void failRunningJob(SharedMemoryData *sharedData, int semid, int queueId, int resultQueueId, int workerNumber)
{
    int index = workerNumber - 1;
    Job job{};
    bool found = false;
    bool retry = false;

    if (!lockSharedMemory(semid))
        return;

    if (sharedData->workers[index].status == WORKER_BUSY)
    {
        int jobId = sharedData->workers[index].currentJobId;

        for (int i = 0; i < sharedData->jobCount; i++)
        {
            if (sharedData->jobs[i].jobId == jobId)
            {
                Job &boardJob = sharedData->jobs[i];

                if (boardJob.retryCount < MAX_RETRIES)
                {
                    boardJob.retryCount++;
                    boardJob.status = PENDING;
                    boardJob.workerId = 0;
                    boardJob.workerPid = 0;
                    boardJob.startMs = 0;
                    boardJob.endMs = 0;
                    snprintf(boardJob.result, sizeof(boardJob.result),
                             "Retry %d of %d after Worker %d crashed", boardJob.retryCount, MAX_RETRIES, workerNumber);
                    retry = true;
                }
                else
                {
                    boardJob.status = FAILED;
                    boardJob.endMs = currentTimeMs();
                    snprintf(boardJob.result, sizeof(boardJob.result),
                             "Worker crashed while running this job");
                }

                job = boardJob;
                found = true;
                break;
            }
        }

        if (found && !retry)
            sharedData->workers[index].failedJobs++;

        sharedData->workers[index].status = WORKER_IDLE;
        sharedData->workers[index].currentJobId = 0;
    }

    unlockSharedMemory(semid);

    if (retry)
    {
        JobMessage message{};
        message.mtype = job.priority;
        message.job = job;

        if (msgsnd(queueId, &message, sizeof(Job), IPC_NOWAIT) != -1)
        {
            writeLog("Job " + to_string(job.jobId) + " will be retried (" + to_string(job.retryCount) + " of " +
                     to_string(MAX_RETRIES) + ") because Worker " + to_string(workerNumber) + " crashed");
            return;
        }

        job.status = FAILED;
        job.endMs = currentTimeMs();
        snprintf(job.result, sizeof(job.result), "Worker crashed and the job queue was full for a retry");

        if (lockSharedMemory(semid))
        {
            updateJobInSharedMemory(sharedData, job);
            sharedData->workers[index].failedJobs++;
            unlockSharedMemory(semid);
        }
    }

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
        sharedData->workers[i].restartCount = 0;
        sharedData->workers[i].startedMs = 0;
        sharedData->workers[i].lastExitMs = 0;
        sharedData->workers[i].restartAtMs = 0;
        sharedData->workers[i].lastExitReason[0] = '\0';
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
    int waitingRestarts = 0;
    long long restartAt[MAX_WORKERS] = {0};

    setAgingTimer(500);

    // Wait for SIGINT, then stop and collect all workers
    while (terminatedWorkers < workerCount || waitingRestarts > 0)
    {
        if (serverShutdownRequested && waitingRestarts > 0)
        {
            for (int i = 0; i < workerCount; i++)
            {
                if (restartAt[i] > 0)
                {
                    restartAt[i] = 0;
                    writeLog("Worker " + to_string(i + 1) + " was not restarted because the server is shutting down");
                }
            }

            waitingRestarts = 0;

            if (terminatedWorkers == workerCount)
                break;
        }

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

        int status = 0;
        pid_t result;

        if (terminatedWorkers < workerCount)
            result = waitpid(-1, &status, 0);
        else
            result = pause();

        if (result == -1)
        {
            if (errno == EINTR)
            {
                if (agingTick)
                {
                    agingTick = 0;

                    if (sharedData->schedulerMode == SCHEDULER_AGING && !serverShutdownRequested)
                        ageWaitingJobs(queueId);

                    if (!serverShutdownRequested)
                        releaseWaitingJobs(sharedData, semid, queueId, resultQueueId);

                    long long now = currentTimeMs();

                    for (int i = 0; i < workerCount && !serverShutdownRequested; i++)
                    {
                        if (restartAt[i] == 0 || now < restartAt[i])
                            continue;

                        restartAt[i] = 0;
                        waitingRestarts--;

                        if (lockSharedMemory(semid))
                        {
                            sharedData->workers[i].restartCount = restartCount[i] + 1;
                            unlockSharedMemory(semid);
                        }

                        pid_t pid = startWorker(i + 1, sharedData, semid);

                        if (pid > 0)
                        {
                            workerPids[i] = pid;
                            restartCount[i]++;
                            terminatedWorkers--;

                            cout << "Restarted Worker " << i + 1
                                 << " with PID: " << pid << endl;

                            writeLog("Restarted Worker " + to_string(i + 1) + " with PID " + to_string(pid) +
                                     " (restart " + to_string(restartCount[i]) + " of " + to_string(MAX_RESTARTS) + ")");
                        }
                        else
                        {
                            cerr << "Failed to restart Worker " << i + 1 << endl;
                            writeLog("Failed to restart Worker " + to_string(i + 1));
                            markWorkerExit(sharedData, semid, i, WORKER_CRASHED, "Could not be restarted", 0);
                        }
                    }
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
            failRunningJob(sharedData, semid, queueId, resultQueueId, workerNumber);

            int index = workerNumber - 1;

            if (restartCount[index] >= MAX_RESTARTS)
            {
                cerr << "Worker " << workerNumber
                     << " crashed too many times. Not restarting." << endl;

                writeLog("Worker " + to_string(workerNumber) + " crashed too many times, not restarted");
                markWorkerExit(sharedData, semid, index, WORKER_CRASHED, exitReason(status), 0);
                continue;
            }

            restartAt[index] = currentTimeMs() + RESTART_DELAY_MS;
            waitingRestarts++;

            markWorkerExit(sharedData, semid, index, WORKER_RESTARTING, exitReason(status), restartAt[index]);

            writeLog("Worker " + to_string(workerNumber) + " will restart in " +
                     to_string(RESTART_DELAY_MS / 1000) + " seconds");
        }
    }

    cout << "\nAll workers have been stopped." << endl;

    reportUnfinishedJobs(queueId);

    cleanupIpc(queueId, resultQueueId, shmid, sharedData, semid);

    cout << "Server shutdown complete." << endl;
    writeLog("Server shutdown complete");
}
