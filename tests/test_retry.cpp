#include <iostream>
#include <string>
#include <cstdlib>
#include <csignal>
#include <unistd.h>
#include <sys/shm.h>

#include "job.hpp"
#include "job_manager.hpp"
#include "client_ipc.hpp"
#include "shared_access.hpp"
#include "semaphore.hpp"

using namespace std;

int failures = 0;
SharedMemoryData *sharedData = nullptr;
int semid = -1;

void check(bool ok, const string &name)
{
    cout << (ok ? "  ok    " : "  FAIL  ") << name << endl;

    if (!ok)
        failures++;
}

int workerRunning(int jobId)
{
    for (int tries = 0; tries < 100; tries++)
    {
        int pid = 0;

        if (lockSharedMemory(semid))
        {
            for (int i = 0; i < MAX_WORKERS; i++)
            {
                if (sharedData->workers[i].status == WORKER_BUSY &&
                    sharedData->workers[i].currentJobId == jobId)
                    pid = sharedData->workers[i].pid;
            }

            unlockSharedMemory(semid);
        }

        if (pid > 0)
        {
            usleep(300000);
            return pid;
        }

        usleep(50000);
    }

    return 0;
}

void killJobProcess(int workerPid)
{
    string command = "pkill -9 -P " + to_string(workerPid);
    system(command.c_str());
}

int main()
{
    sharedData = openSharedMemory(semid);
    int queueId = connectToMessageQueue();
    int resultQueueId = getResultQueue();

    if (sharedData == nullptr || queueId == -1 || resultQueueId == -1)
    {
        check(false, "connect to the running server");
        return 1;
    }

    int clientId = getpid();
    Job result{};

    Job first = createJob(clientId, SLEEP, HIGH, 2);
    bool sent = submitJob(queueId, first);
    int pid = sent ? workerRunning(first.jobId) : 0;

    if (pid > 0)
        killJobProcess(pid);

    bool got = pid > 0 && receiveResult(resultQueueId, clientId, result, 15);
    check(got && result.jobId == first.jobId && result.status == COMPLETED && result.retryCount == 1 &&
          string(result.result) == "Slept 2 seconds",
          "a job whose process is killed runs again and completes");

    Job second = createJob(clientId, SLEEP, HIGH, 2);
    sent = submitJob(queueId, second);
    pid = sent ? workerRunning(second.jobId) : 0;

    if (pid > 0)
        kill(pid, SIGKILL);

    got = pid > 0 && receiveResult(resultQueueId, clientId, result, 15);
    check(got && result.jobId == second.jobId && result.status == COMPLETED && result.retryCount == 1,
          "a job whose worker is killed runs again on another worker and completes");

    Job third = createJob(clientId, SLEEP, HIGH, 3);
    sent = submitJob(queueId, third);

    for (int i = 0; i <= MAX_RETRIES && sent; i++)
    {
        pid = workerRunning(third.jobId);

        if (pid > 0)
            killJobProcess(pid);

        usleep(200000);
    }

    got = sent && receiveResult(resultQueueId, clientId, result, 15);
    check(got && result.jobId == third.jobId && result.status == FAILED && result.retryCount == MAX_RETRIES,
          "a job that keeps crashing stops after the last retry and is FAILED");

    Job badInput = createJob(clientId, WORD_COUNT, HIGH, 0);
    snprintf(badInput.inputData, sizeof(badInput.inputData), "build/no_such_file.txt");
    got = submitJob(queueId, badInput) && receiveResult(resultQueueId, clientId, result, 10);
    check(got && result.status == FAILED && result.retryCount == 0, "a job that fails on its input is not retried");

    shmdt(sharedData);

    return failures == 0 ? 0 : 1;
}
