
#ifndef SHARED_MEMORY_HPP
#define SHARED_MEMORY_HPP

#include "job.hpp"

const int MAX_SHARED_JOBS = 100;
const int MAX_WORKERS = 3;

// Worker Status
enum WorkerStatus
{
    WORKER_IDLE,
    WORKER_BUSY
};

enum SchedulerMode
{
    SCHEDULER_PRIORITY,
    SCHEDULER_FIFO,
    SCHEDULER_AGING
};

// Worker Information
struct WorkerInfo
{
    int workerId;
    int pid;
    WorkerStatus status;
    int currentJobId;
    int completedJobs;
    int failedJobs;
    int cancelJobId;
};

// Shared Memory Structure
struct SharedMemoryData
{
    int jobCount;
    Job jobs[MAX_SHARED_JOBS];

    WorkerInfo workers[MAX_WORKERS];

    int raceCounter;
    int raceReady;

    int schedulerMode;
};

int createSharedMemory();
SharedMemoryData* attachSharedMemory(int shmid);
void detachSharedMemory(SharedMemoryData *sharedData);

bool addJobToSharedMemory(SharedMemoryData *sharedData, const Job &job);
bool updateJobInSharedMemory(SharedMemoryData *sharedData, const Job &job);

#endif
