#include <iostream>
#include <unistd.h>
#include <sys/types.h>
#include <sys/wait.h>

#include "server.hpp"
#include "worker.hpp"

using namespace std;

void startServer()
{
    cout << "Server started. PID: " << getpid() << endl;

    pid_t workerPids[3];
    int workerCount = 0;

    for (int i = 1; i <= 3; i++)
    {
        pid_t pid = fork();

        if (pid == 0)
        {
            runWorker(i);
            _exit(0);
        }
        else if (pid > 0)
        {
            workerPids[workerCount] = pid;
            workerCount++;

            cout << "Created Worker " << i
                 << " with PID: " << pid << endl;
        }
        else
        {
            cerr << "Failed to create Worker " << i << endl;
        }
    }

    for (int i = 0; i < workerCount; i++)
    {
        int status;

        pid_t result = waitpid(workerPids[i], &status, 0);

        if (result == -1)
        {
            cerr << "Error waiting for Worker "
                 << i + 1 << endl;
        }
        else if (WIFEXITED(status))
        {
            cout << "Worker " << i + 1
                 << " terminated with exit code: "
                 << WEXITSTATUS(status) << endl;
        }
    }
}