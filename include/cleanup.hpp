#ifndef CLEANUP_HPP
#define CLEANUP_HPP

#include "shared_memory.hpp"

bool removeOldIpc();
void cleanupIpc(int queueId, int resultQueueId, int shmid, SharedMemoryData *sharedData, int semid);

#endif
