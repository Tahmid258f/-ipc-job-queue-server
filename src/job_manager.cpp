#include <iostream>
#include <sstream>
#include <unistd.h>
#include <sys/time.h>

#include "job_manager.hpp"

using namespace std;

// Generate unique job IDs
int generateJobId()
{
    static int nextJobId = 1;

    return (getpid() % 100000) * 1000 + nextJobId++;
}

// Validate job information
string jobProblem(const Job &job)
{
    if (job.clientId <= 0)
        return "Client ID is missing";

    if (job.jobType < FACTORIAL || job.jobType > COUNT)
        return "Choose a job type from the list";

    if (job.priority < HIGH || job.priority > LOW)
        return "Priority must be High, Normal or Low";

    if (job.dependsOn < 0)
        return "Run after needs a job ID, or nothing";

    if (job.jobType == WORD_COUNT)
    {
        string path = job.inputData;

        if (path.empty())
            return "Enter a file path, for example samples/sample.txt";

        if (path.find('\n') != string::npos || path.find('\r') != string::npos)
            return "The file path must be on one line";
    }
    else if (job.jobType == SORTING)
    {
        if (job.inputData[0] == '\0')
            return "Enter numbers to sort, for example 9 3 7 1";

        stringstream ss(job.inputData);

        int number;
        int numberCount = 0;

        while (ss >> number)
        {
            numberCount++;
        }

        if (!ss.eof() || numberCount == 0)
            return "Sorting needs whole numbers separated by spaces";
    }
    else
    {
        if (job.inputNumber < 0)
            return "Enter a whole number 0 or greater";

        if (job.jobType == FACTORIAL && job.inputNumber > MAX_FACTORIAL)
            return "Factorial accepts 0 to " + to_string(MAX_FACTORIAL);

        if (job.jobType == FIBONACCI && job.inputNumber > MAX_FIBONACCI)
            return "Fibonacci accepts 0 to " + to_string(MAX_FIBONACCI) + " terms";

        if (job.jobType == SLEEP && (job.inputNumber < 1 || job.inputNumber > MAX_SLEEP))
            return "Sleep accepts 1 to " + to_string(MAX_SLEEP) + " seconds";

        if (job.jobType == COUNT && job.inputNumber > 1)
            return "Count accepts 1 (with the semaphore) or 0 (without)";
    }

    return "";
}

bool validateJob(const Job &job)
{
    return jobProblem(job) == "";
}

string jobTypeName(int type)
{
    if (type == FACTORIAL) return "Factorial";
    if (type == PRIME_CHECK) return "Prime Check";
    if (type == SUMMATION) return "Summation";
    if (type == SORTING) return "Sorting";
    if (type == FIBONACCI) return "Fibonacci";
    if (type == SLEEP) return "Sleep";
    if (type == WORD_COUNT) return "Word Count";
    if (type == COUNT) return "Count";
    return "Unknown";
}

bool hasTextInput(int type)
{
    return type == SORTING || type == WORD_COUNT;
}

long long currentTimeMs()
{
    struct timeval now;
    gettimeofday(&now, nullptr);

    return (long long)now.tv_sec * 1000 + now.tv_usec / 1000;
}

string priorityName(int priority)
{
    if (priority == HIGH) return "High";
    if (priority == MEDIUM) return "Normal";
    if (priority == LOW) return "Low";
    return "Unknown";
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
    if (hasTextInput(job.jobType))
    {
        cout << "Input Data: " << job.inputData << endl;
    }
    cout << "Worker PID: " << job.workerPid << endl;

    cout << "Result: " << job.result << endl;

    cout << "---------------------------" << endl;
}
