#include <iostream>
#include "server.hpp"

using namespace std;

int main()
{
    cout << "Starting IPC Job Queue Server..." << endl;

    startServer();

    return 0;
}