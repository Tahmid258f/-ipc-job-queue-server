#include <iostream>
#include <string>
#include <map>
#include <cstring>
#include <unistd.h>
#include <sys/shm.h>

#include "job.hpp"
#include "job_manager.hpp"
#include "client_ipc.hpp"
#include "shared_access.hpp"
#include "semaphore.hpp"

using namespace std;

int failures = 0;

void check(bool ok, const string &name)
{
    cout << (ok ? "  ok    " : "  FAIL  ") << name << endl;

    if (!ok)
        failures++;
}

JobStatus boardStatus(int jobId)
{
    int semid;
    SharedMemoryData *sharedData = openSharedMemory(semid);
    JobStatus status = PENDING;

    if (sharedData == nullptr)
        return status;

    if (lockSharedMemory(semid))
    {
        for (int i = 0; i < sharedData->jobCount; i++)
        {
            if (sharedData->jobs[i].jobId == jobId)
                status = sharedData->jobs[i].status;
        }

        unlockSharedMemory(semid);
    }

    shmdt(sharedData);

    return status;
}

int main()
{
    int queueId = connectToMessageQueue();
    int resultQueueId = getResultQueue();

    if (queueId == -1 || resultQueueId == -1)
    {
        check(false, "connect to the running server");
        return 1;
    }

    int clientId = getpid();

    Job first = createJob(clientId, SLEEP, HIGH, 2);
    Job second = createJob(clientId, FACTORIAL, HIGH, 5);
    second.dependsOn = first.jobId;

    Job broken = createJob(clientId, WORD_COUNT, HIGH, 0);
    strcpy(broken.inputData, "build/no_such_file.txt");
    Job afterBroken = createJob(clientId, FACTORIAL, HIGH, 4);
    afterBroken.dependsOn = broken.jobId;

    Job unknown = createJob(clientId, FACTORIAL, HIGH, 3);
    unknown.dependsOn = 999999999;

    bool sent = submitJob(queueId, first) && submitJob(queueId, second);
    check(sent && boardStatus(second.jobId) == WAITING, "a job that runs after another waits on the board");

    check(!submitJob(queueId, unknown), "a job that runs after an unknown job is refused");

    sent = sent && submitJob(queueId, broken) && submitJob(queueId, afterBroken);

    map<int, Job> results;
    Job result{};

    while (sent && results.size() < 4 && receiveResult(resultQueueId, clientId, result, 15))
    {
        results[result.jobId] = result;
    }

    check(results.size() == 4, "all four jobs come back");

    Job firstDone = results[first.jobId];
    Job secondDone = results[second.jobId];
    Job blockedDone = results[afterBroken.jobId];

    check(secondDone.status == COMPLETED && string(secondDone.result) == "120", "the waiting job runs and gives its result");
    check(secondDone.startMs >= firstDone.endMs && firstDone.endMs > 0, "the waiting job starts only after the first job ends");
    check(results[broken.jobId].status == FAILED, "the job it depends on failed");
    check(blockedDone.status == FAILED && blockedDone.workerId == 0 &&
          string(blockedDone.result).find("did not complete") != string::npos,
          "a job after a failed job is FAILED without running");

    return failures == 0 ? 0 : 1;
}
