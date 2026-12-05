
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
#include <sys/wait.h>
#include <sys/resource.h>
#include <cerrno>
#include <cstdio>
#include <ctime>
#include <cstring>
#include <fcntl.h>

#include "worker.hpp"
#include "job.hpp"
#include "ipc_config.hpp"
#include "shared_memory.hpp"
#include "semaphore.hpp"
#include "logger.hpp"
#include "job_manager.hpp"

using namespace std;

volatile sig_atomic_t shutdownRequested = 0;
volatile sig_atomic_t alarmFired = 0;
volatile sig_atomic_t cancelSignal = 0;

SharedMemoryData *workerShared = nullptr;
int workerSemid = -1;

// Signal Handler
void handleShutdownSignal(int signal)
{
    if (signal == SIGTERM)
    {
        shutdownRequested = 1;
    }
}

void handleJobSignal(int signal)
{
    if (signal == SIGALRM)
    {
        alarmFired = 1;
    }

    if (signal == SIGUSR1)
    {
        cancelSignal = 1;
    }
}

// ==================================
// FACTORIAL
// ==================================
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

// ==================================
// PRIME CHECK
// ==================================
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

// ==================================
// SUMMATION
// ==================================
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

// ==================================
// SORTING
// ==================================
vector<int> sortNumbers(const vector<int> &numbers)
{
    vector<int> sortedNumbers = numbers;

    sort(sortedNumbers.begin(), sortedNumbers.end());

    return sortedNumbers;
}

