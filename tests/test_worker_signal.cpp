#include <iostream>
#include <csignal>

#include "worker.hpp"

using namespace std;

int main()
{
    cout << "Testing Worker Signal Handler..." << endl;

    cout << "Initial Shutdown Flag: "
         << shutdownRequested << endl;

    // Register SIGTERM handler
    if (signal(SIGTERM, handleShutdownSignal) == SIG_ERR)
    {
        cerr << "Failed to register signal handler." << endl;
        return 1;
    }

    cout << "Signal Handler Registered Successfully." << endl;

    // Send SIGTERM to this test process
    if (raise(SIGTERM) != 0)
    {
        cerr << "Failed to raise SIGTERM." << endl;
        return 1;
    }

    cout << "Shutdown Flag After SIGTERM: "
         << shutdownRequested << endl;

    if (shutdownRequested == 1)
    {
        cout << "TEST PASSED!" << endl;
    }
    else
    {
        cout << "TEST FAILED!" << endl;
        return 1;
    }

    return 0;
}