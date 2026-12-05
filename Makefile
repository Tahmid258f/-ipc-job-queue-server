CXX = g++
CXXFLAGS = -std=c++17 -Wall -Wextra -Wpedantic -Iinclude

SERVER = bin/server
CLIENT = bin/client

SERVER_SRC = src/main.cpp src/server.cpp src/worker.cpp src/cleanup.cpp src/job_manager.cpp src/job_executor.cpp src/shared_memory.cpp src/semaphore.cpp src/logger.cpp
SERVER_OBJ = $(SERVER_SRC:src/%.cpp=build/%.o)

CLIENT_SRC = src/client_main.cpp src/client.cpp src/job_manager.cpp src/client_ipc.cpp src/shared_access.cpp src/shared_memory.cpp src/semaphore.cpp
CLIENT_OBJ = $(CLIENT_SRC:src/%.cpp=build/%.o)

all: $(SERVER) $(CLIENT)

$(SERVER): $(SERVER_OBJ)
	mkdir -p bin
	$(CXX) $(CXXFLAGS) $(SERVER_OBJ) -o $(SERVER)

$(CLIENT): $(CLIENT_OBJ)
	mkdir -p bin
	$(CXX) $(CXXFLAGS) $(CLIENT_OBJ) -o $(CLIENT)

