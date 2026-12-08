# Test Cases

All test cases below are automated. Run them from the project root with the server stopped:

```bash
make test       # 27 checks, output in build/test_output.log
make stress     # 5 clients × 50 jobs
```

**Last run:** 8 December 2026, `make test`: 27 passed, 0 failed. `make stress`: passed.

## Test case table

| ID | Area | Test program | What is tested | Input | Expected result | Actual result | Status |
|---|---|---|---|---|---|---|---|
| TC-01 | Job execution | `src/test_job_executor.cpp` | Every job type gives the right answer | Factorial 5, Prime 7, Prime 1, Summation 10, Sorting `8 3 5 1`, Fibonacci 7 | `120`, `Prime`, `Not Prime`, `55`, `1 3 5 8`, `13` | All 6 results correct | PASS |
| TC-02 | Input validation | `src/test_job_executor.cpp`, `src/test_job_manager.cpp` | Bad input is refused, not run | Factorial 21, Summation -5, Sorting `8 abc 5`, Fibonacci 45 and 94, client ID -1 | Job is refused or FAILED | All refused | PASS |
| TC-03 | Job IDs | `src/test_job_manager.cpp` | Every job gets a different ID | Several new jobs | All IDs unique | All IDs unique | PASS |
| TC-04 | Word count job | `tests/test_word_count.cpp` | Lines, words and characters of a file | `samples/sample.txt`, an empty file, a missing file, a folder | `4 lines, 46 words, 251 characters`; empty file gives 0; missing file and folder FAILED | Same as expected | PASS |
| TC-05 | Message queue priority | `tests/test_priority_queue.cpp`, `tests/test_worker_receive.cpp` | The highest priority job is taken first | Jobs sent in order LOW, MEDIUM, HIGH | Received HIGH, MEDIUM, LOW | Received 103 (HIGH), 102 (MEDIUM), 101 (LOW) | PASS |
| TC-06 | Semaphore | `tests/test_semaphore.cpp` | Lock, unlock and remove the semaphore | Create a semaphore | Lock, unlock and remove all work | Lock PASS, Unlock PASS, Remove PASS | PASS |
| TC-07 | Shared memory | `tests/test_shared_memory.cpp` | Add a job to shared memory and update it | Job with result `120` | Job is stored and updated | Add PASS, Update PASS, result `120` read back | PASS |
| TC-08 | Signals | `tests/test_worker_signal.cpp` | Worker stops on SIGTERM | Send SIGTERM to the worker handler | Shutdown flag becomes 1 | Shutdown flag 1 | PASS |
| TC-09 | Client and server | `tests/run_tests.sh` (client_gets_result) | A client sends a job and gets its result on the result queue | Factorial 5 from `bin/client` | `Result: 120` | `Result: 120` | PASS |
| TC-10 | Multiple clients | `tests/run_tests.sh` (two_clients_get_own_results) | Two clients at the same time each get only their own result | Client A: Summation 100; Client B: Fibonacci 10 | A gets `5050`, B gets `0 1 1 2 3 5 8 13 21 34`, never each other's | Same as expected | PASS |
| TC-11 | Timeout and cancel | `tests/test_job_timeout.cpp` | Long jobs are stopped by SIGALRM and SIGUSR1 cancels a job | Sleep 12, Sleep 30 (then cancel), Sleep 1 | Sleep 12 timed out, Sleep 30 cancelled, Sleep 1 completes | `Timed out after 10 seconds`, `Cancelled by user`, `Slept 1 seconds` | PASS |
| TC-12 | Race condition | `tests/test_race.cpp` | Three workers add to one counter with and without the semaphore | 3 workers × 50000 additions | With semaphore: exactly 150000. Without: lower | With: 150000. Without: 50218 (99782 lost) | PASS |
| TC-13 | Scheduling | `tests/test_scheduler.cpp` | FIFO, Priority and Priority with aging | Low job sent before a High job | FIFO starts Low first, Priority starts High first, aging promotes the old Low job | FIFO: Low, Priority: High, Aging promoted: yes | PASS |
| TC-14 | Status board | `tests/test_status_board.cpp` | A job moves PENDING → COMPLETED in shared memory, a refused job is removed | Jobs sent until the queue is full | PENDING on send, refused job removed, same entry becomes COMPLETED | Same as expected | PASS |
| TC-15 | Job dependencies | `tests/test_dependencies.cpp` | "Run B after A" | B depends on A; C depends on a failing job; D depends on an unknown job | B waits (WAITING), starts after A ends; C FAILED without running; D refused | Same as expected | PASS |
| TC-16 | Job retry | `tests/test_retry.cpp` | A job whose process or worker crashes runs again | Kill the job process; kill the worker; a job that always crashes; a missing file | First two complete after 1 retry; always crashing job FAILED after 2 retries; missing file not retried | Same as expected | PASS |
| TC-17 | Worker restart | `tests/test_worker_restart.cpp` | A killed worker is restarted and keeps working | `kill -9` on Worker 1 | Status RESTARTING, then IDLE with a new PID, new jobs complete | `RESTARTING (Killed by signal 9)`, then `IDLE, new PID`, jobs completed | PASS |
| TC-18 | IPC resource viewer | `tests/test_ipc_info.cpp` | Read queues, shared memory and semaphore with `IPC_STAT` | Running server | Real sizes and values are read | Shared memory 58784 bytes, 4 processes attached, semaphore value 1 | PASS |
| TC-19 | Web API | `tests/test_web_api.py` | Two web clients, tokens, own jobs only, cancel, workers and logs | Requests to `bin/web_api` | Each client sees and cancels only its own jobs; wrong token refused; 3 workers shown | All 27 checks `ok` | PASS |
| TC-20 | Graceful shutdown | `tests/run_tests.sh` (server_shutdown) | Ctrl+C (SIGINT) stops the server cleanly | SIGINT to `bin/server` | All workers exit, `Server shutdown complete` | All 3 workers exited, `Server shutdown complete` | PASS |
| TC-21 | IPC cleanup | `tests/run_tests.sh` (ipc_cleanup) | No queues or shared memory are left behind | Compare `ipcs` before and after | No new IPC objects left | None left | PASS |
| TC-22 | Stress | `tests/stress_test.cpp` (`make stress`) | Many clients at once, nothing lost or mixed up | 5 clients × 50 jobs = 250 jobs | 250 results, 0 lost, 0 duplicates, 0 wrong, IPC removed | 250 of 250, 0 lost, 0 duplicates, 0 wrong, all IPC removed | PASS |

