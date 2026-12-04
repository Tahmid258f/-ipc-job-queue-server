#include <csignal>
#include <sys/ipc.h>
#include <sys/shm.h>
#include <sys/sem.h>

#include "cancel_job.hpp"
#include "shared_access.hpp"
#include "semaphore.hpp"

int cancelRunningJob(int jobId)
{
    int semid;
    SharedMemoryData *sharedData = openSharedMemory(semid);

    if (sharedData == nullptr)
        return CANCEL_NO_SERVER;

    if (!lockSharedMemory(semid))
    {
        shmdt(sharedData);
        return CANCEL_NO_SERVER;
    }

    int workerPid = 0;

    for (int i = 0; i < MAX_WORKERS; i++)
    {
        WorkerInfo &worker = sharedData->workers[i];

        if (worker.status == WORKER_BUSY && worker.currentJobId == jobId)
        {
            worker.cancelJobId = jobId;
            workerPid = worker.pid;
        }
    }

    unlockSharedMemory(semid);
    shmdt(sharedData);

    if (workerPid == 0)
        return CANCEL_NOT_RUNNING;

    if (kill(workerPid, SIGUSR1) == -1)
        return CANCEL_NOT_RUNNING;

    return CANCEL_SENT;
}
