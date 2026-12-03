#ifndef CLIENT_HPP
#define CLIENT_HPP

#include "job.hpp"

// Create a job request
Job createClientJob(int clientId);

// Display available job types
void displayJobTypes();

// Display available priorities
void displayPriorities();

#endif
