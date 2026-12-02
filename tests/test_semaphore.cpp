
#include <iostream>

#include "semaphore.hpp"

using namespace std;

int main()
{
    cout << "===== Semaphore Test =====" << endl;

    // Step 1: Create Semaphore
    int semid = createSemaphore();

    if (semid == -1)
    {
        return 1;
    }

    // Step 2: Lock Semaphore
    cout << "\n--- Lock Test ---" << endl;

    bool locked = lockSharedMemory(semid);

    cout << "Lock Result: "
         << (locked ? "PASS" : "FAIL") << endl;

    if (!locked)
    {
        removeSemaphore(semid);
        return 1;
    }

    // Step 3: Unlock Semaphore
    cout << "\n--- Unlock Test ---" << endl;

    bool unlocked = unlockSharedMemory(semid);

    cout << "Unlock Result: "
         << (unlocked ? "PASS" : "FAIL") << endl;

    // Step 4: Remove Semaphore
    cout << "\n--- Remove Test ---" << endl;

    bool removed = removeSemaphore(semid);

    cout << "Remove Result: "
         << (removed ? "PASS" : "FAIL") << endl;

    cout << "\n===== Test Finished =====" << endl;

    return (locked && unlocked && removed) ? 0 : 1;
}
