#include <iostream>
#include <string>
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
SharedMemoryData board{};

void check(bool ok, const string &name)
{
    cout << (ok ? "  ok    " : "  FAIL  ") << name << endl;

    if (!ok)
        failures++;
}

int copiesOf(SharedMemoryData *sharedData, int jobId, JobStatus &status)
{
    int copies = 0;

    for (int i = 0; i < sharedData->jobCount; i++)
    {
        if (sharedData->jobs[i].jobId == jobId)
        {
            copies++;
            status = sharedData->jobs[i].status;
        }
    }

    return copies;
}

int copiesOnServerBoard(int jobId, JobStatus &status)
{
    int semid;
    SharedMemoryData *sharedData = openSharedMemory(semid);

    if (sharedData == nullptr)
        return -1;

    int copies = -1;

    if (lockSharedMemory(semid))
    {
        copies = copiesOf(sharedData, jobId, status);
        unlockSharedMemory(semid);
    }

    shmdt(sharedData);

    return copies;
}

void setWorkers(SharedMemoryData *sharedData, int signal)
{
    for (int i = 0; i < MAX_WORKERS; i++)
    {
        if (sharedData->workers[i].pid > 0)
            kill(sharedData->workers[i].pid, signal);
    }

    usleep(200000);
}

void unitChecks()
{
    JobStatus status = PENDING;

    Job job = createJob(1000, FACTORIAL, HIGH, 5);
    job.status = PENDING;
    addJobToSharedMemory(&board, job);

    job.status = RUNNING;
    saveJobInSharedMemory(&board, job);
    check(copiesOf(&board, job.jobId, status) == 1 && status == RUNNING, "saving a job that is on the board updates it");

    Job other = createJob(1000, SLEEP, LOW, 1);
    other.status = RUNNING;
    saveJobInSharedMemory(&board, other);
    check(copiesOf(&board, other.jobId, status) == 1 && board.jobCount == 2, "saving a new job adds it");

    check(removeJobFromSharedMemory(&board, job.jobId) && copiesOf(&board, job.jobId, status) == 0 && board.jobCount == 1, "a job can be taken off the board");

    board.jobCount = 0;

    for (int i = 0; i < MAX_SHARED_JOBS; i++)
    {
        Job old = createJob(1000, FACTORIAL, LOW, 1);
        old.status = i == 0 ? PENDING : (i == 1 ? TIMED_OUT : COMPLETED);
        addJobToSharedMemory(&board, old);
    }

    int firstId = board.jobs[0].jobId;
    int timedOutId = board.jobs[1].jobId;

    Job newest = createJob(1000, FACTORIAL, LOW, 2);
    newest.status = PENDING;

    check(addJobToSharedMemory(&board, newest) && copiesOf(&board, firstId, status) == 1 &&
          copiesOf(&board, timedOutId, status) == 0 && board.jobCount == MAX_SHARED_JOBS,
          "a full board drops the oldest finished job, never a pending one");
}

void serverChecks()
{
    int semid;
    SharedMemoryData *sharedData = openSharedMemory(semid);
    int queueId = connectToMessageQueue();
    int resultQueueId = getResultQueue();

    if (sharedData == nullptr || queueId == -1 || resultQueueId == -1)
    {
        check(false, "connect to the running server");
        return;
    }

    int clientId = getpid();
    JobStatus status = PENDING;

    setWorkers(sharedData, SIGSTOP);

    Job first = createJob(clientId, FACTORIAL, HIGH, 5);
    bool sent = submitJob(queueId, first);

    check(sent && copiesOnServerBoard(first.jobId, status) == 1 && status == PENDING, "a sent job is on the board as PENDING");

    int sentCount = sent ? 1 : 0;
    Job refused{};
    bool queueFull = false;

    for (int i = 0; i < 100 && !queueFull; i++)
    {
        Job more = createJob(clientId, FACTORIAL, LOW, 3);

        if (submitJob(queueId, more))
        {
            sentCount++;
        }
        else
        {
            queueFull = true;
            refused = more;
        }
    }

    check(queueFull && copiesOnServerBoard(refused.jobId, status) == 0, "a job the full queue refused is taken off the board");

    setWorkers(sharedData, SIGCONT);

    int received = 0;
    Job result{};

    while (received < sentCount && receiveResult(resultQueueId, clientId, result, 15))
    {
        received++;
    }

    check(received == sentCount, "every sent job comes back");
    check(copiesOnServerBoard(first.jobId, status) == 1 && status == COMPLETED, "the worker moves the same entry to COMPLETED");

    shmdt(sharedData);
}

int main(int argc, char *argv[])
{
    unitChecks();

    if (argc > 1 && string(argv[1]) == "--server")
        serverChecks();

    return failures == 0 ? 0 : 1;
}
