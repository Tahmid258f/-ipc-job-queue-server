#include <iostream>
#include <sys/ipc.h>
#include <sys/msg.h>

#include "worker.hpp"
#include "ipc_config.hpp"

using namespace std;

int main()
{
    key_t key = ftok(IPC_KEY_PATH, IPC_PROJECT_ID);

    if (key == -1)
    {
        perror("ftok failed");
        return 1;
    }

    int queueId = msgget(key, IPC_PERMISSIONS);

    if (queueId == -1)
    {
        perror("msgget failed");
        return 1;
    }

    cout << "Connected to Queue: " << queueId << endl;

    // Send three jobs in LOW, MEDIUM, HIGH order
    int priorities[] = {LOW, MEDIUM, HIGH};

    for (int i = 0; i < 3; i++)
    {
        JobMessage message{};

        message.mtype = priorities[i];
        message.job.jobId = 101 + i;
        message.job.priority =
            static_cast<JobPriority>(priorities[i]);

        if (msgsnd(queueId, &message, sizeof(Job), 0) == -1)
        {
            perror("msgsnd failed");
            return 1;
        }
    }

    cout << "\n--- Receiving Jobs ---" << endl;

    for (int i = 0; i < 3; i++)
    {
        Job receivedJob{};

        if (!receiveJob(queueId, receivedJob))
        {
            cout << "Failed to receive Job." << endl;
            return 1;
        }

        cout << "Received Job ID: "
             << receivedJob.jobId
             << " | Priority: "
             << receivedJob.priority << endl;
    }

    return 0;
}