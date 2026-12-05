#ifndef CLIENT_REGISTRY_HPP
#define CLIENT_REGISTRY_HPP

#include <string>
#include <vector>

#include "job.hpp"

int registerClient(std::string &token);
int findClient(const std::string &token);
void addClientJob(int clientNumber, const Job &job);
bool clientOwnsJob(int clientNumber, int jobId);
std::vector<Job> getClientJobs(int clientNumber);

#endif
