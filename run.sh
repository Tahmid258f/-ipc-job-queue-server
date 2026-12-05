#!/bin/bash

cd "$(dirname "$0")" || exit 1

for program in bin/server bin/web_api; do
    if [ ! -x "$program" ]; then
        echo "$program is missing. Build it with: make run"
        exit 1
    fi
done

if pgrep -f "bin/server" > /dev/null; then
    echo "The job server is already running. Stop it with Ctrl+C first."
    exit 1
fi

for port in 18080 8000; do
    if (echo > /dev/tcp/127.0.0.1/$port) 2> /dev/null; then
        echo "Port $port is already in use. Stop the program using it first."
        exit 1
    fi
done

mkdir -p logs

./bin/web_api > logs/web_api.log 2>&1 &
API_PID=$!

python3 -m http.server 8000 --bind 127.0.0.1 --directory frontend > logs/http_server.log 2>&1 &
WEB_PID=$!

trap 'true' INT TERM

echo "Overview:  http://localhost:8000"
echo "Client:    http://localhost:8000/client.html"
echo "Workers:   http://localhost:8000/workers.html"
echo "Press Ctrl+C to stop everything."
echo

./bin/server

kill $API_PID $WEB_PID 2> /dev/null
wait $API_PID $WEB_PID 2> /dev/null
echo "Web API and page server stopped."
