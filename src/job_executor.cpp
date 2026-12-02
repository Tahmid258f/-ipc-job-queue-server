#include <iostream>
#include <cstring>
#include <cstdio>
#include <sstream>
#include <vector>
#include <algorithm>
#include <string>

#include "job_executor.hpp"

using namespace std;

// Execute a job and store its result
bool executeJob(const Job &job, char result[256])
{
    memset(result, 0, 256);

    switch (job.jobType)
    {
    case FACTORIAL:
    {
        int number = job.inputNumber;

        if (number < 0 || number > 20)
        {
            snprintf(result, 256, "Invalid input for factorial");
            return false;
        }

        unsigned long long factorial = 1;

        for (int i = 1; i <= number; i++)
        {
            factorial *= i;
        }

        snprintf(result, 256, "%llu", factorial);

        return true;
    }

    case PRIME_CHECK:
    {
        int number = job.inputNumber;

        if (number < 2)
        {
            snprintf(result, 256, "Not Prime");
            return true;
        }

        bool isPrime = true;

        for (int i = 2; i <= number / i; i++)
        {
            if (number % i == 0)
            {
                isPrime = false;
                break;
            }
        }

        if (isPrime)
        {
            snprintf(result, 256, "Prime");
        }
        else
        {
            snprintf(result, 256, "Not Prime");
        }

        return true;
    }

    case SUMMATION:
    {
        int number = job.inputNumber;

        if (number < 0)
        {
            snprintf(result, 256, "Invalid input for summation");
            return false;
        }

        unsigned long long sum = 0;

        for (long long i = 1; i <= number; i++)
        {
            sum += i;
        }

        snprintf(result, 256, "%llu", sum);

        return true;
    }

    case SORTING:
    {
        stringstream ss(job.inputData);

        vector<int> numbers;
        int number;

        while (ss >> number)
        {
            numbers.push_back(number);
        }

        if (!ss.eof() || numbers.empty())
        {
            snprintf(result, 256, "Invalid sorting input");
            return false;
        }

        sort(numbers.begin(), numbers.end());

        stringstream output;

        for (size_t i = 0; i < numbers.size(); i++)
        {
            if (i > 0)
            {
                output << " ";
            }

            output << numbers[i];
        }

        string sortedResult = output.str();

        if (sortedResult.length() >= 256)
        {
            snprintf(result, 256, "Sorting result too large");
            return false;
        }

        snprintf(result, 256, "%s", sortedResult.c_str());

        return true;
    }

    case FIBONACCI:
    {
        int number = job.inputNumber;

        if (number < 0 || number > 93)
        {
            snprintf(result, 256, "Invalid Fibonacci input");
            return false;
        }

        unsigned long long first = 0;
        unsigned long long second = 1;

        for (int i = 0; i < number; i++)
        {
            unsigned long long next = first + second;

            first = second;
            second = next;
        }

        snprintf(result, 256, "%llu", first);

        return true;
    }

    default:
        return false;
    }
}