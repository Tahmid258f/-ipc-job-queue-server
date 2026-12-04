#include <iostream>
#include <sys/ipc.h>
#include <sys/msg.h>
#include <sys/shm.h>
#include <sys/sem.h>
#include <cstdio>

#include "cleanup.hpp"
#include "semaphore.hpp"
#include "ipc_config.hpp"
#include "logger.hpp"

using namespace std;

bool removeOldIpc()
{
    key_t queueKey = ftok(IPC_KEY_PATH, IPC_PROJECT_ID);
    key_t resultKey = ftok(IPC_KEY_PATH, RESULT_PROJECT_ID);
    key_t shmKey = ftok(IPC_KEY_PATH, 'S');
    key_t semKey = ftok(IPC_KEY_PATH, 'M');

    if (queueKey == -1 || resultKey == -1 || shmKey == -1 || semKey == -1)
    {
        perror("ftok failed");
        return false;
    }

    int oldShmid = shmget(shmKey, 0, IPC_PERMISSIONS);

    if (oldShmid != -1)
    {
        struct shmid_ds info;

        if (shmctl(oldShmid, IPC_STAT, &info) == 0 && info.shm_nattch > 0)
        {
            cerr << "Another server or its workers are still running." << endl;
            cerr << "Stop them first, then start the server again." << endl;
            return false;
        }

        shmctl(oldShmid, IPC_RMID, nullptr);
        cout << "Removed old Shared Memory from previous run." << endl;
    }

    int oldQueueId = msgget(queueKey, IPC_PERMISSIONS);

    if (oldQueueId != -1)
    {
        struct msqid_ds info;

        if (msgctl(oldQueueId, IPC_STAT, &info) == 0 && info.msg_qnum > 0)
        {
            cout << "Old Message Queue had " << info.msg_qnum
                 << " unfinished jobs. They are removed." << endl;

            writeLog("Removed " + to_string(info.msg_qnum) + " unfinished jobs from previous run");
        }

        msgctl(oldQueueId, IPC_RMID, nullptr);
        cout << "Removed old Message Queue from previous run." << endl;
        writeLog("Removed old IPC resources from previous run");
    }

    int oldResultQueueId = msgget(resultKey, IPC_PERMISSIONS);

    if (oldResultQueueId != -1)
    {
        msgctl(oldResultQueueId, IPC_RMID, nullptr);
        cout << "Removed old Result Queue from previous run." << endl;
    }

    int oldSemid = semget(semKey, 0, IPC_PERMISSIONS);

    if (oldSemid != -1)
    {
        semctl(oldSemid, 0, IPC_RMID);
        cout << "Removed old Semaphore from previous run." << endl;
    }

    return true;
}

void cleanupIpc(int queueId, int resultQueueId, int shmid, SharedMemoryData *sharedData, int semid)
{
    writeLog("Removing IPC resources");

    if (sharedData != nullptr)
    {
        detachSharedMemory(sharedData);
    }

    if (shmid != -1)
    {
        if (shmctl(shmid, IPC_RMID, nullptr) == -1)
        {
            perror("Shared Memory removal failed");
        }
        else
        {
            cout << "Shared Memory removed successfully." << endl;
        }
    }

    if (semid != -1)
    {
        removeSemaphore(semid);
    }

    if (queueId != -1)
    {
        if (msgctl(queueId, IPC_RMID, nullptr) == -1)
        {
            perror("Message Queue removal failed");
        }
        else
        {
            cout << "Message Queue removed successfully." << endl;
        }
    }

    if (resultQueueId != -1)
    {
        if (msgctl(resultQueueId, IPC_RMID, nullptr) == -1)
        {
            perror("Result Queue removal failed");
        }
        else
        {
            cout << "Result Queue removed successfully." << endl;
        }
    }
}
