# IPC Job Queue Server

A job queue server in C++ built on System V IPC, made for the CSE 322 Operating Systems Lab.

Clients send jobs (Factorial, Prime Check, Summation, Sorting, Fibonacci, Sleep, Word Count of a file) to a message queue. A server forks three worker processes that take jobs from the queue, run each one in its own child process and send the result back on a result queue to the client that asked for it. Shared memory, protected by a semaphore, holds the live state of the workers and jobs, and three web dashboards show it.

## Features

- **Message queues:** a job queue (`mtype` = priority) and a result queue (`mtype` = client PID), so every client gets only its own results.
- **Worker processes:** three workers created with `fork()`. Crashed workers are restarted after 2 seconds (at most 5 times).
- **Job retry:** a job whose worker or job process crashes is sent to the queue again, at most 2 times, then marked FAILED.
- **Shared memory and semaphore:** a status board of every job (pending, running, done) and the workers, protected by a System V semaphore with `SEM_UNDO`.
- **Signals:** Ctrl+C (SIGINT) shuts the server down cleanly, workers stop on SIGTERM, jobs time out after 10 seconds (SIGALRM) and can be cancelled (SIGUSR1).
- **Scheduling:** Priority, FIFO and Priority with aging, switchable at run time, plus a comparison workload.
- **Metrics:** wait time, turnaround time, throughput and CPU time per job (from `wait4()`).
- **Job dependencies:** "run B after A". B waits on the shared-memory board (WAITING) and the server sends it to the queue only when A has COMPLETED; if A fails, B fails without running.
- **Race condition demo:** three workers add to one counter with and without the semaphore.
- **IPC resource viewer:** the queues, shared memory and semaphore read live with `IPC_STAT`, like `ipcs`.
- **Three web dashboards:** Overview, Client and Workers (see below).
- **Tests:** `make test` (27 checks) and `make stress` (5 clients × 50 jobs).

## Requirements

- Ubuntu Linux (macOS also works, but its message queues hold only 3 jobs)
- g++ with C++17 and make
- `libasio-dev` for the web API (`sudo apt install libasio-dev`)
- python3, to serve the web pages and to run the web API test

## Build

```bash
make            # bin/server and bin/client
make backend    # bin/web_api (Crow web API, needs asio)
make run        # build everything and start it all (see Run)
```

## Run

The quickest way builds everything and starts the server, the web API and the page server in one terminal:

```bash
make run
```

Ctrl+C stops all three, and the server removes its IPC objects. The web API output goes to `logs/web_api.log`.

To start them one by one instead, run each from the project root, because the IPC keys come from `ftok(".")`:

```bash
./bin/server                                        # terminal 1
./bin/web_api                                       # terminal 2, port 18080
python3 -m http.server 8000 --directory frontend    # terminal 3
```

Then open:

| Dashboard | URL | What it is for |
|---|---|---|
| Overview | http://localhost:8000 | Everything on one page: workers, scheduling, race demo, IPC resources, all jobs, logs |
| Client | http://localhost:8000/client.html | Send jobs and follow only your own: status, wait time, run time, result, Cancel |
| Workers | http://localhost:8000/workers.html | Each worker's PID, status (IDLE, BUSY, RESTARTING, CRASHED), current job and run time, completed and failed jobs, restarts, last crash, worker logs |

Each browser is its own client on the Client page. Open the page in a normal and a private window to see two clients that cannot see or cancel each other's jobs.

To see a crash and restart on the Workers page, kill a worker:

```bash
kill -9 <worker PID from the Workers page>
```

The terminal client still works:

```bash
./bin/client
```

Stop the server with Ctrl+C. It stops the workers and removes all IPC objects.

## Tests

Stop the server first.

```bash
make test       # 27 checks; the web API test runs when bin/web_api is built
make stress     # 5 clients × 50 jobs: nothing lost, duplicated or wrong, IPC cleaned up
```

The full output is in `build/test_output.log`.

All 22 documented test cases, with input, expected and actual result, are in [docs/TEST_CASES.md](docs/TEST_CASES.md).

## Web API

| Method and path | Purpose |
|---|---|
| `POST /api/clients` | Register a web client, returns `clientId` and `token` |
| `POST /api/client/jobs` | Send a job as this client (`X-Client-Token` header); optional `dependsOn` job ID |
| `GET /api/client/jobs` | This client's jobs only |
| `POST /api/client/jobs/<id>/cancel` | Cancel this client's running job |
| `GET /api/workers` | Worker status, current jobs, restarts, recent jobs |
| `GET /api/logs?worker=all\|1\|2\|3` | Activity log, optionally only worker lines |
| `POST /api/jobs`, `POST /api/jobs/<id>/cancel` | Send or cancel any job (Overview page) |
| `GET /api/dashboard` | Workers, jobs, summary, metrics, race counter |
| `POST /api/scheduler`, `POST /api/workload` | Change the scheduler, run the comparison workload |
| `POST /api/race` | Run the race condition demo |
| `GET /api/ipc` | Queues, shared memory and semaphore from `IPC_STAT` |

## Project layout

| Folder | Contents |
|---|---|
| `src/`, `include/` | Server, workers, client, IPC helpers, logger |
| `run.sh` | Starts the server, web API and page server together (`make run`) |
| `backend/src/api_server.cpp` | Crow web API |
| `frontend/` | `index.html`, `client.html`, `workers.html`, CSS and JavaScript |
| `samples/` | `sample.txt`, a small text file for the Word Count job |
| `tests/` | Test programs, `run_tests.sh`, `stress.sh`, `test_web_api.py` |
| `docs/PROJECT_ARCHITECTURE.md` | How everything works |
| `docs/TEST_CASES.md` | Documented test cases and results |
| `DEPLOY.md` | Build and run steps in detail |

