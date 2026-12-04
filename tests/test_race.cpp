#include <iostream>
#include <unistd.h>

#include "job.hpp"
#include "job_manager.hpp"
#include "client_ipc.hpp"
#include "race_demo.hpp"
#include "shared_memory.hpp"

using namespace std;

bool runCounters(int queueId, int resultQueueId, bool useLock, int &counter)
{
    if (!resetRaceCounter())
        return false;

    int clientId = getpid();

    for (int i = 0; i < MAX_WORKERS; i++)
    {
        Job job = createJob(clientId, COUNT, HIGH, useLock ? 1 : 0);

        if (!submitJob(queueId, job))
            return false;
    }

    for (int i = 0; i < MAX_WORKERS; i++)
    {
        Job result{};

        if (!receiveResult(resultQueueId, clientId, result, JOB_TIMEOUT + 5))
            return false;

        if (result.status != COMPLETED)
        {
            cout << "Count job failed: " << result.result << endl;
            return false;
        }
    }

    return readRaceCounter(counter);
}

int main()
{
    int queueId = connectToMessageQueue();
    int resultQueueId = getResultQueue();

    if (queueId == -1 || resultQueueId == -1)
    {
        cout << "Server is not running" << endl;
        return 1;
    }

    int expected = COUNT_TIMES * MAX_WORKERS;
    int withLock = 0;
    int withoutLock = 0;

    if (!runCounters(queueId, resultQueueId, true, withLock) ||
        !runCounters(queueId, resultQueueId, false, withoutLock))
    {
        cout << "Race test could not run" << endl;
        return 1;
    }

    cout << "Expected:          " << expected << endl;
    cout << "With semaphore:    " << withLock << endl;
    cout << "Without semaphore: " << withoutLock << " (lost " << expected - withoutLock << ")" << endl;

    if (withLock != expected || withoutLock > expected)
    {
        cout << "Race test failed" << endl;
        return 1;
    }

    cout << "Race test passed" << endl;

    return 0;
}
