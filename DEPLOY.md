# Deploy

## Requirements

- Ubuntu (Linux)
- g++ with C++17
- asio headers for the web API (Crow):

```bash
sudo apt install libasio-dev
```

Install this before running `make backend`, otherwise the build fails with `asio.hpp: No such file or directory`.

## Build

From the project root:

```bash
make
make backend
```

This creates `bin/server`, `bin/client` and `bin/web_api`.

## Test

Stop the server first, then from the project root:

```bash
make test
```

This builds and runs all test programs, starts a real server, checks that a client gets its result back, stops the server and checks that no IPC resources are left. The full output is saved in `build/test_output.log`.

## Run

Start every program from the **project root**. The server and the web API find the job queue with `ftok(".")`, so if they are started from different folders they use different queues and web jobs never reach the workers.

1. Start the server (terminal 1):

```bash
./bin/server
```

2. Start the web API on port 18080 (terminal 2):

```bash
./bin/web_api
```

3. Serve the web page (terminal 3):

```bash
python3 -m http.server 8000 --directory frontend
```

Then open http://localhost:8000 in the browser.

The terminal client can also be used:

```bash
./bin/client
```

## Optional programs

```bash
make api
./bin/api_server
```

A second HTTP API on port 8080 written with plain sockets (`socket`, `bind`, `listen`, `accept`). It only accepts job submissions (form data: `jobType`, `priority`, `input`) and does not need asio.

```bash
make dashboard
./bin/dashboard_reader
```

Reads shared memory once and writes `frontend/data.json`. The web page does not need it, because it reads `/api/dashboard` from the web API.

## Stop

Press `Ctrl+C` in the server terminal. The server stops the workers and removes the message queue, shared memory and semaphore. Then stop the web API and the page server with `Ctrl+C`.

Check that nothing is left:

```bash
ipcs
```