// ==================================
// FIBONACCI
// ==================================
string generateFibonacci(int terms)
{
    if (terms < 0 || terms > MAX_FIBONACCI)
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

// ==================================
// CONNECT TO MESSAGE QUEUE
// ==================================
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

int connectToResultQueue()
{
    key_t key = ftok(IPC_KEY_PATH, RESULT_PROJECT_ID);

    if (key == -1)
    {
        perror("Result Queue ftok failed");
        return -1;
    }

    int resultQueueId = msgget(key, IPC_PERMISSIONS);

    if (resultQueueId == -1)
    {
        perror("Result Queue msgget failed");
        return -1;
    }

    return resultQueueId;
}

void sendResult(int resultQueueId, const Job &job)
{
    JobMessage message{};

    message.mtype = job.clientId;
    message.job = job;

    for (int i = 0; i < 10; i++)
    {
        if (msgsnd(resultQueueId, &message, sizeof(Job), IPC_NOWAIT) != -1)
            return;

        if (errno != EAGAIN)
            break;

        usleep(100000);
    }

    cerr << "Result for Job ID " << job.jobId
         << " could not be sent." << endl;

    writeLog("Result for Job " + to_string(job.jobId) + " could not be sent to client " + to_string(job.clientId));
}

// ==================================
// RECEIVE JOB
// ==================================
bool receiveJob(int queueId, Job &job)
{
    JobMessage message{};
    ssize_t received = -1;

    if (workerShared != nullptr && workerShared->schedulerMode == SCHEDULER_FIFO)
    {
        received = msgrcv(queueId, &message, sizeof(Job), 0, IPC_NOWAIT);
    }
    else
    {
        for (long type = HIGH; type <= LOW && received == -1; type++)
        {
            received = msgrcv(queueId, &message, sizeof(Job), type, IPC_NOWAIT);

            if (received == -1 && errno != ENOMSG)
                break;
        }
    }

    if (received == -1)
    {
        if (errno == ENOMSG)
        {
            return false;
        }

        perror("msgrcv failed");
        return false;
    }

    job = message.job;

    return true;
}

// ==================================
// DISPLAY WORKER JOB
// ==================================
void displayWorkerJob(const Job &job)
{
    cout << "Worker received Job ID: "
         << job.jobId << endl;

    cout << "Job Type: "
         << job.jobType << endl;

    cout << "Input Number: "
         << job.inputNumber << endl;
}

// ==================================
// COUNT (RACE CONDITION DEMO)
// ==================================
void waitForOtherCounters()
{
    if (lockSharedMemory(workerSemid))
    {
        workerShared->raceReady++;
        unlockSharedMemory(workerSemid);
    }

    volatile int *ready = &workerShared->raceReady;
    time_t giveUp = time(nullptr) + 3;

    while (*ready < MAX_WORKERS && time(nullptr) < giveUp)
    {
    }
}

void countWithOthers(bool useLock)
{
    volatile int *counter = &workerShared->raceCounter;

    for (int i = 0; i < COUNT_TIMES; i++)
    {
        if (useLock)
            lockSharedMemory(workerSemid);

        int value = *counter;
        *counter = value + 1;

        if (useLock)
            unlockSharedMemory(workerSemid);
    }
}

// ==================================
// WORD COUNT
// ==================================
bool countWords(const char *path, string &result)
{
    int fd = open(path, O_RDONLY);

    if (fd == -1)
    {
        result = "Cannot open file: " + string(strerror(errno));
        return false;
    }

    char buffer[4096];
    long long lines = 0;
    long long words = 0;
    long long characters = 0;
    bool inWord = false;
    ssize_t n;

    while ((n = read(fd, buffer, sizeof(buffer))) > 0)
    {
        for (ssize_t i = 0; i < n; i++)
        {
            char c = buffer[i];
            characters++;

            if (c == '\n')
                lines++;

            if (c == ' ' || c == '\n' || c == '\t' || c == '\r' || c == '\v' || c == '\f')
            {
                inWord = false;
            }
            else if (!inWord)
            {
                inWord = true;
                words++;
            }
        }
    }

    if (n == -1)
    {
        result = "Cannot read file: " + string(strerror(errno));
        close(fd);
        return false;
    }

    close(fd);

    result = to_string(lines) + " lines, " + to_string(words) + " words, " + to_string(characters) + " characters";
    return true;
}

// ==================================
// EXECUTE JOB
// ==================================
bool executeJob(Job &job, int workerId)
{
    job.status = RUNNING;
    job.workerPid = getpid();

    string result;
    bool failed = false;

    switch (job.jobType)
    {
        case FACTORIAL:
            if (job.inputNumber < 0 || job.inputNumber > 20)
                result = "Invalid factorial input";
            else
                result = to_string(
                    calculateFactorial(job.inputNumber)
                );
            break;

        case PRIME_CHECK:
            result = isPrime(job.inputNumber)
                         ? "Prime"
                         : "Not Prime";
            break;

        case SUMMATION:
            if (job.inputNumber < 0)
                result = "Invalid summation input";
            else
                result = to_string(
                    calculateSummation(job.inputNumber)
                );
            break;

        case SORTING:
        {
            stringstream input(job.inputData);

            vector<int> numbers;
            int number;

            while (input >> number)
            {
                numbers.push_back(number);
            }

            if (numbers.empty())
            {
                result = "Invalid sorting input";
            }
            else
            {
                vector<int> sorted = sortNumbers(numbers);
                stringstream output;

                for (size_t i = 0; i < sorted.size(); i++)
                {
                    if (i > 0)
                    {
                        output << " ";
                    }

                    output << sorted[i];
                }

                result = output.str();
            }

            break;
        }

        case FIBONACCI:
            result = generateFibonacci(job.inputNumber);

            if (result == "Invalid input")
            {
                result = "Invalid Fibonacci input";
            }
            break;

        case COUNT:
            if (workerShared == nullptr || job.inputNumber < 0 || job.inputNumber > 1)
            {
                result = "Invalid count input";
            }
            else
            {
                waitForOtherCounters();
                countWithOthers(job.inputNumber == 1);

                result = "Added " + to_string(COUNT_TIMES) +
                         (job.inputNumber == 1 ? " with the semaphore" : " without the semaphore");
            }
            break;

        case SLEEP:
            if (job.inputNumber < 1 || job.inputNumber > MAX_SLEEP)
            {
                result = "Invalid sleep input";
            }
            else
            {
                unsigned int left = job.inputNumber;

                while (left > 0)
                {
                    left = sleep(left);
                }

                result = "Slept " + to_string(job.inputNumber) + " seconds";
            }
            break;

        case WORD_COUNT:
            failed = !countWords(job.inputData, result);
            break;

        default:
            result = "Unknown job type";
            break;
    }

    if (failed ||
        result == "Invalid factorial input" ||
        result == "Invalid summation input" ||
        result == "Invalid sorting input" ||
        result == "Invalid Fibonacci input" ||
        result == "Invalid sleep input" ||
        result == "Invalid count input" ||
        result == "Unknown job type")
    {
        job.status = FAILED;

        snprintf(
            job.result,
            sizeof(job.result),
            "%s",
            result.c_str()
        );

        return false;
    }

    snprintf(
        job.result,
        sizeof(job.result),
        "%s",
        result.c_str()
    );

    job.status = COMPLETED;

    cout << "Worker " << workerId
         << " completed Job ID: " << job.jobId
         << " | Result: " << job.result << endl;

    return true;
}

// ==================================
// RUN JOB IN A CHILD PROCESS
// ==================================
bool cancelRequestedFor(SharedMemoryData *sharedData, int semid, int index, int jobId)
{
    bool cancel = false;

    if (lockSharedMemory(semid))
    {
        if (sharedData->workers[index].cancelJobId == jobId)
        {
            cancel = true;
        }

        sharedData->workers[index].cancelJobId = 0;

        unlockSharedMemory(semid);
    }

    return cancel;
}

void runJobWithTimeout(Job &job, int workerId, SharedMemoryData *sharedData, int semid, int index)
{
    int fd[2];

    if (pipe(fd) == -1)
    {
        executeJob(job, workerId);
        return;
    }

    pid_t child = fork();

    if (child == -1)
    {
        close(fd[0]);
        close(fd[1]);
        executeJob(job, workerId);
        return;
    }

    if (child == 0)
    {
        close(fd[0]);

        executeJob(job, workerId);

        const char *data = (const char *)&job;
        size_t sent = 0;

        while (sent < sizeof(Job))
        {
            ssize_t n = write(fd[1], data + sent, sizeof(Job) - sent);

            if (n <= 0)
                break;

            sent += n;
        }

        close(fd[1]);
        _exit(0);
    }

    close(fd[1]);

    alarmFired = 0;
    alarm(JOB_TIMEOUT);

    Job finished{};
    char *buffer = (char *)&finished;
    size_t received = 0;
    JobStatus stopStatus = FAILED;
    string stopReason = "";

    while (received < sizeof(Job))
    {
        if (alarmFired)
        {
            stopStatus = TIMED_OUT;
            stopReason = "Timed out after " + to_string(JOB_TIMEOUT) + " seconds";
            break;
        }

        if (cancelSignal)
        {
            cancelSignal = 0;

            if (cancelRequestedFor(sharedData, semid, index, job.jobId))
            {
                stopStatus = CANCELLED;
                stopReason = "Cancelled by user";
                break;
            }
        }

        if (shutdownRequested)
        {
            stopReason = "Stopped because the server shut down";
            break;
        }

        ssize_t n = read(fd[0], buffer + received, sizeof(Job) - received);

        if (n > 0)
            received += n;
        else if (n == -1 && errno == EINTR)
            continue;
        else
            break;
    }

    alarm(0);
    close(fd[0]);

    struct rusage usage{};

    if (received == sizeof(Job))
    {
        job = finished;
        job.workerPid = getpid();
        wait4(child, nullptr, 0, &usage);
        job.cpuUs = usage.ru_utime.tv_sec * 1000000 + usage.ru_utime.tv_usec +
                    usage.ru_stime.tv_sec * 1000000 + usage.ru_stime.tv_usec;
        return;
    }

    kill(child, SIGKILL);
    wait4(child, nullptr, 0, &usage);
    job.cpuUs = usage.ru_utime.tv_sec * 1000000 + usage.ru_utime.tv_usec +
                usage.ru_stime.tv_sec * 1000000 + usage.ru_stime.tv_usec;

    if (stopReason == "")
        stopReason = "Job process ended without a result";

    job.status = stopStatus;
    job.workerPid = getpid();

    snprintf(job.result, sizeof(job.result), "%s", stopReason.c_str());

    cout << "Worker " << workerId
         << " stopped Job ID: " << job.jobId
         << " | " << job.result << endl;
}

// ==================================
// RUN WORKER
// ==================================
void runWorker(
    int workerId,
    SharedMemoryData *sharedData,
    int semid
)
{
    shutdownRequested = 0;
    workerShared = sharedData;
    workerSemid = semid;

    // Ignore SIGINT (Ctrl+C) so only the server's SIGTERM stops workers
    struct sigaction ignoreAction{};

    ignoreAction.sa_handler = SIG_IGN;
    sigemptyset(&ignoreAction.sa_mask);
    ignoreAction.sa_flags = 0;

    if (sigaction(SIGINT, &ignoreAction, nullptr) == -1)
    {
        cerr << "Worker " << workerId
             << ": Failed to ignore SIGINT." << endl;
        return;
    }

    // Handle SIGTERM
    struct sigaction termAction{};

    termAction.sa_handler = handleShutdownSignal;
    sigemptyset(&termAction.sa_mask);
    termAction.sa_flags = 0;

    if (sigaction(SIGTERM, &termAction, nullptr) == -1)
    {
        cerr << "Worker " << workerId
             << ": Failed to configure SIGTERM." << endl;
        return;
    }

    struct sigaction jobAction{};

    jobAction.sa_handler = handleJobSignal;
    sigemptyset(&jobAction.sa_mask);
    jobAction.sa_flags = 0;

    if (sigaction(SIGALRM, &jobAction, nullptr) == -1 ||
        sigaction(SIGUSR1, &jobAction, nullptr) == -1)
    {
        cerr << "Worker " << workerId
             << ": Failed to configure job signals." << endl;
        return;
    }

    cout << "Worker " << workerId
         << " started. PID: " << getpid() << endl;

    writeLog("Worker " + to_string(workerId) + " started");

    // Connect to Message Queue
    int queueId = connectToWorkerQueue();

    if (queueId == -1)
    {
        cerr << "Worker " << workerId
             << " could not connect to queue." << endl;
        return;
    }

    cout << "Worker " << workerId
         << " connected to Message Queue." << endl;

    int resultQueueId = connectToResultQueue();

    if (resultQueueId == -1)
    {
        cerr << "Worker " << workerId
             << " could not connect to Result Queue." << endl;
        return;
    }

    // Register Worker Information
    if (workerId < 1 || workerId > MAX_WORKERS)
    {
        cerr << "Invalid Worker ID." << endl;
        return;
    }

    int index = workerId - 1;

    if (lockSharedMemory(semid))
    {
        sharedData->workers[index].workerId = workerId;
        sharedData->workers[index].pid = getpid();
        sharedData->workers[index].status = WORKER_IDLE;
        sharedData->workers[index].currentJobId = 0;
        sharedData->workers[index].cancelJobId = 0;
        sharedData->workers[index].startedMs = currentTimeMs();
        sharedData->workers[index].restartAtMs = 0;

        unlockSharedMemory(semid);
    }
    else
    {
        cerr << "Worker " << workerId
             << " could not register in Shared Memory." << endl;
        return;
    }

    // Main Worker Loop
    while (!shutdownRequested)
    {
        Job job{};

        if (receiveJob(queueId, job))
        {
            displayWorkerJob(job);

            writeLog("Worker " + to_string(workerId) + " received Job " + to_string(job.jobId) +
                     " (" + jobTypeName(job.jobType) + ", " + priorityName(job.priority) + ")");

            job.status = RUNNING;
            job.workerPid = getpid();
            job.startMs = currentTimeMs();
            job.workerId = workerId;

            // Lock Shared Memory
            if (!lockSharedMemory(semid))
            {
                cerr << "Worker " << workerId
                     << " could not lock Shared Memory." << endl;
                runJobWithTimeout(job, workerId, sharedData, semid, index);
                job.endMs = currentTimeMs();
                sendResult(resultQueueId, job);
                continue;
            }

            // Move Job from PENDING to RUNNING in Shared Memory
            bool added = saveJobInSharedMemory(sharedData, job);

            // Update Worker Status to BUSY
            if (added)
            {
                sharedData->workers[index].status = WORKER_BUSY;
                sharedData->workers[index].currentJobId = job.jobId;
            }

            unlockSharedMemory(semid);

            if (!added)
            {
                cerr << "Worker " << workerId
                     << " could not add Job to Shared Memory." << endl;
            }

            // Execute Job
            runJobWithTimeout(job, workerId, sharedData, semid, index);
            job.endMs = currentTimeMs();

            bool retry = job.status == FAILED &&
                         string(job.result) == "Job process ended without a result" &&
                         job.retryCount < MAX_RETRIES;

            if (retry)
            {
                job.retryCount++;
                job.status = PENDING;
                job.workerId = 0;
                job.workerPid = 0;
                job.startMs = 0;
                job.endMs = 0;
                snprintf(job.result, sizeof(job.result), "Retry %d of %d after the job process crashed",
                         job.retryCount, MAX_RETRIES);
            }
            else
            {
                sendResult(resultQueueId, job);
            }

            if (retry)
                writeLog("Worker " + to_string(workerId) + " will retry Job " + to_string(job.jobId) + " (" +
                         to_string(job.retryCount) + " of " + to_string(MAX_RETRIES) + ") because its process crashed");
            else if (job.status == COMPLETED)
                writeLog("Worker " + to_string(workerId) + " completed Job " + to_string(job.jobId) + ": " + job.result);
            else if (job.status == TIMED_OUT)
                writeLog("Worker " + to_string(workerId) + " stopped Job " + to_string(job.jobId) + ": " + job.result);
            else if (job.status == CANCELLED)
                writeLog("Worker " + to_string(workerId) + " cancelled Job " + to_string(job.jobId));
            else
                writeLog("Worker " + to_string(workerId) + " failed Job " + to_string(job.jobId) + ": " + job.result);

            // Lock Shared Memory Again
            if (!lockSharedMemory(semid))
            {
                cerr << "Worker " << workerId
                     << " could not lock Shared Memory for update."
                     << endl;
                continue;
            }

            // Save Final Job Result
            updateJobInSharedMemory(sharedData, job);

            // Update Completed Jobs Count
            if (job.status == COMPLETED)
            {
                sharedData->workers[index].completedJobs++;
            }
            else if (job.status != CANCELLED && !retry)
            {
                sharedData->workers[index].failedJobs++;
            }

            // Worker Becomes IDLE
            sharedData->workers[index].status = WORKER_IDLE;
            sharedData->workers[index].currentJobId = 0;

            unlockSharedMemory(semid);

            if (retry)
            {
                JobMessage message{};
                message.mtype = job.priority;
                message.job = job;

                if (msgsnd(queueId, &message, sizeof(Job), IPC_NOWAIT) == -1)
                {
                    job.status = FAILED;
                    job.endMs = currentTimeMs();
                    snprintf(job.result, sizeof(job.result), "Job process crashed and the job queue was full for a retry");

                    if (lockSharedMemory(semid))
                    {
                        updateJobInSharedMemory(sharedData, job);
                        sharedData->workers[index].failedJobs++;
                        unlockSharedMemory(semid);
                    }

                    sendResult(resultQueueId, job);
                }
            }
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

    // Worker Shutdown
    cout << "Worker " << workerId
         << " shutting down." << endl;

    writeLog("Worker " + to_string(workerId) + " shutting down");
}
