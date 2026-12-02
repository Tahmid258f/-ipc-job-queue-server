
#ifndef SHARED_MEMORY_HPP
#define SHARED_MEMORY_HPP

#include "job.hpp"

const int MAX_SHARED_JOBS = 100;

struct SharedMemoryData
{
    int jobCount;
    Job jobs[MAX_SHARED_JOBS];
};

int createSharedMemory();
SharedMemoryData* attachSharedMemory(int shmid);
void detachSharedMemory(SharedMemoryData *sharedData);
bool addJobToSharedMemory(SharedMemoryData *sharedData, const Job &job);
bool updateJobInSharedMemory(SharedMemoryData *sharedData, const Job &job);

#endif
