#include <iostream>
#include "worker.hpp"
#include <vector>

using namespace std;

int main()
{
    Job testJob{};

    testJob.jobId = 101;
    testJob.jobType = FACTORIAL;
    testJob.inputNumber = 5;

    cout << "Testing displayWorkerJob()" << endl;

    displayWorkerJob(testJob);

    cout << "Factorial of 5: "
         << calculateFactorial(5) << endl;

    cout << "Factorial of 0: "
         << calculateFactorial(0) << endl;

    cout << "Factorial of 20: "
         << calculateFactorial(20) << endl;

    cout << "Factorial of 21 (Invalid): "
         << calculateFactorial(21) << endl;

    cout << "Factorial of -5 (Invalid): "
         << calculateFactorial(-5) << endl;

    cout << "\n--- Prime Check Tests ---" << endl;

    cout << "2: " << (isPrime(2) ? "Prime" : "Not Prime") << endl;
    cout << "7: " << (isPrime(7) ? "Prime" : "Not Prime") << endl;
    cout << "9: " << (isPrime(9) ? "Prime" : "Not Prime") << endl;
    cout << "1: " << (isPrime(1) ? "Prime" : "Not Prime") << endl;
    cout << "0: " << (isPrime(0) ? "Prime" : "Not Prime") << endl;

    cout << "\n--- Summation Tests ---" << endl;

cout << "Summation of 5: "
     << calculateSummation(5) << endl;

cout << "Summation of 10: "
     << calculateSummation(10) << endl;

cout << "Summation of 0: "
     << calculateSummation(0) << endl;

cout << "Summation of -5 (Invalid): "
     << calculateSummation(-5) << endl;

     cout << "\n--- Fibonacci Tests ---" << endl;

cout << "Fibonacci of 7 terms: "
     << generateFibonacci(7) << endl;

cout << "Fibonacci of 1 term: "
     << generateFibonacci(1) << endl;

cout << "Fibonacci of 0 terms: "
     << generateFibonacci(0) << endl;

cout << "Fibonacci of -5 (Invalid): "
     << generateFibonacci(-5) << endl;

cout << "Fibonacci of 91 (Invalid): "
     << generateFibonacci(91) << endl;

     cout << "\n--- Sorting Tests ---" << endl;

vector<int> numbers = {5, 2, 9, 1, 7};

vector<int> sortedNumbers = sortNumbers(numbers);

cout << "Original: ";

for (int number : numbers)
{
    cout << number << " ";
}

cout << "\nSorted: ";

for (int number : sortedNumbers)
{
    cout << number << " ";
}

cout << endl;

    return 0;
}