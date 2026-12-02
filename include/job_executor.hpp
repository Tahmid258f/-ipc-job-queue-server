#ifndef JOB_EXECUTOR_HPP
#define JOB_EXECUTOR_HPP

#include "job.hpp"

// Execute a job and store its result
bool executeJob(const Job &job, char result[256]);

#endif