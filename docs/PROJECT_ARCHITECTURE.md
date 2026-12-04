# IPC Job Queue Server
## Common Project Architecture – Version 2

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

- Language: C++17
- Operating System: Ubuntu Linux
- Compiler: G++
- Build System: Makefile
- Version Control: Git and GitHub
- Process Management: fork(), waitpid()
- IPC: System V Message Queues (job queue and result queue)
- Shared Memory: System V Shared Memory
- Synchronization: System V Semaphore (with SEM_UNDO)
- Signal Handling: SIGINT (server), SIGTERM (workers)
- Web API: Crow (port 18080) and a raw-socket HTTP server (port 8080)
- Web Dashboard: HTML, CSS and JavaScript

### 3. System Architecture

Clients submit jobs to the Job Queue. A client can be the terminal client (`bin/client`) or the web page through the web API (`bin/web_api`, or `bin/api_server` on port 8080).

The Server creates three Worker Processes using fork().

Workers receive jobs from the Job Queue (highest priority first), execute them and send results through the Result Queue. Each result goes back only to the client that sent the job.

Shared Memory maintains the live status of workers and jobs. Semaphore protects shared data from race conditions.

The web API reads Shared Memory for the live dashboard and reads the log file for the Activity Logs page.

    Terminal Client ----+                         +--> Worker 1 --+
                        |                         |               |
    Web Page --> Web API --> Job Queue (priority) --> Worker 2 --+--> Result Queue --> client
                                                  |               |
                                                  +--> Worker 3 --+
                                                          |
                                          Shared Memory + Semaphore --> Web API --> Dashboard
                                          logs/server.log ------------> Web API --> Activity Logs

IPC keys are created with `ftok(".", id)`, so every program must be started from the project root:

| Resource | ftok id |
|---|---|
| Job Queue | 'J' |
| Result Queue | 'R' |
| Shared Memory | 'S' |
| Semaphore | 'M' |

### 4. Job and JobMessage Structure

Every System V message structure must begin with long mtype. The same structures are used for jobs and results.

    struct Job
    {
        int jobId;
        int clientId;          // PID of the client that sent the job

        JobType jobType;
        JobPriority priority;
        JobStatus status;

        int inputNumber;

        char inputData[256];   // numbers for Sorting, e.g. "9 3 7 1"
        char result[256];

        int workerPid;

        long long submitMs;    // set when the job is sent
        long long startMs;     // set when a worker takes it
        long long endMs;       // set when it finishes
        int cpuUs;             // CPU time of the job's child process
    };

    struct JobMessage
    {
        long mtype;
        Job job;
    };

Priority mapping (Job Queue mtype):

- 1 = High
- 2 = Medium
- 3 = Low

Which job a worker takes next depends on the scheduler (see Scheduling).

Job type mapping:

| Type | Job | Input limit |
|---|---|---|
| 1 | Factorial | 0 to 20 |
| 2 | Prime Check | 0 or more |
| 3 | Summation | 0 or more |
| 4 | Sorting | list of integers |
| 5 | Fibonacci | 0 to 44 terms |
| 6 | Sleep | 1 to 60 seconds |
| 7 | Count | 1 = with the semaphore, 0 = without (race condition demo) |

Job status: PENDING, RUNNING, COMPLETED, FAILED, CANCELLED, TIMED_OUT.

### Job Timeout and Cancel

A worker does not run a job itself. It forks a child process for each job, and the child sends the finished Job back through a pipe.

1. The worker calls `alarm(JOB_TIMEOUT)` (10 seconds) and waits on the pipe with `read()`.
2. If SIGALRM arrives first, the worker kills the child with SIGKILL and the job becomes TIMED_OUT ("Timed out after 10 seconds").
3. To cancel, the web API (`POST /api/jobs/<id>/cancel`) writes the job ID into `cancelJobId` of that worker in shared memory and sends SIGUSR1 to the worker. The worker checks that `cancelJobId` matches its current job, kills the child and marks the job CANCELLED. Only running jobs can be cancelled.
4. If SIGTERM arrives during a job (server shutdown), the child is killed and the job is marked FAILED.

The signal handlers set flags only. They are installed without `SA_RESTART`, so `read()` returns `EINTR` and the worker checks the flags. The Sleep job type exists so this can be shown: Sleep 3 completes, Sleep 20 times out.

### Scheduling

`schedulerMode` in shared memory picks the algorithm. Workers read it before every receive, and the web page changes it with `POST /api/scheduler` (`{"mode": "priority" | "fifo" | "aging"}`). Each change is logged.

| Mode | How a worker picks the next job |
|---|---|
| Priority (default) | `msgrcv` with type 1, then 2, then 3: High first |
| FIFO | `msgrcv` with type 0: the oldest job, whatever its priority |
| Priority with aging | Same as Priority, but every 500 ms the server moves jobs that waited too long up one level (one level per `AGING_MS`, 1 second) and logs "Aging moved Job X from Low to Normal" |

The server's aging tick uses `setitimer` and SIGALRM. The handler only sets a flag; `waitpid` in the supervisor loop returns `EINTR` and the server ages the queue.

Metrics (`GET /api/dashboard`, `metrics`): throughput (jobs finished in the last minute), average wait (start - submit), average turnaround (end - submit), wait per priority and average CPU time. CPU time comes from `wait4()` on the job's child process (user + system time).

The "Compare algorithms" card sends a fixed workload with `POST /api/workload`: 4 Low Sleep 1 jobs, then 4 High Sleep 1 jobs every second for 6 seconds. Result on Ubuntu:

