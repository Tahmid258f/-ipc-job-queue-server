#include <iostream>
#include <cassert>

#include "job_manager.hpp"

using namespace std;

int main()
{
    cout << "Testing Job Management Module..." << endl;

    // Test 1: Generate Job IDs
    int id1 = generateJobId();
    int id2 = generateJobId();

    assert(id1 != id2);

    cout << "Test 1 Passed: Unique Job IDs" << endl;

    // Test 2: Create a job
    Job job = createJob(101, FACTORIAL, HIGH, 5);

    assert(job.jobId > 0);
    assert(job.clientId == 101);
    assert(job.jobType == FACTORIAL);
    assert(job.priority == HIGH);
    assert(job.status == PENDING);
    assert(job.inputNumber == 5);

    cout << "Test 2 Passed: Job Creation" << endl;

    // Test 3: Validate a valid job
    assert(validateJob(job));

    cout << "Test 3 Passed: Valid Job" << endl;

    // Test 4: Validate an invalid job
    Job invalidJob = job;
    invalidJob.clientId = -1;

    assert(!validateJob(invalidJob));

    cout << "Test 4 Passed: Invalid Job Detection" << endl;

    // Test 5: Display job information
    displayJob(job);

    cout << "Test 5 Passed: Display Job Information" << endl;

    Job factorialJob = createJob(101, FACTORIAL, HIGH, 20);
    assert(validateJob(factorialJob));

    factorialJob.inputNumber = 21;
    assert(!validateJob(factorialJob));

    cout << "Test 6 Passed: Factorial Limit 0 to 20" << endl;

    Job fibonacciJob = createJob(101, FIBONACCI, LOW, 44);
    assert(validateJob(fibonacciJob));

    fibonacciJob.inputNumber = 45;
    assert(!validateJob(fibonacciJob));

    cout << "Test 7 Passed: Fibonacci Limit 0 to 44" << endl;

    cout << "\nAll Tests Passed Successfully!" << endl;

    return 0;
}
