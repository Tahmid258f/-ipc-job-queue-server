#include <iostream>
#include <unistd.h>

#include "job.hpp"
#include "job_manager.hpp"
#include "client_ipc.hpp"
#include "shared_memory.hpp"
#include "ipc_info.hpp"
#include "ipc_config.hpp"

using namespace std;

int main()
{
    int queueId = connectToMessageQueue();
    int resultQueueId = getResultQueue();

    if (queueId == -1 || resultQueueId == -1)
    {
        cout << "Server is not running" << endl;
        return 1;
    }

    int clientId = getpid();
    Job job = createJob(clientId, FACTORIAL, HIGH, 5);
    Job result{};

    bool done = submitJob(queueId, job) && receiveResult(resultQueueId, clientId, result, 5);

    QueueInfo jobQueue{};
    QueueInfo resultQueue{};
    MemoryInfo memory{};
    SemaphoreInfo semaphore{};

    bool found = readQueueInfo(IPC_PROJECT_ID, jobQueue) &&
                 readQueueInfo(RESULT_PROJECT_ID, resultQueue) &&
                 readMemoryInfo(memory) &&
                 readSemaphoreInfo(semaphore);

    if (!done || !found)
    {
        cout << "Could not read the IPC resources" << endl;
        return 1;
    }

    cout << "Job queue: last sender " << jobQueue.lastSendPid << ", holds " << jobQueue.maxBytes << " bytes" << endl;
    cout << "Result queue: last receiver " << resultQueue.lastReceivePid << endl;
    cout << "Shared memory: " << memory.size << " bytes, " << memory.attached << " processes attached" << endl;
    cout << "Semaphore value: " << semaphore.value << endl;

    bool ok = jobQueue.id == queueId &&
              jobQueue.lastSendPid == clientId &&
              resultQueue.lastReceivePid == clientId &&
              memory.size == (int)sizeof(SharedMemoryData) &&
              memory.attached >= 1 + MAX_WORKERS &&
              (semaphore.value == 0 || semaphore.value == 1);

    if (!ok)
    {
        cout << "IPC info test failed" << endl;
        return 1;
    }

    cout << "IPC info test passed" << endl;

    return 0;
}
