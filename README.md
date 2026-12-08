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
