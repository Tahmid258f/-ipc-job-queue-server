#include <iostream>
#include <unistd.h>
#include <csignal>
#include <sys/ipc.h>
#include <sys/msg.h>
#include <cerrno>

#include "worker.hpp"
#include "job.hpp"
#include "job_executor.hpp"

using namespace std;

// Worker shutdown flag
volatile sig_atomic_t workerShutdownRequested = 0;

// SIGTERM handler
void handleWorkerSignal(int signal)
{
    (void)signal;
    workerShutdownRequested = 1;
}

void runWorker(int workerId, int queueId)
{
    sigset_t blockSet, oldSet;

    sigemptyset(&blockSet);
    sigaddset(&blockSet, SIGTERM);

    if (sigprocmask(SIG_BLOCK, &blockSet, &oldSet) == -1)
    {
        cerr << "Worker " << workerId
             << ": Failed to block SIGTERM." << endl;
        return;
    }
    struct sigaction sa;

    // Ignore SIGINT
    sa.sa_handler = SIG_IGN;
    sigemptyset(&sa.sa_mask);
    sa.sa_flags = 0;

    if (sigaction(SIGINT, &sa, nullptr) == -1)
    {
        cerr << "Worker " << workerId
             << ": Failed to ignore SIGINT." << endl;
        sigprocmask(SIG_SETMASK, &oldSet, nullptr);
        return;
    }

    // Handle SIGTERM
    struct sigaction termAction;

    termAction.sa_handler = handleWorkerSignal;
    sigemptyset(&termAction.sa_mask);
    termAction.sa_flags = 0;

    if (sigaction(SIGTERM, &termAction, nullptr) == -1)
    {
        cerr << "Worker " << workerId
             << ": Failed to configure SIGTERM." << endl;

        sigprocmask(SIG_SETMASK, &oldSet, nullptr);
        return;
    }
    // Restore original signal mask
    if (sigprocmask(SIG_SETMASK, &oldSet, nullptr) == -1)
    {
        cerr << "Worker " << workerId << ": Failed to restore signal mask." << endl;
        return;
    }

    cout << "Worker " << workerId
         << " started. PID: " << getpid() << endl;

    // Receive jobs from message queue
    while (!workerShutdownRequested)
    {
        JobMessage message{};

        ssize_t received = msgrcv(
            queueId,
            &message,
            sizeof(Job),
            -3,
            IPC_NOWAIT);

        if (received == -1)
        {
            if (errno == ENOMSG)
            {
                usleep(100000);
                continue;
            }

            if (errno == EINTR)
            {
                continue;
            }

            perror("Worker failed to receive job");
            break;
        }

        cout << "Worker " << workerId
             << " received Job ID: "
             << message.job.jobId << endl;

        // Mark job as running
        message.job.status = RUNNING;
        message.job.workerPid = getpid();

        cout << "Worker " << workerId
             << " is executing Job ID: "
             << message.job.jobId << endl;

        // Execute the job
        bool success = executeJob(
            message.job,
            message.job.result);

        // Update job status
        if (success)
        {
            message.job.status = COMPLETED;

            cout << "Job " << message.job.jobId
                 << " completed successfully." << endl;
        }
        else
        {
            message.job.status = FAILED;

            cout << "Job " << message.job.jobId
                 << " failed." << endl;
        }

        // Display result
        cout << "Result: "
             << message.job.result << endl;
    }

    cout << "Worker " << workerId
         << " shutting down. PID: " << getpid() << endl;
}
