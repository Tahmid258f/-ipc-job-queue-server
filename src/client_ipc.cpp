#include <iostream>
#include <sys/ipc.h>
#include <sys/msg.h>
#include <cerrno>
#include <unistd.h>

#include "client_ipc.hpp"
#include "ipc_config.hpp"
#include "job_manager.hpp"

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
    message.job.submitMs = currentTimeMs();

    // Send job to message queue
    if (msgsnd(queueId, &message, sizeof(Job), IPC_NOWAIT) == -1)
    {
        if (errno == EAGAIN)
            cout << "Job queue is full. Try again later." << endl;
        else
            perror("msgsnd failed");

        return false;
    }

    cout << "Job submitted successfully!" << endl;

    return true;
}

int getResultQueue()
{
    key_t key = ftok(IPC_KEY_PATH, RESULT_PROJECT_ID);

    if (key == -1)
        return -1;

    return msgget(key, IPC_PERMISSIONS);
}

bool receiveResult(int resultQueueId, int clientId, Job &job, int waitSeconds)
{
    JobMessage message{};

    for (int i = 0; i <= waitSeconds * 10; i++)
    {
        if (msgrcv(resultQueueId, &message, sizeof(Job), clientId, IPC_NOWAIT) != -1)
        {
            job = message.job;
            return true;
        }

        if (errno != ENOMSG)
            return false;

        if (i < waitSeconds * 10)
            usleep(100000);
    }

    return false;
}
