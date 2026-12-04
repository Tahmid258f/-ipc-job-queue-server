#include <csignal>
#include <sys/ipc.h>
#include <sys/shm.h>
#include <sys/sem.h>

#include "cancel_job.hpp"
#include "shared_memory.hpp"
#include "semaphore.hpp"
#include "ipc_config.hpp"

int cancelRunningJob(int jobId)
{
    key_t shmKey = ftok(IPC_KEY_PATH, 'S');
    key_t semKey = ftok(IPC_KEY_PATH, 'M');

    if (shmKey == -1 || semKey == -1)
        return CANCEL_NO_SERVER;

    int shmid = shmget(shmKey, sizeof(SharedMemoryData), 0);
    int semid = semget(semKey, 1, 0);

    if (shmid == -1 || semid == -1)
        return CANCEL_NO_SERVER;

    SharedMemoryData *sharedData = (SharedMemoryData *)shmat(shmid, nullptr, 0);

    if (sharedData == (void *)-1)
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
