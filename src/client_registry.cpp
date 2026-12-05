#include <map>
#include <mutex>
#include <fstream>
#include <cstdio>

#include "client_registry.hpp"

std::map<std::string, int> clientTokens;
std::map<int, int> jobOwners;
std::map<int, std::vector<Job>> clientJobs;
std::mutex registryLock;
int nextClientNumber = 1;

std::string makeToken()
{
    unsigned char bytes[16] = {0};
    std::ifstream random("/dev/urandom", std::ios::binary);
    random.read((char *)bytes, sizeof(bytes));

    std::string token;
    char hex[3];

    for (unsigned char byte : bytes)
    {
        snprintf(hex, sizeof(hex), "%02x", byte);
        token += hex;
    }

    return token;
}

int registerClient(std::string &token)
{
    std::lock_guard<std::mutex> lock(registryLock);

    do
    {
        token = makeToken();
    } while (clientTokens.count(token) > 0);

    int clientNumber = nextClientNumber++;
    clientTokens[token] = clientNumber;

    return clientNumber;
}

int findClient(const std::string &token)
{
    std::lock_guard<std::mutex> lock(registryLock);

    if (token.size() != 32 || clientTokens.count(token) == 0)
        return 0;

    return clientTokens[token];
}

void addClientJob(int clientNumber, const Job &job)
{
    std::lock_guard<std::mutex> lock(registryLock);

    jobOwners[job.jobId] = clientNumber;
    clientJobs[clientNumber].push_back(job);
}

bool clientOwnsJob(int clientNumber, int jobId)
{
    std::lock_guard<std::mutex> lock(registryLock);

    return clientNumber > 0 && jobOwners.count(jobId) > 0 && jobOwners[jobId] == clientNumber;
}

std::vector<Job> getClientJobs(int clientNumber)
{
    std::lock_guard<std::mutex> lock(registryLock);

    if (clientJobs.count(clientNumber) == 0)
        return std::vector<Job>();

    return clientJobs[clientNumber];
}
