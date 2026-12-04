#include <sys/ipc.h>
#include <sys/shm.h>
#include <sys/sem.h>

#include "race_demo.hpp"
#include "shared_access.hpp"
#include "semaphore.hpp"

bool resetRaceCounter()
{
    int semid;
    SharedMemoryData *sharedData = openSharedMemory(semid);

    if (sharedData == nullptr)
        return false;

    if (!lockSharedMemory(semid))
    {
        shmdt(sharedData);
        return false;
    }

    sharedData->raceCounter = 0;
    sharedData->raceReady = 0;

    unlockSharedMemory(semid);
    shmdt(sharedData);

    return true;
}

bool readRaceCounter(int &counter)
{
    int semid;
    SharedMemoryData *sharedData = openSharedMemory(semid);

    if (sharedData == nullptr)
        return false;

    if (!lockSharedMemory(semid))
    {
        shmdt(sharedData);
        return false;
    }

    counter = sharedData->raceCounter;

    unlockSharedMemory(semid);
    shmdt(sharedData);

    return true;
}
