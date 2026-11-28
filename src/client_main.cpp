#include <iostream>

#include "client.hpp"

using namespace std;

int main()
{
    int clientId = 101;
    int choice;

    cout << "================================" << endl;
    cout << "       IPC JOB QUEUE CLIENT     " << endl;
    cout << "================================" << endl;

    cout << "Client ID: " << clientId << endl;

    while (true)
    {
        cout << "\n========== CLIENT MENU ==========" << endl;
        cout << "1. Submit New Job" << endl;
        cout << "2. Exit" << endl;

        cout << "\nSelect Option: ";
        cin >> choice;

        if (cin.fail())
        {
            cin.clear();
            cin.ignore(1000, '\n');

            cout << "Invalid input!" << endl;
            continue;
        }

        if (choice == 1)
        {
            // Create a new job
            Job job = createClientJob(clientId);

            // Check whether job was created
            if (job.jobId == 0)
            {
                cout << "\nJob creation failed!" << endl;
            }
        }
        else if (choice == 2)
        {
            cout << "\nClient exited successfully." << endl;
            break;
        }
        else
        {
            cout << "\nInvalid option! Try again." << endl;
        }
    }

    return 0;
}
