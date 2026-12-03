#include <iostream>
#include "worker.hpp"

using namespace std;

int main()
{
    cout << "Testing Worker Queue Connection..." << endl;

    int queueId = connectToWorkerQueue();

    if (queueId == -1)
    {
        cout << "Worker could not connect to Message Queue." << endl;
        return 1;
    }

    cout << "Worker connected successfully!" << endl;
    cout << "Message Queue ID: " << queueId << endl;

    return 0;
}