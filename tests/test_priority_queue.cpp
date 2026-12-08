
#include <iostream>
#include <sys/ipc.h>
#include <sys/msg.h>
#include <cstdio>
#include <cstdlib>

#include "job.hpp"
#include "ipc_config.hpp"

using namespace std;

int main()
{
    // Connect to the existing Message Queue
    key_t key = ftok(IPC_KEY_PATH, IPC_PROJECT_ID);

    if (key == -1)
    {
        perror("ftok failed");
        return 1;
    }

    int queueId = msgget(key, IPC_CREAT | IPC_PERMISSIONS);

    if (queueId == -1)
    {
        perror("msgget failed");
        return 1;
    }

    // Prepare three Jobs
    JobMessage jobs[3]{};

    jobs[0].mtype = LOW;
    jobs[0].job.jobId = 101;
    jobs[0].job.priority = LOW;

    jobs[1].mtype = MEDIUM;
    jobs[1].job.jobId = 102;
    jobs[1].job.priority = MEDIUM;

    jobs[2].mtype = HIGH;
    jobs[2].job.jobId = 103;
    jobs[2].job.priority = HIGH;

    // Send LOW, MEDIUM, HIGH in this order
    for (int i = 0; i < 3; i++)
    {
        if (msgsnd(queueId, &jobs[i], sizeof(Job), 0) == -1)
        {
            perror("msgsnd failed");
            return 1;
        }
    }

    cout << "Three Jobs submitted in order: LOW, MEDIUM, HIGH"
         << endl;

    cout << "\nExpected receive order: HIGH, MEDIUM, LOW"
         << endl;

    int expectedIds[3] = {103, 102, 101};
    bool rightOrder = true;

    for (int i = 0; i < 3; i++)
    {
        JobMessage received{};
        ssize_t got = -1;

        for (long type = HIGH; type <= LOW && got == -1; type++)
        {
            got = msgrcv(queueId, &received, sizeof(Job), type, IPC_NOWAIT);
        }

        if (got == -1)
        {
            perror("msgrcv failed");
            return 1;
        }

        cout << "Received Job ID: " << received.job.jobId
             << " | Priority: " << received.mtype << endl;

        if (received.job.jobId != expectedIds[i])
        {
            rightOrder = false;
        }
    }

    if (!rightOrder)
    {
        cout << "\nPriority Queue Test failed: wrong order" << endl;
        return 1;
    }

    cout << "\nPriority Queue Test passed" << endl;

    return 0;
}
