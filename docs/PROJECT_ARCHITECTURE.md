# IPC Job Queue Server
## Common Project Architecture – Version 2

**Project:** CSE 322 Operating Systems Lab  
**University:** Metropolitan University, Sylhet  
**Deadline:** 30 November 2026

### 1. Team Responsibilities

| Member | Responsibility |
|---|---|
| Tahmid | Server, Worker Processes, Process Management, Job Manager, Job Executor, Terminal Client |
| Tanzim | Shared Memory, Semaphore, Worker Status in Shared Memory, Unit Tests |
| Arpa | Message Queues and Result Queue, Logging, Cleanup, Signals, Scheduling, Web API and Dashboards |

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
- Web Dashboards: HTML, CSS and JavaScript (Overview, Client and Worker pages)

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
        int workerId;          // number of the worker that ran the job (1-3)

        long long submitMs;    // set when the job is sent
        long long startMs;     // set when a worker takes it
        long long endMs;       // set when it finishes
        int cpuUs;             // CPU time of the job's child process
        int dependsOn;         // job ID this job runs after, 0 = run now
        int retryCount;        // how many times the job was sent again after a crash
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
| 7 | Word Count | path of a text file (in `inputData`, relative to the project folder) |
| 8 | Count | 1 = with the semaphore, 0 = without (race condition demo) |

Job status: PENDING, RUNNING, COMPLETED, FAILED, CANCELLED, TIMED_OUT, WAITING (waiting for another job, see Job Dependencies).

### Job Retry

A job that fails only because a process crashed is sent to the queue again, at most `MAX_RETRIES` (2) times:

- **Worker crashed** (for example `kill -9` on the worker): the server notices it in `waitpid`, finds the job the worker was running on the board, adds 1 to `retryCount`, marks it PENDING ("Retry 1 of 2 after Worker 1 crashed") and sends it to the job queue again. Another worker runs it.
- **Only the job's own process crashed** (for example `pkill -9 -P <worker PID>`): the worker sees the pipe close without a result, marks the job PENDING ("Retry 1 of 2 after the job process crashed") and sends it to the queue again.

In both cases the board is updated before `msgsnd`. After the last retry the job is FAILED as before. Jobs that fail because of their input (for example a missing file), time out, are cancelled or are stopped by a server shutdown are not retried. A retry does not count as a failed job for the worker; only the final failure does. The Client page shows "retry 1 of 2" next to the status.

### Job Dependencies ("run B after A")

A job can name another job it runs after (`dependsOn`). The terminal client asks "Run after Job ID (0 = run now)", and both web forms have an optional "Run after job" field.

1. **Submit:** the job it waits for must be on the shared-memory board, otherwise the job is refused ("Job N was not found"). On the Client page it must also be one of this client's own jobs. The sender adds the job to the board as **WAITING** (result "Waiting for Job N") and does **not** put it on the message queue yet.
2. **Release:** on every 500 ms timer tick the server locks the semaphore and looks at each WAITING job. When the job it waits for is COMPLETED, the server marks it PENDING and sends it to the job queue with its own priority; a worker then runs it as usual. If the queue is full it stays WAITING and is tried again on the next tick.
3. **Failed parent:** if the job it waits for ends FAILED, TIMED_OUT or CANCELLED (or is no longer on the board), the job is marked FAILED with "Not run because Job N did not complete" without running, and the server sends this result to the client's result queue so the client is not left waiting.

Chains work the same way (C after B after A). The log shows "Job A completed, sent Job B to the queue". A WAITING job is never dropped from a full board.

### Word Count Job

The worker's job child opens the file with `open()`, reads it in 4 KB blocks with `read()` and closes it with `close()`. It counts new lines, words (runs of characters that are not spaces, tabs or new lines) and bytes, like `wc`, and returns for example `4 lines, 46 words, 251 characters`. If the file cannot be opened or read (missing file, no permission, a folder), the job is FAILED and the result holds the reason from `strerror(errno)`. The path is relative to the folder the server was started in, which is the project root. `samples/sample.txt` is a small file for the demo.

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

Arpa is responsible for:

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

