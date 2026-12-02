#include <iostream>
#include <sys/ipc.h>
#include <sys/shm.h>

#include "shared_memory.hpp"

using namespace std;

int main()
{
    key_t key = ftok(".", 'S');

    if (key == -1)
    {
        perror("ftok failed");
        return 1;
    }

    int shmid = shmget(key, sizeof(SharedMemoryData), 0666);

    if (shmid == -1)
    {
        perror("shmget failed");
        return 1;
    }

    SharedMemoryData *sharedData =
        static_cast<SharedMemoryData*>(
            shmat(shmid, nullptr, SHM_RDONLY)
        );

    if (sharedData == (void*)-1)
    {
        perror("shmat failed");
        return 1;
    }

    cout << "===== Shared Memory Data =====" << endl;

    cout << "Total Jobs: "
         << sharedData->jobCount << endl;

    for (int i = 0; i < sharedData->jobCount; i++)
    {
        Job job = sharedData->jobs[i];

        cout << "\nJob ID: " << job.jobId << endl;
        cout << "Status: " << job.status << endl;
        cout << "Worker PID: " << job.workerPid << endl;
        cout << "Result: " << job.result << endl;
    }

    shmdt(sharedData);

    return 0;
}