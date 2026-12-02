CXX = g++
CXXFLAGS = -std=c++17 -Wall -Wextra -Wpedantic -Iinclude

SERVER = bin/server
CLIENT = bin/client

SERVER_SRC = src/main.cpp src/server.cpp src/worker.cpp src/cleanup.cpp src/job_manager.cpp src/shared_memory.cpp src/semaphore.cpp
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

.PHONY: all clean
