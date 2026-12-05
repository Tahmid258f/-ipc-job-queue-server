#ifndef JOB_HPP
#define JOB_HPP

// Job execution status
enum JobStatus
{
    PENDING,
    RUNNING,
    COMPLETED,
    FAILED,
    CANCELLED,
    TIMED_OUT,
    WAITING
};

// Job priority
enum JobPriority
{
    HIGH = 1,
    MEDIUM = 2,
    LOW = 3
};

#define MAX_FACTORIAL 20
#define MAX_FIBONACCI 44
#define MAX_SLEEP 60
#define JOB_TIMEOUT 10
#define COUNT_TIMES 50000
#define AGING_MS 1000
#define MAX_RETRIES 2

// Job types
enum JobType
{
    FACTORIAL = 1,
    PRIME_CHECK,
    SUMMATION,
    SORTING,
    FIBONACCI,
    SLEEP,
    WORD_COUNT,
    COUNT
};

// Common job information
struct Job
{
    int jobId;
    int clientId;

    JobType jobType;
    JobPriority priority;
    JobStatus status;

    int inputNumber;

    char inputData[256];
    char result[256];

    int workerPid;
    int workerId;

    long long submitMs;
    long long startMs;
    long long endMs;
    int cpuUs;

    int dependsOn;
    int retryCount;
};

// System V message structure
struct JobMessage
{
    long mtype;
    Job job;
};

#endif
