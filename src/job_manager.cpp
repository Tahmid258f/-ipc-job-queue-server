#include <iostream>
#include <sstream>
#include <unistd.h>

#include "job_manager.hpp"

using namespace std;

// Generate unique job IDs
int generateJobId()
{
    static int nextJobId = 1;

    return (getpid() % 100000) * 1000 + nextJobId++;
}

// Validate job information
bool validateJob(const Job &job)
{
    if (job.clientId <= 0)
        return false;

    if (job.jobType < FACTORIAL || job.jobType > FIBONACCI)
        return false;

    if (job.priority < HIGH || job.priority > LOW)
        return false;

    if (job.jobType == SORTING)
    {
        if (job.inputData[0] == '\0')
            return false;

        stringstream ss(job.inputData);

        int number;
        int numberCount = 0;

        while (ss >> number)
        {
            numberCount++;
        }

        if (!ss.eof() || numberCount == 0)
            return false;
    }
    else
    {
        if (job.inputNumber < 0)
            return false;

        if (job.jobType == FACTORIAL && job.inputNumber > 20)
            return false;

        if (job.jobType == FIBONACCI && job.inputNumber > 90)
            return false;
    }

    return true;
}

// Create a new job
Job createJob(int clientId, JobType type,
              JobPriority priority, int inputNumber)
{
    Job job{};

    job.jobId = generateJobId();
    job.clientId = clientId;
    job.jobType = type;
    job.priority = priority;
    job.status = PENDING;
    job.inputNumber = inputNumber;
    job.workerPid = 0;


    return job;
}

// Display job information
void displayJob(const Job &job)
{
    cout << "\n----- Job Information -----" << endl;

    cout << "Job ID: " << job.jobId << endl;
    cout << "Client ID: " << job.clientId << endl;
    cout << "Job Type: " << job.jobType << endl;
    cout << "Priority: " << job.priority << endl;
    cout << "Status: " << job.status << endl;
    cout << "Input Number: " << job.inputNumber << endl;
    if (job.jobType == SORTING)
    {
        cout << "Input Data: " << job.inputData << endl;
    }
    cout << "Worker PID: " << job.workerPid << endl;

    cout << "Result: " << job.result << endl;

    cout << "---------------------------" << endl;
}