build/%.o: src/%.cpp $(wildcard include/*.hpp)
	mkdir -p build
	$(CXX) $(CXXFLAGS) -c $< -o $@

clean:
	rm -rf build bin

BACKEND = bin/web_api
BACKEND_SRC = backend/src/api_server.cpp src/job_manager.cpp src/client_ipc.cpp src/logger.cpp src/semaphore.cpp src/cancel_job.cpp src/race_demo.cpp src/shared_access.cpp src/shared_memory.cpp src/ipc_info.cpp src/client_registry.cpp
BACKEND_FLAGS = -isystem backend/external/Crow/include $(ASIO_FLAGS) -pthread

backend: $(BACKEND)

$(BACKEND): $(BACKEND_SRC) $(wildcard include/*.hpp)
	mkdir -p bin
	$(CXX) $(CXXFLAGS) $(BACKEND_FLAGS) $(BACKEND_SRC) -o $(BACKEND)

TEST_NAMES = test_job_executor test_job_manager test_execute_job test_worker test_worker_signal \
             test_semaphore test_shared_memory test_priority_queue test_worker_receive \
             test_worker_queue test_shared_memory_reader test_job_timeout test_race test_scheduler test_ipc_info test_client_registry test_worker_restart test_word_count test_status_board test_dependencies test_retry
TEST_BINS = $(TEST_NAMES:%=bin/tests/%)
TEST_LIB_OBJ = build/worker.o build/job_manager.o build/job_executor.o build/shared_memory.o \
               build/semaphore.o build/logger.o

bin/tests/test_job_timeout: tests/test_job_timeout.cpp $(TEST_LIB_OBJ) build/cancel_job.o build/shared_access.o build/client_ipc.o
	mkdir -p bin/tests
	$(CXX) $(CXXFLAGS) $< $(TEST_LIB_OBJ) build/cancel_job.o build/shared_access.o build/client_ipc.o -o $@

bin/tests/stress_test: tests/stress_test.cpp $(TEST_LIB_OBJ) build/shared_access.o build/client_ipc.o
	mkdir -p bin/tests
	$(CXX) $(CXXFLAGS) $< $(TEST_LIB_OBJ) build/shared_access.o build/client_ipc.o -o $@

bin/tests/test_client_registry: tests/test_client_registry.cpp build/client_registry.o build/job_manager.o
	mkdir -p bin/tests
	$(CXX) $(CXXFLAGS) $< build/client_registry.o build/job_manager.o -o $@

bin/tests/test_worker_restart: tests/test_worker_restart.cpp $(TEST_LIB_OBJ) build/shared_access.o build/client_ipc.o
	mkdir -p bin/tests
	$(CXX) $(CXXFLAGS) $< $(TEST_LIB_OBJ) build/shared_access.o build/client_ipc.o -o $@

bin/tests/test_retry: tests/test_retry.cpp $(TEST_LIB_OBJ) build/shared_access.o build/client_ipc.o
	mkdir -p bin/tests
	$(CXX) $(CXXFLAGS) $< $(TEST_LIB_OBJ) build/shared_access.o build/client_ipc.o -o $@

bin/tests/test_dependencies: tests/test_dependencies.cpp $(TEST_LIB_OBJ) build/shared_access.o build/client_ipc.o
	mkdir -p bin/tests
	$(CXX) $(CXXFLAGS) $< $(TEST_LIB_OBJ) build/shared_access.o build/client_ipc.o -o $@

bin/tests/test_status_board: tests/test_status_board.cpp $(TEST_LIB_OBJ) build/shared_access.o build/client_ipc.o
	mkdir -p bin/tests
	$(CXX) $(CXXFLAGS) $< $(TEST_LIB_OBJ) build/shared_access.o build/client_ipc.o -o $@

bin/tests/test_ipc_info: tests/test_ipc_info.cpp $(TEST_LIB_OBJ) build/ipc_info.o build/shared_access.o build/client_ipc.o
	mkdir -p bin/tests
	$(CXX) $(CXXFLAGS) $< $(TEST_LIB_OBJ) build/ipc_info.o build/shared_access.o build/client_ipc.o -o $@

bin/tests/test_scheduler: tests/test_scheduler.cpp $(TEST_LIB_OBJ) build/shared_access.o build/client_ipc.o
	mkdir -p bin/tests
	$(CXX) $(CXXFLAGS) $< $(TEST_LIB_OBJ) build/shared_access.o build/client_ipc.o -o $@

bin/tests/test_race: tests/test_race.cpp $(TEST_LIB_OBJ) build/race_demo.o build/shared_access.o build/client_ipc.o
	mkdir -p bin/tests
	$(CXX) $(CXXFLAGS) $< $(TEST_LIB_OBJ) build/race_demo.o build/shared_access.o build/client_ipc.o -o $@

bin/tests/%: tests/%.cpp $(TEST_LIB_OBJ)
	mkdir -p bin/tests
	$(CXX) $(CXXFLAGS) $< $(TEST_LIB_OBJ) -o $@

bin/tests/%: src/%.cpp $(TEST_LIB_OBJ)
	mkdir -p bin/tests
	$(CXX) $(CXXFLAGS) $< $(TEST_LIB_OBJ) -o $@

test: $(SERVER) $(CLIENT) $(TEST_BINS)
	sh tests/run_tests.sh

stress: $(SERVER) bin/tests/stress_test
	sh tests/stress.sh

run: $(SERVER) $(CLIENT) $(BACKEND)
	bash run.sh

API = bin/api_server
API_SRC = src/api_server.cpp src/job_manager.cpp src/client_ipc.cpp src/shared_access.cpp src/shared_memory.cpp src/semaphore.cpp

api: $(API)

$(API): $(API_SRC) $(wildcard include/*.hpp)
	mkdir -p bin
	$(CXX) $(CXXFLAGS) $(API_SRC) -o $(API)

DASHBOARD = bin/dashboard_reader
DASHBOARD_SRC = src/dashboard_reader.cpp src/shared_memory.cpp src/semaphore.cpp

dashboard: $(DASHBOARD)

$(DASHBOARD): $(DASHBOARD_SRC) $(wildcard include/*.hpp)
	mkdir -p bin
	$(CXX) $(CXXFLAGS) $(DASHBOARD_SRC) -o $(DASHBOARD)

.PHONY: all clean test-executor backend test stress api dashboard run
TEST_EXECUTOR = bin/test_job_executor

TEST_EXECUTOR_SRC = src/test_job_executor.cpp src/job_executor.cpp
TEST_EXECUTOR_OBJ = $(TEST_EXECUTOR_SRC:src/%.cpp=build/%.o)

$(TEST_EXECUTOR): $(TEST_EXECUTOR_OBJ)
	mkdir -p bin
	$(CXX) $(CXXFLAGS) $(TEST_EXECUTOR_OBJ) -o $(TEST_EXECUTOR)

test-executor: $(TEST_EXECUTOR)
	./$(TEST_EXECUTOR)
