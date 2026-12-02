# Member 2: Message Queue Server and Job Scheduling

## 1. Introduction
This module implements System V Message Queue for communication between the client and server.

## 2. Technologies Used
- Language: C++
- Operating System: Ubuntu Linux
- IPC Mechanism: System V Message Queue

## 3. Message Queue Implementation
The following System V IPC functions are used:

- msgget(): Creates or accesses a message queue.
- msgsnd(): Sends job messages to the queue.
- msgrcv(): Receives job messages from the queue.
- msgctl(): Monitors and removes the message queue.

## 4. Job Scheduling

### FIFO Scheduling
Jobs are processed in the order they arrive.

### Priority Scheduling
Jobs are arranged according to priority.
Lower priority number means higher priority.

## 5. Queue Monitoring
The server monitors:
- Pending jobs
- Current queue bytes
- Maximum queue capacity

## 6. Testing Results

### Priority Scheduling
Expected Order: 102 -> 103 -> 101
Status: Passed

### FIFO Scheduling
Expected Order: 101 -> 102 -> 103
Status: Passed

### Error Handling
Invalid scheduling choice was rejected.
Status: Passed

### Queue Cleanup
Message queue was successfully removed after processing.
Status: Passed

## 7. Conclusion
The Message Queue Server successfully receives job requests, monitors the queue, and arranges jobs using FIFO and Priority Scheduling.
