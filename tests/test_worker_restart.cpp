#include <iostream>
#include <cstring>
#include <csignal>
#include <unistd.h>
#include <sys/shm.h>

#include "job.hpp"
#include "job_manager.hpp"
#include "client_ipc.hpp"
#include "shared_access.hpp"
#include "semaphore.hpp"

using namespace std;

WorkerInfo readWorker(SharedMemoryData *sharedData, int semid, int index)
{
    WorkerInfo worker{};

    if (lockSharedMemory(semid))
    {
        worker = sharedData->workers[index];
        unlockSharedMemory(semid);
    }

    return worker;
}

bool waitForStatus(SharedMemoryData *sharedData, int semid, int index, WorkerStatus status, int waitMs, WorkerInfo &worker)
{
    for (int i = 0; i <= waitMs / 50; i++)
    {
        worker = readWorker(sharedData, semid, index);

        if (worker.status == status)
            return true;

        usleep(50000);
    }

    return false;
}

int main()
{
    int semid;
    SharedMemoryData *sharedData = openSharedMemory(semid);
    int queueId = connectToMessageQueue();
    int resultQueueId = getResultQueue();

    if (sharedData == nullptr || queueId == -1 || resultQueueId == -1)
    {
        cout << "Server is not running" << endl;
        return 1;
    }

    WorkerInfo before = readWorker(sharedData, semid, 0);
    int oldPid = before.pid;

    cout << "Killing Worker 1 (PID " << oldPid << ")" << endl;
    kill(oldPid, SIGKILL);

    WorkerInfo worker{};
    bool restarting = waitForStatus(sharedData, semid, 0, WORKER_RESTARTING, 1000, worker);
    bool reasonOk = strcmp(worker.lastExitReason, "Killed by signal 9") == 0;
    bool timesOk = worker.lastExitMs > 0 && worker.restartAtMs >= worker.lastExitMs + RESTART_DELAY_MS - 50;

    cout << "Status after the kill: " << (restarting ? "RESTARTING" : "not RESTARTING")
         << ", reason: " << worker.lastExitReason << endl;

    bool idle = waitForStatus(sharedData, semid, 0, WORKER_IDLE, RESTART_DELAY_MS + 2000, worker);
    bool newPid = worker.pid > 0 && worker.pid != oldPid;
    bool counted = worker.restartCount == before.restartCount + 1;

    cout << "Status after the restart: " << (idle ? "IDLE" : "not IDLE")
         << ", new PID " << worker.pid << ", restarts " << worker.restartCount << endl;

    int clientId = getpid();
    bool jobsWork = true;

    for (int i = 0; i < 3 && jobsWork; i++)
    {
        Job job = createJob(clientId, FACTORIAL, HIGH, 5);
        Job result{};

        jobsWork = submitJob(queueId, job) &&
                   receiveResult(resultQueueId, clientId, result, 5) &&
                   result.status == COMPLETED;
    }

    cout << "Jobs after the restart: " << (jobsWork ? "completed" : "not completed") << endl;

    shmdt(sharedData);

    if (!restarting || !reasonOk || !timesOk || !idle || !newPid || !counted || !jobsWork)
    {
        cout << "Worker restart test failed" << endl;
        return 1;
    }

    cout << "Worker restart test passed" << endl;

    return 0;
}
