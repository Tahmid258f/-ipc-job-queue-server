#!/bin/sh

LOG=build/stress_server.log

if pgrep -f "bin/server" > /dev/null; then
    echo "A server is running. Stop it before running make stress."
    exit 1
fi

mkdir -p build
rm -f logs/server.log

./bin/server > $LOG 2>&1 &
SERVER_PID=$!
sleep 1

./bin/tests/stress_test
result=$?

kill -INT $SERVER_PID
wait $SERVER_PID

dropped=$(grep -c "could not be sent" logs/server.log)
echo "Dropped results in the server log: $dropped"

if [ "$dropped" -ne 0 ]; then
    result=1
fi

if ! grep -q "Server shutdown complete" $LOG; then
    echo "Server did not shut down cleanly"
    result=1
fi

if ! ./bin/tests/stress_test --check-clean; then
    result=1
fi

if [ $result -eq 0 ]; then
    echo "STRESS PASSED"
else
    echo "STRESS FAILED"
fi

exit $result