## Team and Contributions

| Name | Student ID | GitHub | Main work |
|---|---|---|---|
| Arpa Bhowmick | 242-115-289 | [arpabhowmick34](https://github.com/Tahmid258f/-ipc-job-queue-server/commits?author=arpabhowmick34) | Message queues and result queue, logging, cleanup, worker restart and job retry, schedulers and metrics, timeouts and cancel, race condition demo, Crow web API and web dashboards, test suite and stress test, documentation |
| Shohidul Islam Tahmid | 242-115-258 | [Tahmid258f](https://github.com/Tahmid258f/-ipc-job-queue-server/commits?author=Tahmid258f) | Project structure and Makefile, server and worker creation with `fork()`, job management, job executor, terminal client, client message queue connection, first web job form and HTTP API |
| Abdullah As Sayef Tanzim | 242-115-261 | [tanzim1909](https://github.com/Tahmid258f/-ipc-job-queue-server/commits?author=tanzim1909) | Shared memory, semaphore, connecting workers to shared memory, first worker monitoring dashboard (`dashboard_reader`), unit tests for workers, shared memory, semaphore and priority queue |

### Arpa Bhowmick (242-115-289)

- System V message queue server and job scheduling (`backend/src/mq_server.cpp`, `docs/member2_documentation.md`)
- Result queue so every client gets only its own results (`src/client_ipc.cpp`, `src/worker.cpp`)
- Logging module with timestamps (`src/logger.cpp`) and the Activity Logs page
- IPC cleanup at start-up and shutdown (`src/cleanup.cpp`)
- Worker auto-restart and job retry after a crash (`src/server.cpp`)
- Job timeout with SIGALRM and cancel with SIGUSR1 (`src/cancel_job.cpp`)
- FIFO, Priority and Priority with aging schedulers, with wait time, turnaround time and throughput
- Race condition demo (`src/race_demo.cpp`) and IPC resource viewer (`src/ipc_info.cpp`)
- Word Count jobs, the status board and job dependencies
- Crow web API (`backend/src/api_server.cpp`) and the Overview, Client and Workers pages (`frontend/`)
- `make test`, `make stress`, `make run`, `DEPLOY.md`, `docs/TEST_CASES.md`

### Shohidul Islam Tahmid (242-115-258)

- Project structure, server module and Makefile (`3b4f6a2`, `f67e68e`)
- Creating and managing the worker processes with `fork()` (`src/server.cpp`, `src/worker.cpp`, `6f2e802`)
- Job management module and its test (`src/job_manager.cpp`, `src/test_job_manager.cpp`, `ce3be95`)
- Terminal client with several jobs and job history (`src/client.cpp`, `src/client_main.cpp`, `ba7e3f4`, `4c56d6c`)
- Client connected to the System V message queue (`src/client_ipc.cpp`, `include/ipc_config.hpp`, `733030e`)
- Workers receiving jobs from the message queue (`a16ed63`)
- Job executor for Factorial, Prime Check, Summation, Sorting and Fibonacci, with its test (`src/job_executor.cpp`, `src/test_job_executor.cpp`, `4174add`)
- First web job submission page and HTTP API on port 8080 (`src/api_server.cpp`, `b2d411a`, `79d9996`)
- First version of the project architecture document (`6ed8c59`)

### Abdullah As Sayef Tanzim (242-115-261)

- Shared memory module (`src/shared_memory.cpp`, `include/shared_memory.hpp`, `905e98b`)
- Semaphore module (`src/semaphore.cpp`, `include/semaphore.hpp`, `905e98b`)
- Workers writing their status and job results to shared memory (`src/worker.cpp`, `905e98b`, `af67a69`)
- Worker monitoring and results dashboard reading shared memory (`src/dashboard_reader.cpp`, `af67a69`)
- Tests: `test_shared_memory`, `test_shared_memory_reader`, `test_semaphore`, `test_worker`, `test_worker_signal`, `test_worker_queue`, `test_worker_receive`, `test_execute_job` (`905e98b`) and `test_priority_queue` (`c498354`)
- Merging the team branches into `integration` (pull request #1)

## AI Usage and External Sources

**AI tools**

- **Claude and Claude Code (Anthropic)**, used by arpabhowmick34, to review the code and find bugs, to help write parts of the server, workers, web API, dashboards and tests, and to help write the documentation.
- **ChatGPT (OpenAI)**, used by other team members for help while developing their parts of the project.
- Every piece of AI-assisted code was read, built and tested by the team with `make test` and `make stress` before it was committed. Every member can explain the code they submit.

**External libraries and assets**

| Source | Used for | License |
|---|---|---|
| [Crow](https://github.com/CrowCpp/Crow) (`backend/external/Crow`) | C++ web framework for the web API | BSD 3-Clause |
| [Asio](https://think-async.com/Asio/) (`libasio-dev`) | Networking library that Crow needs | Boost Software License |
| [IBM Plex Sans and Mono](https://github.com/IBM/plex) (`frontend/fonts`) | Fonts for the web dashboards | SIL Open Font License (`frontend/fonts/OFL.txt`) |

Everything else (System V message queues, shared memory, semaphores, `fork()`, signals) uses only the standard Linux system calls.
