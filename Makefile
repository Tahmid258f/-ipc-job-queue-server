
CXX = g++
CXXFLAGS = -std=c++17 -Wall -Wextra -Wpedantic -Iinclude

SERVER = bin/server
CLIENT = bin/client
API_SERVER = bin/api_server
DASHBOARD_READER = bin/dashboard_reader

SERVER_SRC = src/main.cpp src/server.cpp src/worker.cpp src/cleanup.cpp src/job_manager.cpp src/job_executor.cpp src/shared_memory.cpp src/semaphore.cpp
SERVER_OBJ = $(SERVER_SRC:src/%.cpp=build/%.o)

CLIENT_SRC = src/client_main.cpp src/client.cpp src/job_manager.cpp src/client_ipc.cpp
CLIENT_OBJ = $(CLIENT_SRC:src/%.cpp=build/%.o)

API_SERVER_SRC = src/api_server.cpp src/job_manager.cpp src/client_ipc.cpp
API_SERVER_OBJ = $(API_SERVER_SRC:src/%.cpp=build/%.o)

DASHBOARD_READER_SRC = src/dashboard_reader.cpp src/shared_memory.cpp src/semaphore.cpp
DASHBOARD_READER_OBJ = $(DASHBOARD_READER_SRC:src/%.cpp=build/%.o)

all: $(SERVER) $(CLIENT) $(API_SERVER) $(DASHBOARD_READER)

$(SERVER): $(SERVER_OBJ)
	mkdir -p bin
	$(CXX) $(CXXFLAGS) $(SERVER_OBJ) -o $(SERVER)

$(CLIENT): $(CLIENT_OBJ)
	mkdir -p bin
	$(CXX) $(CXXFLAGS) $(CLIENT_OBJ) -o $(CLIENT)

$(API_SERVER): $(API_SERVER_OBJ)
	mkdir -p bin
	$(CXX) $(CXXFLAGS) $(API_SERVER_OBJ) -o $(API_SERVER)

$(DASHBOARD_READER): $(DASHBOARD_READER_OBJ)
	mkdir -p bin
	$(CXX) $(CXXFLAGS) $(DASHBOARD_READER_OBJ) -o $(DASHBOARD_READER)

build/%.o: src/%.cpp
	mkdir -p build
	$(CXX) $(CXXFLAGS) -c $< -o $@

TEST_EXECUTOR = bin/test_job_executor
TEST_EXECUTOR_SRC = src/test_job_executor.cpp src/job_executor.cpp
TEST_EXECUTOR_OBJ = $(TEST_EXECUTOR_SRC:src/%.cpp=build/%.o)

$(TEST_EXECUTOR): $(TEST_EXECUTOR_OBJ)
	mkdir -p bin
	$(CXX) $(CXXFLAGS) $(TEST_EXECUTOR_OBJ) -o $(TEST_EXECUTOR)

test-executor: $(TEST_EXECUTOR)
	./$(TEST_EXECUTOR)

clean:
	rm -rf build bin

.PHONY: all clean test-executor
