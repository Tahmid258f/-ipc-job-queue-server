#ifndef WORKER_HPP
#define WORKER_HPP

#include "job.hpp"
#include <cstdint>
#include <vector>
#include <string>
#include <csignal>
#include "shared_memory.hpp"
#include "semaphore.hpp"

uint64_t calculateFactorial(int number);
bool isPrime(int number);
uint64_t calculateSummation(int number);
std::vector<int> sortNumbers(const std::vector<int> &numbers);
std::string generateFibonacci(int terms);
bool countWords(const char *path, std::string &result);
int connectToWorkerQueue();
bool receiveJob(int queueId, Job &job);
int connectToResultQueue();
void sendResult(int resultQueueId, const Job &job);

bool executeJob(Job &job, int workerId);
void runJobWithTimeout(Job &job, int workerId, SharedMemoryData *sharedData, int semid, int index);
void runWorker(int workerId, SharedMemoryData *sharedData, int semid);
void displayWorkerJob(const Job &job);

extern volatile sig_atomic_t shutdownRequested;
void handleShutdownSignal(int signal);
void handleJobSignal(int signal);

#endif