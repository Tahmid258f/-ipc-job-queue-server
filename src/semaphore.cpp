
#include <iostream>
#include <sys/ipc.h>
#include <sys/sem.h>
#include <cstdio>

#include "semaphore.hpp"
#include "ipc_config.hpp"

using namespace std;

// Create Semaphore
int createSemaphore()
{
    key_t key = ftok(IPC_KEY_PATH, 'M');

    if (key == -1)
    {
        perror("Semaphore ftok failed");
        return -1;
    }

    int semid = semget(key, 1, IPC_CREAT | IPC_PERMISSIONS);

    if (semid == -1)
    {
        perror("semget failed");
        return -1;
    }

    union Semun
    {
        int val;
        struct semid_ds *buf;
        unsigned short *array;
    } argument{};

    argument.val = 1;

    if (semctl(semid, 0, SETVAL, argument) == -1)
    {
        perror("semctl SETVAL failed");
        semctl(semid, 0, IPC_RMID);
        return -1;
    }

    cout << "Semaphore created. ID: " << semid << endl;

    return semid;
}

// Lock Shared Memory
bool lockSharedMemory(int semid)
{
    struct sembuf operation{};

    operation.sem_num = 0;
    operation.sem_op = -1;
    operation.sem_flg = SEM_UNDO;

    if (semop(semid, &operation, 1) == -1)
    {
        perror("Semaphore lock failed");
        return false;
    }

    return true;
}

// Unlock Shared Memory
bool unlockSharedMemory(int semid)
{
    struct sembuf operation{};

    operation.sem_num = 0;
    operation.sem_op = 1;
    operation.sem_flg = SEM_UNDO;

    if (semop(semid, &operation, 1) == -1)
    {
        perror("Semaphore unlock failed");
        return false;
    }

    return true;
}

// Remove Semaphore
bool removeSemaphore(int semid)
{
    if (semctl(semid, 0, IPC_RMID) == -1)
    {
        perror("Semaphore removal failed");
        return false;
    }

    cout << "Semaphore removed successfully." << endl;

    return true;
}
