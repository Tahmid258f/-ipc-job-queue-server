CXX = g++
CXXFLAGS = -std=c++17 -Wall -Wextra -Wpedantic -Iinclude

SERVER = bin/server
CLIENT = bin/client

SERVER_SRC = src/main.cpp src/server.cpp src/worker.cpp src/cleanup.cpp src/job_manager.cpp src/job_executor.cpp src/shared_memory.cpp src/semaphore.cpp src/logger.cpp
SERVER_OBJ = $(SERVER_SRC:src/%.cpp=build/%.o)

CLIENT_SRC = src/client_main.cpp src/client.cpp src/job_manager.cpp src/client_ipc.cpp
CLIENT_OBJ = $(CLIENT_SRC:src/%.cpp=build/%.o)

all: $(SERVER) $(CLIENT)

$(SERVER): $(SERVER_OBJ)
	mkdir -p bin
	$(CXX) $(CXXFLAGS) $(SERVER_OBJ) -o $(SERVER)

$(CLIENT): $(CLIENT_OBJ)
	mkdir -p bin
	$(CXX) $(CXXFLAGS) $(CLIENT_OBJ) -o $(CLIENT)

build/%.o: src/%.cpp
	mkdir -p build
	$(CXX) $(CXXFLAGS) -c $< -o $@

clean:
	rm -rf build bin

BACKEND = bin/web_api
BACKEND_SRC = backend/src/api_server.cpp src/job_manager.cpp src/client_ipc.cpp src/logger.cpp src/semaphore.cpp
BACKEND_FLAGS = -isystem backend/external/Crow/include $(ASIO_FLAGS) -pthread

backend: $(BACKEND)

$(BACKEND): $(BACKEND_SRC)
	mkdir -p bin
	$(CXX) $(CXXFLAGS) $(BACKEND_FLAGS) $(BACKEND_SRC) -o $(BACKEND)

.PHONY: all clean test-executor backend
TEST_EXECUTOR = bin/test_job_executor

TEST_EXECUTOR_SRC = src/test_job_executor.cpp src/job_executor.cpp
TEST_EXECUTOR_OBJ = $(TEST_EXECUTOR_SRC:src/%.cpp=build/%.o)

$(TEST_EXECUTOR): $(TEST_EXECUTOR_OBJ)
	mkdir -p bin
	$(CXX) $(CXXFLAGS) $(TEST_EXECUTOR_OBJ) -o $(TEST_EXECUTOR)

test-executor: $(TEST_EXECUTOR)
	./$(TEST_EXECUTOR)
