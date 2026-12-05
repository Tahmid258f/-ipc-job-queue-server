#ifndef JOB_MANAGER_HPP
#define JOB_MANAGER_HPP

#include <string>

#include "job.hpp"

// Generate a unique job ID
int generateJobId();

// Validate job input
bool validateJob(const Job &job);
std::string jobProblem(const Job &job);

std::string jobTypeName(int type);
bool hasTextInput(int type);
std::string priorityName(int priority);

long long currentTimeMs();

// Create a new job
Job createJob(int clientId, JobType type,
              JobPriority priority, int inputNumber);

// Display job information
void displayJob(const Job &job);

#endif
