# IPC Job Queue Server
## Common Project Architecture – Version 1

**Project:** CSE 322 Operating Systems Lab  
**University:** Metropolitan University, Sylhet  
**Deadline:** 30 November 2026

### 1. Team Responsibilities

| Member | Responsibility |
|---|---|
| Tahmid | Server, Worker Processes, Process Management, Signal Handling, Cleanup |
| Tanzim | Message Queue and Client |
| Arpa | Shared Memory, Semaphore and Logging |

### 2. Technology

- Language: C++
- Operating System: Ubuntu Linux
- Compiler: G++
- Build System: Makefile
- Version Control: Git and GitHub
- Process Management: fork(), waitpid()
- IPC: System V Message Queue
- Shared Memory: System V Shared Memory
- Synchronization: System V Semaphore
- Signal Handling: SIGINT

### 3. System Architecture

Client submits jobs through the Request Message Queue.

The Server creates three Worker Processes using fork().

Workers receive jobs from the Request Queue, execute them and send results through the Result Message Queue.

Shared Memory maintains the live status of workers and jobs. Semaphore protects shared data from race conditions.

### 4. JobMessage Structure (Proposed)

Every System V message structure must begin with long mtype.

    struct JobMessage
    {
        long mtype;
        int jobId;
        int jobType;
        long clientPid;
        char payload[256];
    };

Priority mapping:

- 1 = High
- 2 = Medium
- 3 = Low

Job type mapping:

- 1 = File Analysis
- 2 = Prime Number Analysis
- 3 = Matrix Multiplication
- 4 = Text Search
- 5 = Data Sorting

The mtype field represents priority, not job type.

### 5. ResultMessage Structure (Proposed)

    struct ResultMessage
    {
        long mtype;
        int jobId;
        int workerPid;
        int success;
        char result[256];
    };

The result message mtype will contain the requesting client's PID.

This allows each client to receive its own result using its PID as the message type.

### 6. Message Queue Responsibilities

Tanzim is responsible for:

- Creating Request Message Queue.
- Creating Result Message Queue.
- Sending jobs from clients.
- Receiving jobs in workers.
- Sending results from workers.
- Receiving results in clients.
- Handling queue errors.

Proposed functions:

    bool initializeMessageQueues();
    bool sendJob(const JobMessage& job);
    bool receiveJob(JobMessage& job);
    bool sendResult(const ResultMessage& result);
    bool receiveResult(ResultMessage& result, long clientPid);
    void removeMessageQueues();

These signatures require team approval before implementation.

### 7. Server and Worker Responsibilities

Tahmid is responsible for:

- Initializing the server.
- Creating three workers using fork().
- Managing worker processes.
- Coordinating worker shutdown.
- Handling SIGINT.
- Waiting for child processes using waitpid().
- Cleaning up project-owned IPC resources.

Workers must remain active and wait for incoming jobs.

They must not exit immediately after startup.

### 8. Shared Memory and Semaphore

Arpa is responsible for:

- Creating shared memory.
- Attaching and detaching shared memory.
- Maintaining job statistics.
- Maintaining worker status.
- Protecting shared data using semaphore.
- Providing status information for the dashboard.

Proposed shared information:

- Pending jobs
- Running jobs
- Completed jobs
- Failed jobs
- Worker IDs
- Worker PIDs
- Worker states
- Current job IDs

All shared memory structures and function signatures must be agreed upon before integration.

### 9. Logging

The logging module should record:

- Server startup and shutdown.
- Worker creation and termination.
- Job submission.
- Job execution.
- Job completion or failure.
- IPC errors.

Each log entry should include a timestamp and relevant process or job ID.

### 10. Graceful Shutdown

The expected shutdown sequence:

1. Server receives SIGINT.
2. Server stops accepting new jobs.
3. Existing jobs are allowed to finish.
4. Server sends shutdown instructions to workers.
5. Workers terminate.
6. Server reaps child processes using waitpid().
7. Shared memory is detached and removed.
8. Message queues are removed.
9. Semaphore is removed.
10. Server exits successfully.

The signal handler should only set a signal-safe shutdown flag. Resource cleanup must happen in normal program execution.

### 11. Git Workflow

- Each member works on their assigned branch.
- No direct commits to main.
- Shared headers must not be changed independently.
- Meaningful commits are required.
- Changes must be tested before creating Pull Requests.
- Integration happens through Pull Requests.
- Main must remain stable.

### 12. Testing Requirements

The project should include at least 15 meaningful test cases.

Testing should cover:

- Multiple clients.
- Three worker processes.
- Different job types.
- Priority handling.
- Successful and failed jobs.
- Result delivery.
- Shared memory updates.
- Semaphore synchronization.
- Graceful shutdown.
- IPC cleanup.
- Worker process termination.

### 13. Important Development Rules

1. All members must follow this common architecture.
2. No member should independently redesign shared interfaces.
3. Shared structures must remain compatible.
4. Existing code must be inspected before modifications.
5. Every feature must be compiled and tested.
6. No untested code should be merged into main.
7. Every member must understand and explain their own implementation.

**Document Status: PROPOSED – Pending Team Approval**
