#include <iostream>
#include <string>

#include "client_registry.hpp"
#include "job_manager.hpp"

using namespace std;

int failures = 0;

void check(bool ok, const string &name)
{
    cout << (ok ? "  ok    " : "  FAIL  ") << name << endl;

    if (!ok)
        failures++;
}

int main()
{
    string tokenA;
    string tokenB;

    int clientA = registerClient(tokenA);
    int clientB = registerClient(tokenB);

    check(clientA > 0 && clientB > 0 && clientA != clientB, "each client gets its own number");
    check(tokenA.size() == 32 && tokenA != tokenB, "each client gets its own token");
    check(findClient(tokenA) == clientA && findClient(tokenB) == clientB, "a token finds its client");
    check(findClient("") == 0 && findClient("not-a-token") == 0, "a missing or wrong token finds nobody");

    string wrongToken = tokenA;
    wrongToken[0] = wrongToken[0] == 'a' ? 'b' : 'a';
    check(findClient(wrongToken) == 0, "a changed token finds nobody");

    Job jobA = createJob(1000, FACTORIAL, HIGH, 5);
    Job jobB = createJob(1000, PRIME_CHECK, LOW, 7);

    addClientJob(clientA, jobA);
    addClientJob(clientB, jobB);

    check(clientOwnsJob(clientA, jobA.jobId), "client A owns its job");
    check(!clientOwnsJob(clientB, jobA.jobId), "client B does not own client A's job");
    check(!clientOwnsJob(0, jobA.jobId), "an unknown client owns nothing");
    check(!clientOwnsJob(clientA, 123456789), "nobody owns a job that was never sent");

    vector<Job> jobsA = getClientJobs(clientA);
    vector<Job> jobsB = getClientJobs(clientB);

    check(jobsA.size() == 1 && jobsA[0].jobId == jobA.jobId, "client A sees only its own job");
    check(jobsB.size() == 1 && jobsB[0].jobId == jobB.jobId, "client B sees only its own job");
    check(getClientJobs(999).empty(), "an unknown client sees no jobs");

    if (failures > 0)
    {
        cout << "Client registry test failed" << endl;
        return 1;
    }

    cout << "Client registry test passed" << endl;

    return 0;
}
