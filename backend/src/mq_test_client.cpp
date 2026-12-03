#include <iostream>
#include <cstring>
#include <sys/ipc.h>
#include <sys/msg.h>
#include "../include/job.h"

using namespace std;

int main()
{
    key_t key = 1234;

    int queueId = msgget(key, IPC_CREAT | 0666);

    if (queueId == -1)
    {
        cout << "Message Queue Error!" << endl;
        return 1;
    }

    JobMessage jobs[3]{};

    jobs[0].messageType = 1;
    jobs[0].jobId = 101;
    jobs[0].priority = 3;
    jobs[0].value = 5;
    strcpy(jobs[0].jobName, "Factorial");
    strcpy(jobs[0].jobType, "Calculation");

    jobs[1].messageType = 1;
    jobs[1].jobId = 102;
    jobs[1].priority = 1;
    jobs[1].value = 10;
    strcpy(jobs[1].jobName, "Summation");
    strcpy(jobs[1].jobType, "Calculation");

    jobs[2].messageType = 1;
    jobs[2].jobId = 103;
    jobs[2].priority = 2;
    jobs[2].value = 7;
    strcpy(jobs[2].jobName, "Fibonacci");
    strcpy(jobs[2].jobType, "Calculation");

    // Send 3 jobs
    for (int i = 0; i < 3; i++)
    {
        int result = msgsnd(
            queueId,
            &jobs[i],
            sizeof(JobMessage) - sizeof(long),
            0
        );

        if (result == -1)
        {
            cout << "Message Sending Failed!" << endl;
            return 1;
        }

        cout << "Job " << jobs[i].jobId << " Sent Successfully!" << endl;
    }

    return 0;
}