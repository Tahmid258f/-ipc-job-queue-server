#include <iostream>
#include <algorithm>
#include <sys/ipc.h>
#include <sys/msg.h>
#include "../include/job.h"

using namespace std;

void monitorQueue(int queueId)
{
    struct msqid_ds queueInfo;

    if (msgctl(queueId, IPC_STAT, &queueInfo) == -1)
    {
        perror("Queue Monitoring Failed");
        return;
    }

    cout << "\n===== Queue Monitoring =====" << endl;
    cout << "Pending Jobs: " << queueInfo.msg_qnum << endl;
    cout << "Current Queue Bytes: " << queueInfo.msg_cbytes << endl;
    cout << "Maximum Queue Bytes: " << queueInfo.msg_qbytes << endl;
}

int main()
{
    key_t key = 1234;

    int queueId = msgget(key, IPC_CREAT | 0666);

    if (queueId == -1)
    {
        perror("Message Queue Creation Failed");
        return 1;
    }

    cout << "Message Queue Created Successfully!" << endl;

    int choice;

    cout << "\n===== Scheduling Menu =====" << endl;
    cout << "1. FIFO Scheduling" << endl;
    cout << "2. Priority Scheduling" << endl;
    cout << "Enter your choice: ";

    if (!(cin >> choice) || (choice != 1 && choice != 2))
    {
        cout << "Invalid Scheduling Choice!" << endl;
        msgctl(queueId, IPC_RMID, nullptr);
        return 1;
    }

    monitorQueue(queueId);

    JobMessage jobs[3]{};

    cout << "\nWaiting for 3 Jobs..." << endl;

    for (int i = 0; i < 3; i++)
    {
        int result = msgrcv(
            queueId,
            &jobs[i],
            sizeof(JobMessage) - sizeof(long),
            1,
            0
        );

        if (result == -1)
        {
            perror("Message Receiving Failed");
            msgctl(queueId, IPC_RMID, nullptr);
            return 1;
        }

        cout << "\nJob " << jobs[i].jobId << " Received!" << endl;

        monitorQueue(queueId);
    }

    if (choice == 2)
    {
        stable_sort(
            jobs,
            jobs + 3,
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

    for (int i = 0; i < 3; i++)
    {
        cout << "\nPosition: " << i + 1 << endl;
        cout << "Job ID: " << jobs[i].jobId << endl;
        cout << "Job Name: " << jobs[i].jobName << endl;
        cout << "Priority: " << jobs[i].priority << endl;
    }

    if (msgctl(queueId, IPC_RMID, nullptr) == -1)
    {
        perror("Queue Removal Failed");
        return 1;
    }

    cout << "\nMessage Queue Removed Successfully!" << endl;

    return 0;
}