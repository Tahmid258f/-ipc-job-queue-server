#!/bin/sh

TEST_DIR=bin/tests
LOG=build/test_output.log
passed=0
failed=0

runTest()
{
    name=$1

    if ./$TEST_DIR/$name >> $LOG 2>&1; then
        echo "  PASS  $name"
        passed=$((passed + 1))
    else
        echo "  FAIL  $name"
        failed=$((failed + 1))
    fi
}

checkResult()
{
    name=$1
    result=$2

    if [ "$result" = "yes" ]; then
        echo "  PASS  $name"
        passed=$((passed + 1))
    else
        echo "  FAIL  $name"
        failed=$((failed + 1))
    fi
}

if pgrep -f "bin/server" > /dev/null; then
    echo "A server is running. Stop it before running make test."
    exit 1
fi

mkdir -p build
: > $LOG

ipcBefore=$(ipcs -q -m | grep -c "$(whoami)")

echo "Unit tests"
runTest test_job_executor
runTest test_job_manager
runTest test_execute_job
runTest test_worker
runTest test_worker_signal
runTest test_semaphore
runTest test_client_registry
runTest test_word_count
runTest test_shared_memory

echo "Queue tests"
runTest test_priority_queue
runTest test_worker_receive

echo "Server tests"
./bin/server >> $LOG 2>&1 &
SERVER_PID=$!
sleep 1

if kill -0 $SERVER_PID 2> /dev/null; then
    checkResult server_start yes
else
    checkResult server_start no
fi

runTest test_worker_queue
runTest test_shared_memory_reader

if printf '1\n1\n1\n5\n0\n3\n' | ./bin/client 2>&1 | tee -a $LOG | grep -q "^Result: 120$"; then
    checkResult client_gets_result yes
else
    checkResult client_gets_result no
fi

printf '1\n3\n1\n100\n0\n3\n' | ./bin/client > build/client_a.log 2>&1 &
CLIENT_A=$!
printf '1\n5\n2\n10\n0\n3\n' | ./bin/client > build/client_b.log 2>&1 &
CLIENT_B=$!
wait $CLIENT_A
wait $CLIENT_B
cat build/client_a.log build/client_b.log >> $LOG

if grep -q "^Result: 5050$" build/client_a.log &&
   grep -q "^Result: 0 1 1 2 3 5 8 13 21 34$" build/client_b.log &&
   ! grep -q "^Result: 0 1 1" build/client_a.log &&
   ! grep -q "^Result: 5050$" build/client_b.log; then
    checkResult two_clients_get_own_results yes
else
    checkResult two_clients_get_own_results no
fi

runTest test_job_timeout
runTest test_race
runTest test_scheduler
runTest test_ipc_info

if ./$TEST_DIR/test_status_board --server >> $LOG 2>&1; then
    checkResult test_status_board yes
else
    checkResult test_status_board no
fi

runTest test_dependencies
runTest test_retry
runTest test_worker_restart

if [ -x bin/web_api ] && command -v python3 > /dev/null; then
    WEB_API_PID=""

    if ! pgrep -f "bin/web_api" > /dev/null; then
        ./bin/web_api >> $LOG 2>&1 &
        WEB_API_PID=$!
    fi

    if python3 tests/test_web_api.py >> $LOG 2>&1; then
        checkResult web_api_clients_and_workers yes
    else
        checkResult web_api_clients_and_workers no
    fi

    if [ -n "$WEB_API_PID" ]; then
        kill $WEB_API_PID
        wait $WEB_API_PID 2> /dev/null
    fi
else
    echo "  SKIP  web_api_clients_and_workers (build bin/web_api with make backend)"
fi

kill -INT $SERVER_PID
wait $SERVER_PID

if grep -q "Server shutdown complete" $LOG; then
    checkResult server_shutdown yes
else
    checkResult server_shutdown no
fi

ipcAfter=$(ipcs -q -m | grep -c "$(whoami)")

if [ "$ipcAfter" -le "$ipcBefore" ]; then
    checkResult ipc_cleanup yes
else
    checkResult ipc_cleanup no
fi

echo ""
echo "Passed: $passed  Failed: $failed"
echo "Full output: $LOG"

if [ $failed -ne 0 ]; then
    exit 1
fi

exit 0
