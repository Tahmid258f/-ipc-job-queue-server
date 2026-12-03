#include <iostream>
#include <algorithm>
#include <vector>
#include <sys/ipc.h>
#include <sys/msg.h>
#include "../include/job.h"

using namespace std;

void monitorQueue(int queueId)
{
    struct msqid_ds info;

    if (msgctl(queueId, IPC_STAT, &info) == -1)
    {
        perror("Queue Monitoring Failed");
        return;
    }

    cout << "\n===== Queue Monitoring =====" << endl;
    cout << "Pending Jobs: " << info.msg_qnum << endl;
    cout << "Current Queue Bytes: " << info.msg_cbytes << endl;
    cout << "Maximum Queue Bytes: " << info.msg_qbytes << endl;
}

int main()
{
    key_t key = 1234;
    int queueId = msgget(key, 0666);

    if (queueId == -1)
    {
        perror("Message Queue Access Failed");
        return 1;
    }

    int choice;

    cout << "\n===== Scheduling Menu =====" << endl;
    cout << "1. FIFO Scheduling" << endl;
    cout << "2. Priority Scheduling" << endl;
    cout << "Enter your choice: ";

    if (!(cin >> choice) || (choice != 1 && choice != 2))
    {
        cout << "Invalid Scheduling Choice!" << endl;
        return 1;
    }

    monitorQueue(queueId);

    struct msqid_ds info;

    if (msgctl(queueId, IPC_STAT, &info) == -1)
    {
        perror("Queue Status Error");
        return 1;
    }

    int jobCount = info.msg_qnum;

    if (jobCount == 0)
    {
        cout << "\nNo Jobs Available!" << endl;
        return 0;
    }

    vector<JobMessage> jobs;

    cout << "\nReceiving " << jobCount << " Jobs..." << endl;

    for (int i = 0; i < jobCount; i++)
    {
        JobMessage job{};

        int result = msgrcv(
            queueId,
            &job,
            sizeof(JobMessage) - sizeof(long),
            1,
            0
        );

        if (result == -1)
        {
            perror("Message Receiving Failed");
            return 1;
        }

        jobs.push_back(job);

        cout << "Received Job ID: " << job.jobId << endl;
    }

    if (choice == 2)
    {
        stable_sort(
            jobs.begin(),
            jobs.end(),
            [](const JobMessage &a, const JobMessage &b)
            {
                return a.priority < b.priority;
            }
        );

        cout << "\nPriority Scheduling Selected!" << endl;
    }
    else
    {
        cout << "\nFIFO Scheduling Selected!" << endl;
    }

    cout << "\n===== Final Scheduling Order =====" << endl;

    for (int i = 0; i < jobs.size(); i++)
    {
        cout << "\nPosition: " << i + 1 << endl;
        cout << "Job ID: " << jobs[i].jobId << endl;
        cout << "Job Name: " << jobs[i].jobName << endl;
        cout << "Priority: " << jobs[i].priority << endl;
    }

    cout << "\nScheduling Completed!" << endl;

    monitorQueue(queueId);

    cout << "\nMessage Queue Preserved Successfully!" << endl;

    return 0;
}
