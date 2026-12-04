#include <iostream>
#include <fstream>
#include <string>
#include <csignal>
#include <unistd.h>
#include <sys/shm.h>

#include "job.hpp"
#include "job_manager.hpp"
#include "client_ipc.hpp"
#include "shared_access.hpp"
#include "logger.hpp"

using namespace std;

SharedMemoryData *sharedData = nullptr;

void pauseWorkers(int signal)
{
    for (int i = 0; i < MAX_WORKERS; i++)
    {
        if (sharedData->workers[i].pid > 0)
            kill(sharedData->workers[i].pid, signal);
    }

    usleep(200000);
}

bool firstStarted(int queueId, int resultQueueId, int mode, int &firstPriority)
{
    if (!setSchedulerMode(mode))
        return false;

    int clientId = getpid();
    Job lowJob = createJob(clientId, FACTORIAL, LOW, 5);
    Job highJob = createJob(clientId, FACTORIAL, HIGH, 6);

    pauseWorkers(SIGSTOP);

    bool sent = submitJob(queueId, lowJob) && submitJob(queueId, highJob);

    kill(sharedData->workers[0].pid, SIGCONT);

    Job first{};
    Job second{};

    bool received = sent &&
                    receiveResult(resultQueueId, clientId, first, 5) &&
                    receiveResult(resultQueueId, clientId, second, 5);

    pauseWorkers(SIGCONT);

    if (!received)
        return false;

    firstPriority = first.jobId == lowJob.jobId ? LOW : HIGH;

    return true;
}

bool logContains(const string &text)
{
    ifstream file(LOG_FILE);
    string line;

    while (getline(file, line))
    {
        if (line.find(text) != string::npos)
            return true;
    }

    return false;
}

int main()
{
    int queueId = connectToMessageQueue();
    int resultQueueId = getResultQueue();
    int semid;

    sharedData = openSharedMemory(semid);

    if (queueId == -1 || resultQueueId == -1 || sharedData == nullptr)
    {
        cout << "Server is not running" << endl;
        return 1;
    }

    int fifoFirst = 0;
    int priorityFirst = 0;

    bool ran = firstStarted(queueId, resultQueueId, SCHEDULER_FIFO, fifoFirst) &&
               firstStarted(queueId, resultQueueId, SCHEDULER_PRIORITY, priorityFirst);

    cout << "FIFO started first:     " << priorityName(fifoFirst) << endl;
    cout << "Priority started first: " << priorityName(priorityFirst) << endl;

    setSchedulerMode(SCHEDULER_AGING);

    int clientId = getpid();
    Job oldJob = createJob(clientId, FACTORIAL, LOW, 7);

    pauseWorkers(SIGSTOP);
    bool sent = submitJob(queueId, oldJob);
    usleep(AGING_MS * 2 * 1000 + 700000);
    pauseWorkers(SIGCONT);

    Job result{};
    bool done = sent && receiveResult(resultQueueId, clientId, result, 5);

    string id = to_string(oldJob.jobId);
    bool aged = logContains("Aging moved Job " + id + " from Low to Normal") &&
                logContains("Aging moved Job " + id + " from Normal to High");

    cout << "Aging promoted Low job: " << (aged ? "yes" : "no") << endl;

    setSchedulerMode(SCHEDULER_PRIORITY);
    shmdt(sharedData);

    if (!ran || !done || fifoFirst != LOW || priorityFirst != HIGH || !aged)
    {
        cout << "Scheduler test failed" << endl;
        return 1;
    }

    cout << "Scheduler test passed" << endl;

    return 0;
}