Worker auto-restart: if a worker is killed or exits with an error while the server is running, the server sends the worker's running job to the queue again (see Job Retry); after the last retry it is marked FAILED and that result is sent to the client. It records the crash in shared memory (`lastExitReason`, e.g. "Killed by signal 9", and `lastExitMs`), sets the worker to RESTARTING and forks a new worker with the same number after `RESTART_DELAY_MS` (2 seconds). The new worker sets itself IDLE when it starts. Each worker is restarted at most `MAX_RESTARTS` (5) times; after that it stays CRASHED.

The restart is done on the 500 ms timer tick (SIGALRM) in the supervisor loop. If every worker is down and waiting for a restart, the server waits with `pause()` instead of `waitpid()`. A restart that is still waiting when Ctrl+C arrives is cancelled.

Worker status values: IDLE, BUSY, RESTARTING (crashed, will be restarted), CRASHED (crashed too often, not restarted).

Cleanup (`cleanup.cpp`):

- At start-up, `removeOldIpc()` removes IPC resources left by a crashed run. If old workers are still attached to the old shared memory, the server refuses to start.
- `cleanupIpc()` is the one cleanup path, used for start-up errors and for normal shutdown.

### 8. Shared Memory and Semaphore

Tanzim is responsible for:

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
        WorkerStatus status;   // WORKER_IDLE, WORKER_BUSY, WORKER_RESTARTING or WORKER_CRASHED
        int currentJobId;
        int completedJobs;
        int failedJobs;
        int cancelJobId;       // set by the web API to cancel a running job

        int restartCount;      // set by the server when it restarts this worker
        long long startedMs;   // set by the worker when it starts
        long long lastExitMs;  // when the worker last crashed
        long long restartAtMs; // when the server will restart it
        char lastExitReason[64];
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

### Status Board (pending, running, done)

`jobs[]` in shared memory is the status board, and every change to it is made while holding the semaphore.

1. **PENDING:** the sender (terminal client, web API or workload) locks the semaphore, adds the job as PENDING (`addPendingJob`), unlocks, and only then calls `msgsnd`. Adding it first means a worker can never take the job before it is on the board. If `msgsnd` fails (for example the queue is full), the sender takes the job off the board again (`removePendingJob`).
2. **RUNNING:** the worker that receives the job finds the same entry by job ID and changes it to RUNNING with its worker ID and start time (`saveJobInSharedMemory`).
3. **Done:** when the job ends the worker updates the entry to COMPLETED, FAILED, TIMED_OUT or CANCELLED.

When the board is full (100 jobs), the oldest finished job is dropped; PENDING and RUNNING jobs are never dropped. `GET /api/dashboard` returns `board: {pending, running, done}` counted from the board, and the Overview's Pending card shows the pending count. The queue's own message count (`msgctl IPC_STAT`) is still shown in the IPC Resources section.

### Race Condition Demo

The web page has a "Race Condition Demo" card. `POST /api/race` with `{"lock": true}` or `{"lock": false}` resets `raceCounter` and sends 3 Count jobs, one for each worker.

Each Count job waits until all 3 have started (`raceReady`), then adds 1 to `raceCounter` 50,000 times (`COUNT_TIMES`) as a separate read and write. With the semaphore each read and write happens inside a lock, so the total is always 150,000. Without it, workers read the same value and overwrite each other, and many updates are lost on a multi-core machine. With the lock the run takes about 4 seconds on Ubuntu (600,000 lock and unlock calls with 3 processes waiting on each other); the count was lowered from 200,000 so it stays well under the 10-second job timeout. Normal jobs always use the semaphore.

When the job list is full, the oldest finished job is removed to make room. Running jobs are never removed.

The web API reads this structure (read-only, under the semaphore) for `GET /api/dashboard`.

### Stress Test

`make stress` (stop the server first) starts a server and runs `bin/tests/stress_test`: 5 client processes are forked, and each sends 50 jobs (Factorial, Prime Check, Summation and Fibonacci, all three priorities) as fast as the queue accepts them while reading its own results at the same time. It checks that:

- all 250 jobs were sent and every job got exactly one result (none lost, none duplicated, none delivered to the wrong client);
- every result is correct (compared with the same functions the worker uses);
- the server log has no dropped results;
- after SIGINT the server shuts down cleanly and the job queue, result queue, shared memory and semaphore no longer exist.

Each client sends and receives in one loop. If it sent all its jobs first, the result queue could fill up while every client waits to send, and workers would drop results.

On macOS (3-job queue) the 250 jobs take about 0.25 s; on Ubuntu about 0.05 s.

