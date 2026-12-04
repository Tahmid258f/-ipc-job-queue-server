#include <sys/ipc.h>
#include <sys/shm.h>
#include <sys/sem.h>

#include "race_demo.hpp"
#include "shared_memory.hpp"
#include "semaphore.hpp"
#include "ipc_config.hpp"

SharedMemoryData *openRaceMemory(int &semid)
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

bool resetRaceCounter()
{
    int semid;
    SharedMemoryData *sharedData = openRaceMemory(semid);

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
    SharedMemoryData *sharedData = openRaceMemory(semid);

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
