
#include <fstream>
#include <iostream>
#include <cstdio>
#include <cstring>
#include <sys/ipc.h>
#include <sys/shm.h>
#include <sys/sem.h>

#include "shared_memory.hpp"
#include "semaphore.hpp"
#include "ipc_config.hpp"

using namespace std;

// ==================================
// JOB TYPE NAME
// ==================================
const char* getJobTypeName(JobType type)
{
    switch (type)
    {
        case FACTORIAL: return "Factorial";
        case PRIME_CHECK: return "Prime Check";
        case SUMMATION: return "Summation";
        case SORTING: return "Sorting";
        case FIBONACCI: return "Fibonacci";
        case SLEEP: return "Sleep";
        case WORD_COUNT: return "Word Count";
        case COUNT: return "Count";
        default: return "Unknown";
    }
}

// ==================================
// JOB STATUS NAME
// ==================================
const char* getJobStatusName(JobStatus status)
{
    switch (status)
    {
        case PENDING: return "PENDING";
        case RUNNING: return "RUNNING";
        case COMPLETED: return "COMPLETED";
        case FAILED: return "FAILED";
        case CANCELLED: return "CANCELLED";
        case TIMED_OUT: return "TIMEOUT";
        case WAITING: return "WAITING";
        default: return "UNKNOWN";
    }
}

// ==================================
// WORKER STATUS NAME
// ==================================
const char* getWorkerStatusName(WorkerStatus status)
{
    switch (status)
    {
        case WORKER_IDLE: return "IDLE";
        case WORKER_BUSY: return "BUSY";
        case WORKER_RESTARTING: return "RESTARTING";
        case WORKER_CRASHED: return "CRASHED";
        default: return "UNKNOWN";
    }
}

// ==================================
// JSON SAFE STRING
// ==================================
void printJsonString(
    ostream& output,
    const char* value,
    size_t maxLength
)
{
    output << '"';

    for (size_t i = 0;
         i < maxLength && value[i] != '\0';
         i++)
    {
        unsigned char ch =
            static_cast<unsigned char>(value[i]);

        switch (ch)
        {
            case '"': output << "\\\""; break;
            case '\\': output << "\\\\"; break;
            case '\n': output << "\\n"; break;
            case '\r': output << "\\r"; break;
            case '\t': output << "\\t"; break;

            default:
                if (ch < 0x20)
                    output << ' ';
                else
                    output << static_cast<char>(ch);
        }
    }

    output << '"';
}

// ==================================
// WRITE DASHBOARD JSON
// ==================================
void writeDashboardJson(
    ostream& output,
    const SharedMemoryData& snapshot
)
{
    output << "{\n";

    output << "  \"totalWorkers\": "
           << MAX_WORKERS << ",\n";

    output << "  \"jobCount\": "
           << snapshot.jobCount << ",\n";

    // WORKER INFORMATION
    output << "  \"workers\": [\n";

    for (int i = 0; i < MAX_WORKERS; i++)
    {
        const WorkerInfo& worker =
            snapshot.workers[i];

        output << "    {\n";

        output << "      \"workerId\": "
               << worker.workerId << ",\n";

        output << "      \"pid\": "
               << worker.pid << ",\n";

        output << "      \"status\": ";

        printJsonString(
            output,
            getWorkerStatusName(worker.status),
            32
        );

        output << ",\n";

        output << "      \"currentJobId\": "
               << worker.currentJobId << ",\n";

        output << "      \"completedJobs\": "
               << worker.completedJobs << "\n";

        output << "    }";

        if (i < MAX_WORKERS - 1)
            output << ",";

        output << "\n";
    }

    output << "  ],\n";

    // JOB RESULTS
    output << "  \"jobs\": [\n";

    for (int i = 0; i < snapshot.jobCount; i++)
    {
        const Job& job = snapshot.jobs[i];

        output << "    {\n";

        output << "      \"jobId\": "
               << job.jobId << ",\n";

        output << "      \"clientId\": "
               << job.clientId << ",\n";

        output << "      \"jobType\": ";

        printJsonString(
            output,
            getJobTypeName(job.jobType),
            32
        );

        output << ",\n";

        output << "      \"priority\": "
               << job.priority << ",\n";

        output << "      \"status\": ";

        printJsonString(
            output,
            getJobStatusName(job.status),
            32
        );

        output << ",\n";

        output << "      \"inputNumber\": "
               << job.inputNumber << ",\n";

        output << "      \"workerPid\": "
               << job.workerPid << ",\n";

        output << "      \"inputData\": ";

        printJsonString(
            output,
            job.inputData,
            sizeof(job.inputData)
        );

        output << ",\n";

        output << "      \"result\": ";

        printJsonString(
            output,
            job.result,
            sizeof(job.result)
        );

        output << "\n";

        output << "    }";

        if (i < snapshot.jobCount - 1)
            output << ",";

        output << "\n";
    }

    output << "  ]\n";
    output << "}\n";
}

// ==================================
// MAIN
// ==================================
int main()
{
    // Connect to Shared Memory
    key_t shmKey = ftok(IPC_KEY_PATH, 'S');

    if (shmKey == -1)
    {
        perror("Shared Memory ftok failed");
        return 1;
    }

    int shmid = shmget(
        shmKey,
        sizeof(SharedMemoryData),
        IPC_PERMISSIONS
    );

    if (shmid == -1)
    {
        perror("Shared Memory connection failed. Is Server running?");
        return 1;
    }

    // Attach Shared Memory
    SharedMemoryData* sharedData =
        attachSharedMemory(shmid);

    if (sharedData == nullptr)
    {
        return 1;
    }

    // Connect to Semaphore
    key_t semKey = ftok(IPC_KEY_PATH, 'M');

    if (semKey == -1)
    {
        perror("Semaphore ftok failed");
        detachSharedMemory(sharedData);
        return 1;
    }

    int semid = semget(semKey, 1, IPC_PERMISSIONS);

    if (semid == -1)
    {
        perror("Semaphore connection failed");
        detachSharedMemory(sharedData);
        return 1;
    }

    // Lock Shared Memory
    if (!lockSharedMemory(semid))
    {
        detachSharedMemory(sharedData);
        return 1;
    }

    // Copy Shared Memory Snapshot
    SharedMemoryData snapshot{};

    snapshot.jobCount = sharedData->jobCount;

    if (snapshot.jobCount < 0)
        snapshot.jobCount = 0;

    if (snapshot.jobCount > MAX_SHARED_JOBS)
        snapshot.jobCount = MAX_SHARED_JOBS;

    // Copy Jobs
    for (int i = 0; i < snapshot.jobCount; i++)
    {
        snapshot.jobs[i] = sharedData->jobs[i];
    }

    // Copy Workers
    for (int i = 0; i < MAX_WORKERS; i++)
    {
        snapshot.workers[i] = sharedData->workers[i];
    }

    // Unlock Shared Memory
    if (!unlockSharedMemory(semid))
    {
        detachSharedMemory(sharedData);
        return 1;
    }

    // Detach Shared Memory
    detachSharedMemory(sharedData);

    // Save JSON File
    ofstream file("frontend/data.json");

    if (!file.is_open())
    {
        cerr << "Could not open frontend/data.json" << endl;
        return 1;
    }

    writeDashboardJson(file, snapshot);

    file.close();

    cout << "Dashboard JSON file updated successfully."
         << endl;

    // Display JSON Output
    writeDashboardJson(cout, snapshot);

    return 0;
}