### Web Dashboards

The web page has three dashboards. All of them read the real system through the web API (`bin/web_api`, port 18080) and refresh every second.

| Page | File | Shows |
|---|---|---|
| Overview | `index.html` | Everything: workers, scheduling, race demo, IPC resources, all jobs, logs |
| Client | `client.html` | Job form and only this client's jobs, with status, wait time, run time and result; Cancel for running jobs |
| Workers | `workers.html` | Each worker's PID, status, uptime, current job and how long it has run, completed and failed jobs, restarts and the last crash; recent jobs per worker; worker log with a filter |

**Client identity.** Every job sent by the web API carries the web API's PID as `clientId`, because that is the result queue `mtype` the web API reads. So the result queue cannot tell two browsers apart. Ownership is kept in the web API instead (`client_registry.cpp`):

1. When the Client page opens for the first time, it calls `POST /api/clients` and gets a client number and a random 32-character token (from `/dev/urandom`). The page keeps both in `localStorage`, so each browser is one client.
2. Every client request sends the token in the `X-Client-Token` header. A missing or unknown token gets `401`.
3. `POST /api/client/jobs` sends the job like `/api/jobs` and records the client as its owner.
4. `GET /api/client/jobs` returns only that client's jobs. The status comes from the result the web API received (final), else from shared memory (RUNNING), else the job is still in the queue (PENDING).
5. `POST /api/client/jobs/<id>/cancel` returns `404` if the job belongs to another client, `409` if it is not running, and otherwise cancels it like the Overview page does.

The registry is kept in the web API's memory. If the web API is restarted, the Client page gets `401`, registers again and starts with an empty list.

**Worker data.** `GET /api/workers` copies shared memory under the semaphore and returns each worker with its status name, the job it is running (with run time so far), counters, restart count and last crash, plus the last 20 finished jobs with the worker that ran them. `GET /api/logs?worker=all` returns only lines about workers, and `?worker=2` only lines about Worker 2.

The Overview page still uses the same endpoints as before (`/api/jobs`, `/api/jobs/<id>/cancel`, `/api/dashboard`). It is the operator view and can cancel any job.

### IPC Resource Viewer

The "IPC Resources" section of the web page shows the four IPC objects live, like `ipcs`. `GET /api/ipc` reads them with `IPC_STAT` (`ipc_info.cpp`):

| Object | Shown |
|---|---|
| Job queue, Result queue (`msgctl`) | key, id, mode, messages and bytes in the queue, capacity, last sender and receiver PID and time |
| Shared memory (`shmctl`) | key, id, mode, size, number of attached processes, creator PID, last attach/detach PID and time |
| Semaphore (`semctl`) | key, id, mode, value (1 = unlocked, 0 = locked), processes waiting (`GETNCNT`), last PID (`GETPID`) and time |

PIDs are named: server (creator of the shared memory), Worker 1-3, web API or client. The attach count is 4 when idle (server and 3 workers) and goes up by one for each running job, because the job's child process inherits the attachment after `fork()`.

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
4. Server reaps child processes using waitpid() and reports each exit status. Restarts that were still waiting are cancelled.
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

Run all tests with `make test` (stop the server first). It runs 27 checks: the retry test (a job whose process or worker is killed runs again and completes, a job that keeps crashing is FAILED after 2 retries, a job with bad input is not retried), the unit tests (including the word count test), the dependency test (a job waits on the board, runs only after the first job ends, an unknown job ID is refused, a job after a failed job fails without running), the status board test (a sent job is PENDING on the board, a refused job is taken off, the worker moves the same entry to COMPLETED), the queue tests, and server tests with a real server, two clients at the same time, worker crash and restart, graceful shutdown and IPC cleanup. If `bin/web_api` is built (`make backend`), it also runs `tests/test_web_api.py` against the real web API: two web clients, each sees and cancels only its own jobs, and the worker endpoint and log filter work.

### 13. Important Development Rules

1. All members must follow this common architecture.
2. No member should independently redesign shared interfaces.
3. Shared structures must remain compatible.
4. Existing code must be inspected before modifications.
5. Every feature must be compiled and tested.
6. No untested code should be merged into main.
7. Every member must understand and explain their own implementation.

**Document Status: Version 2 – updated to match the code (team responsibilities checked against the GitHub commits)**
