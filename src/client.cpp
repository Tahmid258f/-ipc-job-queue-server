#include <iostream>
#include <limits>

#include "client.hpp"
#include "job_manager.hpp"

using namespace std;

// Display available job types
void displayJobTypes()
{
    cout << "\nAvailable Job Types:" << endl;
    cout << "1. Factorial" << endl;
    cout << "2. Prime Check" << endl;
    cout << "3. Summation" << endl;
    cout << "4. Sorting" << endl;
    cout << "5. Fibonacci" << endl;
    cout << "6. Sleep (seconds)" << endl;
    cout << "7. Word Count (file path)" << endl;
}

// Display available priorities
void displayPriorities()
{
    cout << "\nAvailable Priorities:" << endl;
    cout << "1. High" << endl;
    cout << "2. Medium" << endl;
    cout << "3. Low" << endl;
}

// Create a job request
Job createClientJob(int clientId)
{
    int typeChoice;
    int priorityChoice;
    int inputNumber;

    displayJobTypes();

    cout << "Select Job Type: ";
    cin >> typeChoice;

    displayPriorities();

    cout << "Select Priority: ";
    cin >> priorityChoice;

    // Check menu input
    if (cin.fail())
    {
        cin.clear();
        cin.ignore(numeric_limits<streamsize>::max(), '\n');

        cout << "Invalid input!" << endl;
        return {};
    }

    // Create job
    Job job = createJob(
        clientId,
        static_cast<JobType>(typeChoice),
        static_cast<JobPriority>(priorityChoice),
        0
    );

    // Take input according to job type
    if (hasTextInput(job.jobType))
    {
        if (job.jobType == SORTING)
            cout << "Enter numbers separated by spaces: ";
        else
            cout << "Enter file path (for example samples/sample.txt): ";

        cin.ignore(numeric_limits<streamsize>::max(), '\n');
        cin.getline(job.inputData, sizeof(job.inputData));

        if (cin.fail())
        {
            cin.clear();
            cin.ignore(numeric_limits<streamsize>::max(), '\n');

            cout << "Invalid input!" << endl;
            return {};
        }
    }
    else
    {
        cout << "Enter Input Number: ";
        cin >> inputNumber;

        if (cin.fail())
        {
            cin.clear();
            cin.ignore(numeric_limits<streamsize>::max(), '\n');

            cout << "Invalid input!" << endl;
            return {};
        }

        job.inputNumber = inputNumber;
    }

    cout << "Run after Job ID (0 = run now): ";
    cin >> job.dependsOn;

    if (cin.fail())
    {
        cin.clear();
        cin.ignore(numeric_limits<streamsize>::max(), '\n');

        cout << "Invalid input!" << endl;
        return {};
    }

    // Validate job
    if (!validateJob(job))
    {
        cout << "Invalid job: " << jobProblem(job) << endl;
        return {};
    }

    cout << "\nJob created successfully!" << endl;

    displayJob(job);

    return job;
}
