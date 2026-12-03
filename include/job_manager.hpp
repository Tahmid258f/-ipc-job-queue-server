#ifndef JOB_MANAGER_HPP
#define JOB_MANAGER_HPP

#include "job.hpp"

// Generate a unique job ID
int generateJobId();

// Validate job input
bool validateJob(const Job &job);

// Create a new job
Job createJob(int clientId, JobType type,
              JobPriority priority, int inputNumber);

// Display job information
void displayJob(const Job &job);

#endif
