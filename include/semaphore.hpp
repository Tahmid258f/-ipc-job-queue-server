
#ifndef SEMAPHORE_HPP
#define SEMAPHORE_HPP

int createSemaphore();
bool lockSharedMemory(int semid);
bool unlockSharedMemory(int semid);
bool removeSemaphore(int semid);

#endif
