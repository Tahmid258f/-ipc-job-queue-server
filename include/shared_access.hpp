#ifndef SHARED_ACCESS_HPP
#define SHARED_ACCESS_HPP

#include <string>

#include "shared_memory.hpp"

SharedMemoryData *openSharedMemory(int &semid);
bool setSchedulerMode(int mode);
std::string schedulerName(int mode);

#endif
