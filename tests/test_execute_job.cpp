#include <iostream>
#include <cstring>
#include "worker.hpp"

using namespace std;

void testJob(JobType type, int input, const char *inputData = "")
{
    Job job{};

    job.jobId = 101;
    job.clientId = 1;
    job.jobType = type;
    job.priority = MEDIUM;
    job.status = PENDING;
    job.inputNumber = input;

    snprintf(job.inputData, sizeof(job.inputData), "%s", inputData);

    bool success = executeJob(job, 1);

    cout << "\nJob ID: " << job.jobId << endl;
    cout << "Status: " << job.status << endl;
    cout << "Worker PID: " << job.workerPid << endl;
    cout << "Result: " << job.result << endl;
    cout << "Execution: " << (success ? "PASSED" : "FAILED") << endl;

    cout << "------------------------" << endl;
}

int main()
{
    cout << "===== EXECUTE JOB TESTS =====" << endl;

    cout << "\n--- Factorial ---" << endl;
    testJob(FACTORIAL, 5);

    cout << "\n--- Prime Check ---" << endl;
    testJob(PRIME_CHECK, 7);

    cout << "\n--- Summation ---" << endl;
    testJob(SUMMATION, 10);

    cout << "\n--- Sorting ---" << endl;
    testJob(SORTING, 0, "5 2 9 1 7");

    cout << "\n--- Fibonacci ---" << endl;
    testJob(FIBONACCI, 7);

    return 0;
}