
#include <iostream>
#include <sys/shm.h>
#include "shared_memory.hpp"
#include <cstdio>

using namespace std;

int main()
{
    cout << "===== Shared Memory Test =====" << endl;

    // Step 1: Create Shared Memory
    int shmid = createSharedMemory();

    if (shmid == -1)
    {
        return 1;
    }

    // Step 2: Attach Shared Memory
    SharedMemoryData *sharedData = attachSharedMemory(shmid);

    if (sharedData == nullptr)
    {
        shmctl(shmid, IPC_RMID, nullptr);
        return 1;
    }

    // Initialize for this isolated test
    sharedData->jobCount = 0;

    // Step 3: Create a test Job
    Job job{};

    job.jobId = 101;
    job.clientId = 1;
    job.jobType = FACTORIAL;
    job.priority = HIGH;
    job.status = PENDING;
    job.inputNumber = 5;
    job.workerPid = 0;

    // Step 4: Add Job
    cout << "\n--- Add Job Test ---" << endl;

    bool added = addJobToSharedMemory(sharedData, job);

    cout << "Add Result: " << (added ? "PASS" : "FAIL") << endl;

    // Step 5: Update Job
    cout << "\n--- Update Job Test ---" << endl;

    job.status = COMPLETED;
    job.workerPid = 1234;

    snprintf(job.result, sizeof(job.result), "120");

    bool updated = updateJobInSharedMemory(sharedData, job);

    cout << "Update Result: "
         << (updated ? "PASS" : "FAIL") << endl;

    // Step 6: Verify Job
    cout << "\n--- Verify Job Test ---" << endl;

    cout << "Job ID: " << sharedData->jobs[0].jobId << endl;
    cout << "Status: " << sharedData->jobs[0].status << endl;
    cout << "Worker PID: " << sharedData->jobs[0].workerPid << endl;
    cout << "Result: " << sharedData->jobs[0].result << endl;

    // Step 7: Detach
    detachSharedMemory(sharedData);

    // Step 8: Remove test Shared Memory
    shmctl(shmid, IPC_RMID, nullptr);

    cout << "\n===== Test Finished =====" << endl;

    return (added && updated) ? 0 : 1;
}
