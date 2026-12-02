#include <iostream>
#include <sys/ipc.h>
#include <sys/msg.h>
#include <cerrno>

#include "client_ipc.hpp"
#include "ipc_config.hpp"

using namespace std;

// Connect to server message queue
int connectToMessageQueue()
{
    // Generate IPC key
    key_t key = ftok(IPC_KEY_PATH, IPC_PROJECT_ID);

    if (key == -1)
    {
        perror("ftok failed");
        return -1;
    }

    // Connect to existing message queue
    int queueId = msgget(key, IPC_PERMISSIONS);

    if (queueId == -1)
    {
        perror("msgget failed");
        return -1;
    }

    cout << "Connected to server message queue." << endl;

    return queueId;
}

// Submit job to server
bool submitJob(int queueId, const Job &job)
{
    JobMessage message{};

    // Set message type according to priority
    message.mtype = job.priority;

    // Copy job information
    message.job = job;

    // Send job to message queue
    if (msgsnd(queueId, &message, sizeof(Job), 0) == -1)
    {
        perror("msgsnd failed");
        return false;
    }

    cout << "Job submitted successfully!" << endl;

    return true;
}
