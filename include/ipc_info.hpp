#ifndef IPC_INFO_HPP
#define IPC_INFO_HPP

struct QueueInfo
{
    int id;
    int key;
    int mode;
    int messages;
    int bytes;
    int maxBytes;
    int lastSendPid;
    int lastReceivePid;
    long lastSendTime;
    long lastReceiveTime;
};

struct MemoryInfo
{
    int id;
    int key;
    int mode;
    int size;
    int attached;
    int creatorPid;
    int lastPid;
    long lastAttachTime;
};

struct SemaphoreInfo
{
    int id;
    int key;
    int mode;
    int value;
    int lastPid;
    int waiting;
    long lastOperationTime;
};

bool readQueueInfo(char projectId, QueueInfo &info);
bool readMemoryInfo(MemoryInfo &info);
bool readSemaphoreInfo(SemaphoreInfo &info);

#endif