## All checks in `make test`

| # | Check | Result |
|---|---|---|
| 1 | test_job_executor | PASS |
| 2 | test_job_manager | PASS |
| 3 | test_execute_job | PASS |
| 4 | test_worker | PASS |
| 5 | test_worker_signal | PASS |
| 6 | test_semaphore | PASS |
| 7 | test_client_registry | PASS |
| 8 | test_word_count | PASS |
| 9 | test_shared_memory | PASS |
| 10 | test_priority_queue | PASS |
| 11 | test_worker_receive | PASS |
| 12 | server_start | PASS |
| 13 | test_worker_queue | PASS |
| 14 | test_shared_memory_reader | PASS |
| 15 | client_gets_result | PASS |
| 16 | two_clients_get_own_results | PASS |
| 17 | test_job_timeout | PASS |
| 18 | test_race | PASS |
| 19 | test_scheduler | PASS |
| 20 | test_ipc_info | PASS |
| 21 | test_status_board | PASS |
| 22 | test_dependencies | PASS |
| 23 | test_retry | PASS |
| 24 | test_worker_restart | PASS |
| 25 | web_api_clients_and_workers | PASS |
| 26 | server_shutdown | PASS |
| 27 | ipc_cleanup | PASS |

Passed: 27, Failed: 0
