
#include <iostream>
#include <unistd.h>
#include <csignal>
#include <cstdint>
#include <vector>
#include <algorithm>
#include <string>
#include <sstream>
#include <sys/ipc.h>
#include <sys/msg.h>
#include <cerrno>
#include <cstdio>

#include "worker.hpp"
#include "ipc_config.hpp"

using namespace std;

volatile sig_atomic_t workerShutdownRequested = 0;

void handleShutdownSignal(int signal)
{
    if (signal == SIGTERM)
        workerShutdownRequested = 1;
}

uint64_t calculateFactorial(int number)
{
    if (number < 0 || number > 20)
        return 0;

    uint64_t result = 1;

    for (int i = 1; i <= number; i++)
        result *= i;

    return result;
}

bool isPrime(int number)
{
    if (number <= 1)
        return false;

    for (int i = 2; i <= number / i; i++)
    {
        if (number % i == 0)
            return false;
    }

    return true;
}

uint64_t calculateSummation(int number)
{
    if (number < 0)
        return 0;

    uint64_t result = 0;

    for (int i = 1; i <= number; i++)
        result += i;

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
    if (terms < 0 || terms > 93)
        return "Invalid input";

    unsigned long long first = 0;
    unsigned long long second = 1;

    stringstream output;

    for (int i = 0; i < terms; i++)
    {
        if (i > 0)
            output << " ";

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
        perror("msgget failed");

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
        return false;

    job = message.job;

    return true;
}

void displayWorkerJob(const Job &job)
{
    cout << "Worker received Job ID: "
         << job.jobId << endl;

    cout << "Job Type: " << job.jobType << endl;
    cout << "Input Number: " << job.inputNumber << endl;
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

    bool success =
        result != "Invalid factorial input" &&
        result != "Invalid summation input" &&
        result != "Invalid sorting input" &&
        result != "Invalid Fibonacci input" &&
        result != "Unknown job type";

    snprintf(job.result, sizeof(job.result), "%s", result.c_str());

    job.status = success ? COMPLETED : FAILED;

    cout << "Worker " << workerId
         << " completed Job ID: " << job.jobId
         << " | Result: " << job.result << endl;

    return success;
}

void runWorker(int workerId, SharedMemoryData *sharedData, int semid)
{
    workerShutdownRequested = 0;

    signal(SIGTERM, handleShutdownSignal);

    cout << "Worker " << workerId
         << " started. PID: " << getpid() << endl;

    int queueId = connectToWorkerQueue();

    if (queueId == -1)
        return;

    if (workerId < 1 || workerId > MAX_WORKERS)
    {
        cerr << "Invalid Worker ID." << endl;
        return;
    }

    int index = workerId - 1;

    if (!lockSharedMemory(semid))
        return;

    sharedData->workers[index].workerId = workerId;
    sharedData->workers[index].pid = getpid();
    sharedData->workers[index].status = WORKER_IDLE;
    sharedData->workers[index].currentJobId = 0;

    unlockSharedMemory(semid);

    while (!workerShutdownRequested)
    {
        Job job{};

        if (!receiveJob(queueId, job))
        {
            if (errno == ENOMSG || errno == EINTR)
            {
                usleep(10000);
                continue;
            }

            perror("Worker msgrcv failed");
            break;
        }

        displayWorkerJob(job);

        job.status = RUNNING;
        job.workerPid = getpid();

        if (!lockSharedMemory(semid))
            continue;

        bool added = addJobToSharedMemory(sharedData, job);

        if (added)
        {
            sharedData->workers[index].status = WORKER_BUSY;
            sharedData->workers[index].currentJobId = job.jobId;
        }

        unlockSharedMemory(semid);

        if (!added)
            continue;

        executeJob(job, workerId);

        if (!lockSharedMemory(semid))
            continue;

        updateJobInSharedMemory(sharedData, job);

        if (job.status == COMPLETED)
            sharedData->workers[index].completedJobs++;

        sharedData->workers[index].status = WORKER_IDLE;
        sharedData->workers[index].currentJobId = 0;

        unlockSharedMemory(semid);
    }

    cout << "Worker " << workerId
         << " shutting down." << endl;
}
