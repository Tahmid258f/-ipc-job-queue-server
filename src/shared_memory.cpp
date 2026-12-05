
#include <iostream>
#include <sys/ipc.h>
#include <sys/shm.h>
#include <cstdio>

#include "shared_memory.hpp"
#include "ipc_config.hpp"

using namespace std;

int createSharedMemory()
{
    key_t key = ftok(IPC_KEY_PATH, 'S');

    if (key == -1)
    {
        perror("ftok failed");
        return -1;
    }

    int shmid = shmget(
        key,
        sizeof(SharedMemoryData),
        IPC_CREAT | IPC_PERMISSIONS
    );

    if (shmid == -1)
    {
        perror("shmget failed");
        return -1;
    }

    cout << "Shared Memory created. ID: "
         << shmid << endl;

    return shmid;
}

SharedMemoryData* attachSharedMemory(int shmid)
{
    void *memory = shmat(shmid, nullptr, 0);

    if (memory == (void *)-1)
    {
        perror("shmat failed");
        return nullptr;
    }

    cout << "Shared Memory attached successfully." << endl;

    return static_cast<SharedMemoryData*>(memory);
}

void detachSharedMemory(SharedMemoryData *sharedData)
{
    if (sharedData == nullptr)
    {
        return;
    }

    if (shmdt(sharedData) == -1)
    {
        perror("shmdt failed");
        return;
    }

    cout << "Shared Memory detached successfully." << endl;
}

bool addJobToSharedMemory(SharedMemoryData *sharedData, const Job &job)
{
    if (sharedData == nullptr)
    {
        return false;
    }

    if (sharedData->jobCount >= MAX_SHARED_JOBS)
    {
        int oldest = -1;

        for (int i = 0; i < sharedData->jobCount; i++)
        {
            if (sharedData->jobs[i].status != PENDING &&
                sharedData->jobs[i].status != RUNNING &&
                sharedData->jobs[i].status != WAITING)
            {
                oldest = i;
                break;
            }
        }

        if (oldest == -1)
        {
            cout << "Shared Memory is full!" << endl;
            return false;
        }

        for (int i = oldest; i < sharedData->jobCount - 1; i++)
        {
            sharedData->jobs[i] = sharedData->jobs[i + 1];
        }

        sharedData->jobCount--;
    }

    sharedData->jobs[sharedData->jobCount] = job;
    sharedData->jobCount++;

    cout << "Job added to Shared Memory. Job ID: "
         << job.jobId << endl;

    return true;
}

bool saveJobInSharedMemory(SharedMemoryData *sharedData, const Job &job)
{
    if (sharedData == nullptr)
    {
        return false;
    }

    for (int i = 0; i < sharedData->jobCount; i++)
    {
        if (sharedData->jobs[i].jobId == job.jobId)
        {
            sharedData->jobs[i] = job;
            return true;
        }
    }

    return addJobToSharedMemory(sharedData, job);
}

bool removeJobFromSharedMemory(SharedMemoryData *sharedData, int jobId)
{
    if (sharedData == nullptr)
    {
        return false;
    }

    for (int i = 0; i < sharedData->jobCount; i++)
    {
        if (sharedData->jobs[i].jobId == jobId)
        {
            for (int j = i; j < sharedData->jobCount - 1; j++)
            {
                sharedData->jobs[j] = sharedData->jobs[j + 1];
            }

            sharedData->jobCount--;
            return true;
        }
    }

    return false;
}

bool updateJobInSharedMemory(SharedMemoryData *sharedData, const Job &job)
{
    if (sharedData == nullptr)
    {
        return false;
    }

    for (int i = 0; i < sharedData->jobCount; i++)
    {
        if (sharedData->jobs[i].jobId == job.jobId)
        {
            sharedData->jobs[i] = job;

            cout << "Job updated in Shared Memory. Job ID: "
                 << job.jobId << endl;

            return true;
        }
    }

    cout << "Job not found in Shared Memory. Job ID: "
         << job.jobId << endl;

    return false;
}
