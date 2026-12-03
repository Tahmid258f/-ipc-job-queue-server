
#ifndef WORKER_HPP
#define WORKER_HPP

#include "job.hpp"
#include "shared_memory.hpp"
#include "semaphore.hpp"

#include <cstdint>
#include <vector>
#include <string>
#include <csignal>

uint64_t calculateFactorial(int number);
bool isPrime(int number);
uint64_t calculateSummation(int number);
std::vector<int> sortNumbers(const std::vector<int> &numbers);
std::string generateFibonacci(int terms);

int connectToWorkerQueue();
bool receiveJob(int queueId, Job &job);

bool executeJob(Job &job, int workerId);

void runWorker(int workerId, SharedMemoryData *sharedData, int semid);

void displayWorkerJob(const Job &job);

extern volatile sig_atomic_t workerShutdownRequested;
void handleShutdownSignal(int signal);

#endif
