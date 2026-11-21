#include <iostream>
#include <unistd.h>
#include "worker.hpp"

using namespace std;

void runWorker(int workerId)
{
    cout << "Worker " << workerId
         << " started. PID: " << getpid() << endl;
}