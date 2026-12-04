#include <iostream>
#include <unistd.h>
#include <vector>
#include "client.hpp"
#include "job_manager.hpp"
#include "client_ipc.hpp"
using namespace std;

void saveResult(vector<Job> &jobHistory, const Job &result)
{
    for (Job &job : jobHistory)
    {
        if (job.jobId == result.jobId)
        {
            job = result;
            return;
        }
    }
}

void collectResults(vector<Job> &jobHistory, int clientId)
{
    int resultQueueId = getResultQueue();

    if (resultQueueId == -1)
        return;

    Job result{};

    while (receiveResult(resultQueueId, clientId, result, 0))
    {
        saveResult(jobHistory, result);
    }
}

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

                   cout << "Waiting for result..." << endl;

                   int resultQueueId = getResultQueue();
                   Job result{};
                   bool gotResult = false;

                   while (resultQueueId != -1 &&
                          receiveResult(resultQueueId, clientId, result, 5))
                   {
                        saveResult(jobHistory, result);

                        if (result.jobId == job.jobId)
                        {
                             gotResult = true;
                             break;
                        }
                   }

                   if (gotResult)
                   {
                        if (result.status == COMPLETED)
                             cout << "Result: " << result.result << endl;
                        else
                             cout << "Job failed: " << result.result << endl;
                   }
                   else
                   {
                        cout << "Result not ready yet. Check Job History later." << endl;
                   }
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

                  collectResults(jobHistory, clientId);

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
