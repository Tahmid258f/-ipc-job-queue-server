#include <iostream>
#include <cstring>

#include "job_executor.hpp"

using namespace std;

int main()
{
    Job job{};
    char result[256];
    int passed = 0;
    int failed = 0;

    // Test 1: Factorial
    job.jobType = FACTORIAL;
    job.inputNumber = 5;

    if (executeJob(job, result) && strcmp(result, "120") == 0)
    {
        cout << "Factorial Test: PASS" << endl;
        passed++;
    }
    else
    {
        cout << "Factorial Test: FAIL" << endl;
        failed++;
    }

    // Test 2: Prime Check
    job.jobType = PRIME_CHECK;
    job.inputNumber = 7;

    if (executeJob(job, result) && strcmp(result, "Prime") == 0)
    {
        cout << "Prime Check Test: PASS" << endl;
        passed++;
    }
    else
    {
        cout << "Prime Check Test: FAIL" << endl;
        failed++;
    }

    // Test 3: Summation
    job.jobType = SUMMATION;
    job.inputNumber = 10;

    if (executeJob(job, result) && strcmp(result, "55") == 0)
    {
        cout << "Summation Test: PASS" << endl;
        passed++;
    }
    else
    {
        cout << "Summation Test: FAIL" << endl;
        failed++;
    }
    // Test 4: Sorting
    job.jobType = SORTING;
    strcpy(job.inputData, "8 3 5 1");

    if (executeJob(job, result) && strcmp(result, "1 3 5 8") == 0)
    {
        cout << "Sorting Test: PASS" << endl;
        passed++;
    }
    else
    {
        cout << "Sorting Test: FAIL" << endl;
        failed++;
    }
    // Test 5: Fibonacci
    job.jobType = FIBONACCI;
    job.inputNumber = 7;

    if (executeJob(job, result) && strcmp(result, "13") == 0)
    {
        cout << "Fibonacci Test: PASS" << endl;
        passed++;
    }
    else
    {
        cout << "Fibonacci Test: FAIL" << endl;
        failed++;
    }

    // Test 6: Invalid Factorial
    job.jobType = FACTORIAL;
    job.inputNumber = 21;

    if (!executeJob(job, result))
    {
        cout << "Invalid Factorial Test: PASS" << endl;
        passed++;
    }
    else
    {
        cout << "Invalid Factorial Test: FAIL" << endl;
        failed++;
    }
    // Test 7: Number is Not Prime
    job.jobType = PRIME_CHECK;
    job.inputNumber = 1;

    if (executeJob(job, result) && strcmp(result, "Not Prime") == 0)
    {
        cout << "Not Prime Test: PASS" << endl;
        passed++;
    }
    else
    {
        cout << "Not Prime Test: FAIL" << endl;
        failed++;
    }
    // Test 8: Invalid Summation
    job.jobType = SUMMATION;
    job.inputNumber = -5;

    if (!executeJob(job, result))
    {
        cout << "Invalid Summation Test: PASS" << endl;
        passed++;
    }
    else
    {
        cout << "Invalid Summation Test: FAIL" << endl;
        failed++;
    }
    // Test 9: Invalid Sorting
    job.jobType = SORTING;
    strcpy(job.inputData, "8 abc 5");

    if (!executeJob(job, result))
    {
        cout << "Invalid Sorting Test: PASS" << endl;
        passed++;
    }
    else
    {
        cout << "Invalid Sorting Test: FAIL" << endl;
        failed++;
    }
    // Test 10: Invalid Fibonacci
    job.jobType = FIBONACCI;
    job.inputNumber = 94;

    if (!executeJob(job, result))
    {
        cout << "Invalid Fibonacci Test: PASS" << endl;
        passed++;
    }
    else
    {
        cout << "Invalid Fibonacci Test: FAIL" << endl;
        failed++;
    }
    cout << "\n========== TEST SUMMARY ==========" << endl;
    cout << "Total Tests: " << passed + failed << endl;
    cout << "Passed: " << passed << endl;
    cout << "Failed: " << failed << endl;
    cout << "==================================" << endl;
    return failed == 0 ? 0 : 1;
}