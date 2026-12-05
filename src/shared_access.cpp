#include <string>
#include <cstdio>
#include <sys/ipc.h>
#include <sys/shm.h>
#include <sys/sem.h>

#include "shared_access.hpp"
#include "semaphore.hpp"
#include "ipc_config.hpp"

SharedMemoryData *openSharedMemory(int &semid)
{
    key_t shmKey = ftok(IPC_KEY_PATH, 'S');
    key_t semKey = ftok(IPC_KEY_PATH, 'M');

    if (shmKey == -1 || semKey == -1)
        return nullptr;

    int shmid = shmget(shmKey, sizeof(SharedMemoryData), 0);
    semid = semget(semKey, 1, 0);

    if (shmid == -1 || semid == -1)
        return nullptr;

    void *memory = shmat(shmid, nullptr, 0);

    if (memory == (void *)-1)
        return nullptr;

    return (SharedMemoryData *)memory;
}

bool setSchedulerMode(int mode)
{
    if (mode < SCHEDULER_PRIORITY || mode > SCHEDULER_AGING)
        return false;

    int semid;
    SharedMemoryData *sharedData = openSharedMemory(semid);

    if (sharedData == nullptr)
        return false;

    if (!lockSharedMemory(semid))
    {
        shmdt(sharedData);
        return false;
    }

    sharedData->schedulerMode = mode;

    unlockSharedMemory(semid);
    shmdt(sharedData);

    return true;
}

std::string schedulerName(int mode)
{
    if (mode == SCHEDULER_FIFO) return "fifo";
    if (mode == SCHEDULER_AGING) return "aging";
    return "priority";
}

bool addPendingJob(const Job &job)
{
    int semid;
    SharedMemoryData *sharedData = openSharedMemory(semid);

    if (sharedData == nullptr)
        return false;

    bool added = false;

    if (lockSharedMemory(semid))
    {
        Job pending = job;
        pending.status = PENDING;

        if (job.dependsOn > 0)
        {
            pending.status = WAITING;
            snprintf(pending.result, sizeof(pending.result), "Waiting for Job %d", job.dependsOn);
        }

        added = addJobToSharedMemory(sharedData, pending);
        unlockSharedMemory(semid);
    }

    shmdt(sharedData);

    return added;
}

void removePendingJob(int jobId)
{
    int semid;
    SharedMemoryData *sharedData = openSharedMemory(semid);

    if (sharedData == nullptr)
        return;

    if (lockSharedMemory(semid))
    {
        removeJobFromSharedMemory(sharedData, jobId);
        unlockSharedMemory(semid);
    }

    shmdt(sharedData);
}

bool jobIsOnBoard(int jobId)
{
    int semid;
    SharedMemoryData *sharedData = openSharedMemory(semid);

    if (sharedData == nullptr)
        return false;

    bool found = false;

    if (lockSharedMemory(semid))
    {
        for (int i = 0; i < sharedData->jobCount; i++)
        {
            if (sharedData->jobs[i].jobId == jobId)
                found = true;
        }

        unlockSharedMemory(semid);
    }

    shmdt(sharedData);

    return found;
}
