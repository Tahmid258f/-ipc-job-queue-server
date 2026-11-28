#include <iostream>
#include <unistd.h>
#include <vector>
#include "client.hpp"
#include "job_manager.hpp"
#include "client_ipc.hpp"
using namespace std;

int main()
{
    int clientId = getpid();
    int choice;
    vector<Job> jobHistory;

    cout << "================================" << endl;
    cout << "       IPC JOB QUEUE CLIENT     " << endl;
    cout << "================================" << endl;

    cout << "Client ID: " << clientId << endl;

    while (true)
    {
        cout << "\n========== CLIENT MENU ==========" << endl;
        cout << "1. Submit New Job" << endl;
        cout << "2. View Job History" << endl;
        cout << "3. Exit" << endl;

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
            else
            {
               // Connect to server message queue
               int queueId = connectToMessageQueue();

               if (queueId == -1)
               {
                    cout << "Could not connect to server!" << endl;
               }
        else
        {
              // Submit job to server
              if (submitJob(queueId, job))
              {
                   jobHistory.push_back(job);
              }
              else
              {
                    cout << "Job submission failed!" << endl;
              }
         }
      }
        }
        else if (choice == 2)
        {
                  cout << "\n========== JOB HISTORY ==========" << endl;

                  if (jobHistory.empty())
                  {
                            cout << "No jobs found!" << endl;
                  }
                  else
                  {
                             for (const Job &job : jobHistory)
                             {
                                    displayJob(job);
                             }
                   }
        }
        else if (choice == 3)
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
