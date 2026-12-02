#include <iostream>
#include <unistd.h>
#include "worker.hpp"
#include "job.hpp"
#include <cstdint>
#include <vector>
#include <algorithm>
#include <string>
#include <sstream>
#include <sys/ipc.h>
#include <sys/msg.h>
#include "ipc_config.hpp"
#include "shared_memory.hpp"
#include "semaphore.hpp"
#include <cerrno>
#include <cstdio>

volatile sig_atomic_t shutdownRequested = 0;
void handleShutdownSignal(int signal)
{
    if (signal == SIGTERM)
    {
        shutdownRequested = 1;
    }
}

using namespace std;

uint64_t calculateFactorial(int number)
{
    if (number < 0 || number > 20)
    {
        return 0;
    }

    uint64_t result = 1;

    for (int i = 1; i <= number; i++)
    {
        result *= i;
    }

    return result;
}

bool isPrime(int number)
{
    if (number <= 1)
    {
        return false;
    }

    for (int i = 2; i <= number / i; i++)
    {
        if (number % i == 0)
        {
            return false;
        }
    }

    return true;
}

uint64_t calculateSummation(int number)
{
    if (number < 0)
    {
        return 0;
    }

    uint64_t result = 0;

    for (int i = 1; i <= number; i++)
    {
        result += i;
    }

    return result;
}
vector<int> sortNumbers(const vector<int> &numbers)
{
    vector<int> sortedNumbers = numbers;

    sort(sortedNumbers.begin(), sortedNumbers.end());

    return sortedNumbers;
}
string generateFibonacci(int terms)
{
    if (terms < 0 || terms > 90)
    {
        return "Invalid input";
    }

    unsigned long long first = 0;
    unsigned long long second = 1;

    stringstream output;

    for (int i = 0; i < terms; i++)
    {
        if (i > 0)
        {
            output << " ";
        }

        output << first;

        unsigned long long next = first + second;
        first = second;
        second = next;
    }

    return output.str();
}
int connectToWorkerQueue()
{
    key_t key = ftok(IPC_KEY_PATH, IPC_PROJECT_ID);

    if (key == -1)
    {
        perror("ftok failed");
        return -1;
    }

    int queueId = msgget(key, IPC_PERMISSIONS);

    if (queueId == -1)
    {
        perror("msgget failed");
        return -1;
    }

    return queueId;
}
bool receiveJob(int queueId, Job &job)
{
    JobMessage message{};

    ssize_t received = msgrcv(
        queueId,
        &message,
        sizeof(Job),
        -3,
        IPC_NOWAIT
    );

    if (received == -1)
    {
        if (errno == ENOMSG)
            return false;

        perror("msgrcv failed");
        return false;
    }

    job = message.job;
    return true;
}
void displayWorkerJob(const Job &job)
{
    cout << "Worker received Job ID: "
         << job.jobId << endl;

    cout << "Job Type: "
         << job.jobType << endl;

    cout << "Input Number: "
         << job.inputNumber << endl;
}
bool executeJob(Job &job, int workerId)
{
    job.status = RUNNING;
    job.workerPid = getpid();

    string result;

    switch (job.jobType)
    {
        case FACTORIAL:
            if (job.inputNumber < 0 || job.inputNumber > 20)
                result = "Invalid factorial input";
            else
                result = to_string(calculateFactorial(job.inputNumber));
            break;

        case PRIME_CHECK:
            result = isPrime(job.inputNumber) ? "Prime" : "Not Prime";
            break;

        case SUMMATION:
            if (job.inputNumber < 0)
                result = "Invalid summation input";
            else
                result = to_string(calculateSummation(job.inputNumber));
            break;

        case SORTING:
        {
            stringstream input(job.inputData);
            vector<int> numbers;
            int number;

            while (input >> number)
                numbers.push_back(number);

            if (numbers.empty())
                result = "Invalid sorting input";
            else
            {
                vector<int> sorted = sortNumbers(numbers);
                stringstream output;

                for (size_t i = 0; i < sorted.size(); i++)
                {
                    if (i > 0)
                        output << " ";

                    output << sorted[i];
                }

                result = output.str();
            }
            break;
        }

        case FIBONACCI:
            result = generateFibonacci(job.inputNumber);

            if (result == "Invalid input")
                result = "Invalid Fibonacci input";
            break;

        default:
            result = "Unknown job type";
            break;
    }

    if (result == "Invalid factorial input" ||
        result == "Invalid summation input" ||
        result == "Invalid sorting input" ||
        result == "Invalid Fibonacci input" ||
        result == "Unknown job type")
    {
        job.status = FAILED;
        snprintf(job.result, sizeof(job.result), "%s", result.c_str());
        return false;
    }

    snprintf(job.result, sizeof(job.result), "%s", result.c_str());
    job.status = COMPLETED;

    cout << "Worker " << workerId
         << " completed Job ID: " << job.jobId
         << " | Result: " << job.result << endl;

    return true;
}
void runWorker(int workerId, SharedMemoryData *sharedData, int semid)
{
    shutdownRequested = 0;

    signal(SIGTERM, handleShutdownSignal);

    cout << "Worker " << workerId
         << " started. PID: " << getpid() << endl;

    int queueId = connectToWorkerQueue();

    if (queueId == -1)
    {
        cerr << "Worker " << workerId
             << " could not connect to queue." << endl;
        return;
    }

    cout << "Worker " << workerId
         << " connected to Message Queue." << endl;

 while (!shutdownRequested)
{
    Job job{};

    if (receiveJob(queueId, job))
{
    displayWorkerJob(job);

    // Update job status to RUNNING
    job.status = RUNNING;
    job.workerPid = getpid();

    // Lock Shared Memory
    if (!lockSharedMemory(semid))
    {
        cerr << "Worker " << workerId
             << " could not lock Shared Memory." << endl;
        continue;
    }

    // Add the received job to Shared Memory
    bool added = addJobToSharedMemory(sharedData, job);

    // Unlock Shared Memory
    unlockSharedMemory(semid);

    if (!added)
    {
        cerr << "Worker " << workerId
             << " could not add Job to Shared Memory." << endl;
        continue;
    }

    // Execute the job
    executeJob(job, workerId);

    // Lock Shared Memory again
    if (!lockSharedMemory(semid))
    {
        cerr << "Worker " << workerId
             << " could not lock Shared Memory for update." << endl;
        continue;
    }

    // Save final status and result
    updateJobInSharedMemory(sharedData, job);

    // Unlock Shared Memory
    unlockSharedMemory(semid);
}
    else if (errno == ENOMSG)
    {
        usleep(10000);
    }
    else
    {
        break;
    }
}

    cout << "Worker " << workerId
         << " shutting down." << endl;
}