| Algorithm | High, average wait | Low, average wait | Low, longest wait |
|---|---|---|---|
| FIFO | 2.38 s | 0.26 s | 1.01 s |
| Priority | 1.32 s | 6.54 s | 9.06 s |
| Priority with aging | 1.71 s | 4.30 s | 5.04 s |

Priority makes Low jobs wait until the High jobs stop (starvation). Aging limits that wait. On macOS the message queue holds only 3 jobs, so the comparison only works on Ubuntu (28 jobs).

Job IDs are `(client PID % 100000) * 1000 + counter`, so they stay below 100 million.

### 5. Result Queue

Workers send the finished Job back as a JobMessage on the Result Queue.

The result message mtype contains the requesting client's PID (`job.clientId`).

This allows each client to receive its own result using its PID as the message type.

If the Result Queue is full, a worker retries for 1 second and then drops the result and writes it to the log.

### 6. Message Queue Responsibilities

Tanzim is responsible for:

- Creating Request Message Queue.
- Creating Result Message Queue.
- Sending jobs from clients.
- Receiving jobs in workers.
- Sending results from workers.
- Receiving results in clients.
- Handling queue errors.

Functions:

    int connectToMessageQueue();                    // client_ipc.cpp
    bool submitJob(int queueId, const Job &job);    // fails at once if the queue is full
    int getResultQueue();
    bool receiveResult(int resultQueueId, int clientId, Job &job, int waitSeconds);

    int connectToWorkerQueue();                     // worker.cpp
    bool receiveJob(int queueId, Job &job);
    int connectToResultQueue();
    void sendResult(int resultQueueId, const Job &job);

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

Worker auto-restart: if a worker is killed or exits with an error while the server is running, the server marks the worker's running job as FAILED, sends that result to the client and forks a new worker with the same number. Each worker is restarted at most 5 times.

Cleanup (`cleanup.cpp`):

- At start-up, `removeOldIpc()` removes IPC resources left by a crashed run. If old workers are still attached to the old shared memory, the server refuses to start.
- `cleanupIpc()` is the one cleanup path, used for start-up errors and for normal shutdown.

### 8. Shared Memory and Semaphore

Arpa is responsible for:

- Creating shared memory.
- Attaching and detaching shared memory.
- Maintaining job statistics.
- Maintaining worker status.
- Protecting shared data using semaphore.
- Providing status information for the dashboard.

Shared memory structure:

    struct WorkerInfo
    {
        int workerId;
        int pid;
        WorkerStatus status;   // WORKER_IDLE or WORKER_BUSY
        int currentJobId;
        int completedJobs;
        int failedJobs;
        int cancelJobId;       // set by the web API to cancel a running job
    };

    struct SharedMemoryData
    {
        int jobCount;
        Job jobs[MAX_SHARED_JOBS];      // 100
        WorkerInfo workers[MAX_WORKERS]; // 3
        int raceCounter;                // shared counter for the race demo
        int raceReady;                  // how many Count jobs have started
        int schedulerMode;              // SCHEDULER_PRIORITY, SCHEDULER_FIFO or SCHEDULER_AGING
    };

### Race Condition Demo

The web page has a "Race Condition Demo" card. `POST /api/race` with `{"lock": true}` or `{"lock": false}` resets `raceCounter` and sends 3 Count jobs, one for each worker.

Each Count job waits until all 3 have started (`raceReady`), then adds 1 to `raceCounter` 200,000 times as a separate read and write. With the semaphore each read and write happens inside a lock, so the total is always 600,000. Without it, workers read the same value and overwrite each other, and many updates are lost (about 200,000 of 600,000 survive on a multi-core machine). Normal jobs always use the semaphore.

When the job list is full, the oldest finished job is removed to make room. Running jobs are never removed.

The web API reads this structure (read-only, under the semaphore) for `GET /api/dashboard`.

### 9. Logging

The logging module should record:

- Server startup and shutdown.
- Worker creation and termination.
- Job submission.
- Job execution.
- Job completion or failure.
- IPC errors.

Each log entry should include a timestamp and relevant process or job ID.

All processes write to `logs/server.log`:

    [2026-12-04 23:43:16] [PID 64864] Worker 2 completed Job 64872001: Prime

The file is opened with `O_APPEND` and each line is written with one `write()` call, so lines from different processes do not mix. The web page shows the last 50 lines on the Activity Logs page (`GET /api/logs`).

### 10. Graceful Shutdown

The shutdown sequence:

1. Server receives SIGINT (Ctrl+C). The handler only sets a flag.
2. Server sends SIGTERM to all workers.
3. Each worker stops its current job (the job's child process is killed and the job is marked FAILED) and exits.
4. Server reaps child processes using waitpid() and reports each exit status.
5. Jobs still waiting in the Job Queue are listed and logged as not run.
6. Shared memory is detached and removed.
7. Semaphore is removed.
8. Job Queue and Result Queue are removed.
9. Server exits successfully.

Workers ignore SIGINT, so only the server's SIGTERM stops them.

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

Run all tests with `make test` (stop the server first). It runs 19 checks: the unit tests, the queue tests, and server tests with a real server, two clients at the same time, graceful shutdown and IPC cleanup.

### 13. Important Development Rules

1. All members must follow this common architecture.
2. No member should independently redesign shared interfaces.
3. Shared structures must remain compatible.
4. Existing code must be inspected before modifications.
5. Every feature must be compiled and tested.
6. No untested code should be merged into main.
7. Every member must understand and explain their own implementation.

**Document Status: Version 2 – updated to match the code (team responsibilities in section 1 not yet reviewed)**
