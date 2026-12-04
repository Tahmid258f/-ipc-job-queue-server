#include <iostream>
#include <cstring>
#include <unistd.h>

#include "job.hpp"
#include "job_manager.hpp"
#include "client_ipc.hpp"
#include "cancel_job.hpp"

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

    Job longJob = createJob(clientId, SLEEP, HIGH, JOB_TIMEOUT + 2);
    Job cancelJob = createJob(clientId, SLEEP, HIGH, 30);
    Job shortJob = createJob(clientId, SLEEP, HIGH, 1);

    if (!submitJob(queueId, longJob) ||
        !submitJob(queueId, cancelJob) ||
        !submitJob(queueId, shortJob))
    {
        cout << "Could not submit the sleep jobs" << endl;
        return 1;
    }

    bool cancelSent = false;

    for (int i = 0; i < 50 && !cancelSent; i++)
    {
        if (cancelRunningJob(cancelJob.jobId) == CANCEL_SENT)
            cancelSent = true;
        else
            usleep(100000);
    }

    if (!cancelSent)
    {
        cout << "Cancel could not be sent" << endl;
        return 1;
    }

    bool longOk = false;
    bool cancelOk = false;
    bool shortOk = false;
    int received = 0;

    while (received < 3)
    {
        Job result{};

        if (!receiveResult(resultQueueId, clientId, result, JOB_TIMEOUT + 5))
            break;

        received++;

        if (result.jobId == longJob.jobId)
        {
            cout << "Sleep " << longJob.inputNumber << ": " << result.result << endl;
            longOk = result.status == TIMED_OUT;
        }

        if (result.jobId == cancelJob.jobId)
        {
            cout << "Sleep 30: " << result.result << endl;
            cancelOk = result.status == CANCELLED;
        }

        if (result.jobId == shortJob.jobId)
        {
            cout << "Sleep 1: " << result.result << endl;
            shortOk = result.status == COMPLETED && strcmp(result.result, "Slept 1 seconds") == 0;
        }
    }

    if (!longOk || !cancelOk || !shortOk)
    {
        cout << "Job timeout test failed" << endl;
        return 1;
    }

    cout << "Job timeout test passed" << endl;

    return 0;
}
