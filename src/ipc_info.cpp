#include <sys/ipc.h>
#include <sys/msg.h>
#include <sys/shm.h>
#include <sys/sem.h>

#include "ipc_info.hpp"
#include "ipc_config.hpp"

bool readQueueInfo(char projectId, QueueInfo &info)
{
    key_t key = ftok(IPC_KEY_PATH, projectId);

    if (key == -1)
        return false;

    int id = msgget(key, IPC_PERMISSIONS);
    struct msqid_ds data;

    if (id == -1 || msgctl(id, IPC_STAT, &data) == -1)
        return false;

    info.id = id;
    info.key = key;
    info.mode = data.msg_perm.mode & 0777;
    info.messages = data.msg_qnum;
#ifdef __linux__
    info.bytes = data.__msg_cbytes;
#else
    info.bytes = data.msg_cbytes;
#endif
    info.maxBytes = data.msg_qbytes;
    info.lastSendPid = data.msg_lspid;
    info.lastReceivePid = data.msg_lrpid;
    info.lastSendTime = data.msg_stime;
    info.lastReceiveTime = data.msg_rtime;

    return true;
}

bool readMemoryInfo(MemoryInfo &info)
{
    key_t key = ftok(IPC_KEY_PATH, 'S');

    if (key == -1)
        return false;

    int id = shmget(key, 0, IPC_PERMISSIONS);
    struct shmid_ds data;

    if (id == -1 || shmctl(id, IPC_STAT, &data) == -1)
        return false;

    info.id = id;
    info.key = key;
    info.mode = data.shm_perm.mode & 0777;
    info.size = data.shm_segsz;
    info.attached = data.shm_nattch;
    info.creatorPid = data.shm_cpid;
    info.lastPid = data.shm_lpid;
    info.lastAttachTime = data.shm_atime;

    return true;
}

bool readSemaphoreInfo(SemaphoreInfo &info)
{
    key_t key = ftok(IPC_KEY_PATH, 'M');

    if (key == -1)
        return false;

    int id = semget(key, 1, IPC_PERMISSIONS);

    if (id == -1)
        return false;

    union Semun
    {
        int val;
        struct semid_ds *buf;
        unsigned short *array;
    } argument{};

    struct semid_ds data;
    argument.buf = &data;

    if (semctl(id, 0, IPC_STAT, argument) == -1)
        return false;

    info.id = id;
    info.key = key;
    info.mode = data.sem_perm.mode & 0777;
    info.value = semctl(id, 0, GETVAL);
    info.lastPid = semctl(id, 0, GETPID);
    info.waiting = semctl(id, 0, GETNCNT);
    info.lastOperationTime = data.sem_otime;

    return true;
}
