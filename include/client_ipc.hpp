#ifndef CLIENT_IPC_HPP
#define CLIENT_IPC_HPP

#include "job.hpp"

// Connect to server message queue
int connectToMessageQueue();

// Submit job to server
bool submitJob(int queueId, const Job &job);

#endif
