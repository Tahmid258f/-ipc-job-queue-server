#include "crow/middlewares/cors.h"
#include "crow.h"
#include <sys/ipc.h>
#include <sys/msg.h>
#include <sys/shm.h>
#include <sys/sem.h>
#include <unistd.h>
#include <cstring>
#include <cstdio>
#include <string>
#include <map>
#include <mutex>
#include <thread>
#include <fstream>
#include <vector>

#include "job.hpp"
#include "job_manager.hpp"
#include "ipc_config.hpp"
#include "client_ipc.hpp"
#include "logger.hpp"
#include "shared_memory.hpp"
#include "semaphore.hpp"
#include "cancel_job.hpp"
#include "race_demo.hpp"
#include "shared_access.hpp"

int getQueueId()
{
    key_t key = ftok(IPC_KEY_PATH, IPC_PROJECT_ID);

    if (key == -1)
        return -1;

    return msgget(key, IPC_PERMISSIONS);
}

std::map<int, Job> results;
std::mutex resultsLock;

void readResults()
{
    int clientId = getpid();

    while (true)
    {
        int resultQueueId = getResultQueue();

        if (resultQueueId == -1)
        {
            sleep(1);
            continue;
        }

        JobMessage message{};

        if (msgrcv(resultQueueId, &message, sizeof(Job), clientId, 0) == -1)
        {
            sleep(1);
            continue;
        }

        std::lock_guard<std::mutex> lock(resultsLock);
        results[message.job.jobId] = message.job;
    }
}

std::string jobStatusName(int status)
{
    if (status == PENDING) return "PENDING";
    if (status == RUNNING) return "RUNNING";
    if (status == COMPLETED) return "COMPLETED";
    if (status == FAILED) return "FAILED";
    if (status == CANCELLED) return "CANCELLED";
    if (status == TIMED_OUT) return "TIMEOUT";
    return "UNKNOWN";
}

bool readSharedMemory(SharedMemoryData &copy)
{
    key_t shmKey = ftok(IPC_KEY_PATH, 'S');
    key_t semKey = ftok(IPC_KEY_PATH, 'M');

    if (shmKey == -1 || semKey == -1)
        return false;

    int shmid = shmget(shmKey, 0, IPC_PERMISSIONS);
    int semid = semget(semKey, 0, IPC_PERMISSIONS);

    if (shmid == -1 || semid == -1)
        return false;

    void *memory = shmat(shmid, nullptr, SHM_RDONLY);

    if (memory == (void *)-1)
        return false;

    SharedMemoryData *sharedData = (SharedMemoryData *)memory;

    if (!lockSharedMemory(semid))
    {
        shmdt(memory);
        return false;
    }

    copy = *sharedData;

    unlockSharedMemory(semid);
    shmdt(memory);

    if (copy.jobCount < 0)
        copy.jobCount = 0;

    if (copy.jobCount > MAX_SHARED_JOBS)
        copy.jobCount = MAX_SHARED_JOBS;

    return true;
}

bool sendWorkloadJob(int queueId, Job job, long long arrivalMs)
{
    JobMessage message{};
    message.mtype = job.priority;
    message.job = job;
    message.job.submitMs = arrivalMs;

    for (int i = 0; i < 600; i++)
    {
        if (msgsnd(queueId, &message, sizeof(Job), IPC_NOWAIT) != -1)
            return true;

        if (errno != EAGAIN)
            return false;

        usleep(50000);
    }

    return false;
}

void submitWorkload(std::vector<Job> jobs, long long startMs)
{
    int queueId = getQueueId();

    if (queueId == -1)
        return;

    for (int i = 0; i < 4; i++)
    {
        sendWorkloadJob(queueId, jobs[i], startMs);
    }

    for (int batch = 0; batch < 6; batch++)
    {
        long long arrivalMs = startMs + batch * 1000;

        while (currentTimeMs() < arrivalMs)
        {
            usleep(10000);
        }

        for (int i = 0; i < 4; i++)
        {
            sendWorkloadJob(queueId, jobs[4 + batch * 4 + i], arrivalMs);
        }
    }
}

crow::response sendError(int code, std::string message)
{
    crow::json::wvalue response;
    response["message"] = message;
    return crow::response(code, response);
}

int main()
{
    crow::App<crow::CORSHandler> app;
    auto& cors = app.get_middleware<crow::CORSHandler>();

    cors.global()
        .origin("*")
        .methods("POST"_method, "GET"_method)
        .headers("Content-Type");

    if (getQueueId() == -1)
    {
        printf("Server is not running. Start bin/server first.\n");
    }

    CROW_ROUTE(app, "/api/health")
    ([]()
    {
        crow::json::wvalue response;
        response["status"] = "online";
        response["message"] = "Crow API is working";
        response["serverRunning"] = getQueueId() != -1;
        return response;
    });

    CROW_ROUTE(app, "/api/jobs").methods(crow::HTTPMethod::POST)
    ([](const crow::request& req)
    {
        auto data = crow::json::load(req.body);

        if (!data)
            return sendError(400, "Invalid JSON");

        if (!data.has("jobType") || !data.has("priority"))
            return sendError(400, "Job type and priority are required");

        int jobType = data["jobType"].i();
        int priority = data["priority"].i();
        int value = 0;

        if (jobType != SORTING)
        {
            if (!data.has("value"))
                return sendError(400, "Job value is required");

            value = data["value"].i();
        }

        Job job = createJob(getpid(), (JobType)jobType, (JobPriority)priority, value);

        if (jobType == SORTING)
        {
            if (!data.has("inputData"))
                return sendError(400, "Numbers are required for sorting");

            std::string numbers = data["inputData"].s();

            if (numbers.size() >= sizeof(job.inputData))
                return sendError(400, "Too many numbers");

            strcpy(job.inputData, numbers.c_str());
        }

        std::string problem = jobProblem(job);

        if (problem != "")
            return sendError(400, problem);

        int queueId = getQueueId();

        if (queueId == -1)
            return sendError(503, "Job server is not running");

        if (!submitJob(queueId, job))
            return sendError(503, "Job queue is full or server stopped. Try again later.");

        writeLog("Web API submitted Job " + std::to_string(job.jobId) +
                 " (" + jobTypeName(job.jobType) + ", " + priorityName(job.priority) + ")");

        crow::json::wvalue response;
        response["message"] = "Job submitted successfully";
        response["jobId"] = job.jobId;

        return crow::response(200, response);
    });

    CROW_ROUTE(app, "/api/jobs/<int>/cancel").methods(crow::HTTPMethod::POST)
    ([](int jobId)
    {
        int result = cancelRunningJob(jobId);

        if (result == CANCEL_NO_SERVER)
            return sendError(503, "Job server is not running");

        if (result == CANCEL_NOT_RUNNING)
            return sendError(409, "Job " + std::to_string(jobId) + " is not running");

        writeLog("Web API asked to cancel Job " + std::to_string(jobId));

        crow::json::wvalue response;
        response["message"] = "Cancel sent to the worker";
        response["jobId"] = jobId;

        return crow::response(200, response);
    });

    CROW_ROUTE(app, "/api/race").methods(crow::HTTPMethod::POST)
    ([](const crow::request &request)
    {
        auto data = crow::json::load(request.body);

        if (!data || !data.has("lock"))
            return sendError(400, "Send lock: true or false");

        bool useLock = data["lock"].b();
        int queueId = getQueueId();

        if (queueId == -1 || !resetRaceCounter())
            return sendError(503, "Job server is not running");

        crow::json::wvalue response;

        for (int i = 0; i < MAX_WORKERS; i++)
        {
            Job job = createJob(getpid(), COUNT, HIGH, useLock ? 1 : 0);

            if (!submitJob(queueId, job))
                return sendError(503, "Job queue is full or server stopped. Try again later.");

            response["jobIds"][i] = job.jobId;
        }

        writeLog(std::string("Web API started the race demo ") + (useLock ? "with" : "without") + " the semaphore");

        response["lock"] = useLock;
        response["expected"] = COUNT_TIMES * MAX_WORKERS;

        return crow::response(200, response);
    });

    CROW_ROUTE(app, "/api/scheduler").methods(crow::HTTPMethod::POST)
    ([](const crow::request &request)
    {
        auto data = crow::json::load(request.body);

        if (!data || !data.has("mode"))
            return sendError(400, "Send mode: priority, fifo or aging");

        std::string name = data["mode"].s();
        int mode = -1;

        if (name == "priority") mode = SCHEDULER_PRIORITY;
        if (name == "fifo") mode = SCHEDULER_FIFO;
        if (name == "aging") mode = SCHEDULER_AGING;

        if (mode == -1)
            return sendError(400, "Mode must be priority, fifo or aging");

        if (!setSchedulerMode(mode))
            return sendError(503, "Job server is not running");

        writeLog("Web API changed the scheduler to " + name);

        crow::json::wvalue response;
        response["mode"] = name;

        return crow::response(200, response);
    });

    CROW_ROUTE(app, "/api/workload").methods(crow::HTTPMethod::POST)
    ([]()
    {
        SharedMemoryData copy;

        if (getQueueId() == -1 || !readSharedMemory(copy))
            return sendError(503, "Job server is not running");

        std::vector<Job> jobs;
        crow::json::wvalue response;

        for (int i = 0; i < 28; i++)
        {
            Job job = createJob(getpid(), SLEEP, i < 4 ? LOW : HIGH, 1);
            jobs.push_back(job);
            response["jobIds"][i] = job.jobId;
        }

        std::thread(submitWorkload, jobs, currentTimeMs()).detach();

        writeLog("Web API started the scheduling workload (" + schedulerName(copy.schedulerMode) + ")");

        response["mode"] = schedulerName(copy.schedulerMode);

        return crow::response(200, response);
    });

    CROW_ROUTE(app, "/api/results")
    ([]()
    {
        std::lock_guard<std::mutex> lock(resultsLock);

        crow::json::wvalue response;
        int i = 0;

        for (auto &item : results)
        {
            Job &job = item.second;

            response["results"][i]["jobId"] = job.jobId;
            response["results"][i]["status"] = job.status == COMPLETED ? "COMPLETED" : "FAILED";
            response["results"][i]["result"] = job.result;
            i++;
        }

        if (i == 0)
            response["results"] = std::vector<int>();

        return crow::response(200, response);
    });

    CROW_ROUTE(app, "/api/dashboard")
    ([]()
    {
        SharedMemoryData copy;

        if (!readSharedMemory(copy))
            return sendError(503, "Job server is not running");

        crow::json::wvalue response;
        response["totalWorkers"] = MAX_WORKERS;

        int busy = 0;
        int completed = 0;
        int failed = 0;
        int queued = 0;

        struct msqid_ds queueInfo;
        int queueId = getQueueId();

        int queueCapacity = 0;

        if (queueId != -1 && msgctl(queueId, IPC_STAT, &queueInfo) == 0)
        {
            queued = queueInfo.msg_qnum;
            queueCapacity = queueInfo.msg_qbytes / sizeof(Job);
        }

        response["queueCapacity"] = queueCapacity;

        for (int i = 0; i < MAX_WORKERS; i++)
        {
            WorkerInfo &worker = copy.workers[i];

            if (worker.status == WORKER_BUSY)
                busy++;

            completed += worker.completedJobs;
            failed += worker.failedJobs;

            response["workers"][i]["workerId"] = worker.workerId;
            response["workers"][i]["pid"] = worker.pid;
            response["workers"][i]["status"] = worker.status == WORKER_BUSY ? "BUSY" : "IDLE";
            response["workers"][i]["currentJobId"] = worker.currentJobId;
            response["workers"][i]["completedJobs"] = worker.completedJobs;
            response["workers"][i]["failedJobs"] = worker.failedJobs;
        }

        response["summary"]["busy"] = busy;
        response["summary"]["queued"] = queued;
        response["summary"]["completed"] = completed;
        response["summary"]["failed"] = failed;

        response["scheduler"] = schedulerName(copy.schedulerMode);

        long long now = currentTimeMs();
        long long waitSum = 0;
        long long turnaroundSum = 0;
        long long cpuSum = 0;
        int finished = 0;
        int lastMinute = 0;
        long long waitByPriority[4] = {0, 0, 0, 0};
        int countByPriority[4] = {0, 0, 0, 0};

        for (int i = 0; i < copy.jobCount; i++)
        {
            Job &job = copy.jobs[i];

            if (job.status != COMPLETED || job.submitMs == 0 || job.startMs == 0 || job.endMs == 0)
                continue;

            long long wait = job.startMs - job.submitMs;

            waitSum += wait;
            turnaroundSum += job.endMs - job.submitMs;
            cpuSum += job.cpuUs;
            finished++;

            if (job.priority >= HIGH && job.priority <= LOW)
            {
                waitByPriority[job.priority] += wait;
                countByPriority[job.priority]++;
            }

            if (now - job.endMs <= 60000)
                lastMinute++;
        }

        response["metrics"]["finished"] = finished;
        response["metrics"]["throughput"] = lastMinute;
        response["metrics"]["avgWaitMs"] = finished > 0 ? (double)waitSum / finished : 0.0;
        response["metrics"]["avgTurnaroundMs"] = finished > 0 ? (double)turnaroundSum / finished : 0.0;
        response["metrics"]["avgCpuUs"] = finished > 0 ? (double)cpuSum / finished : 0.0;

        const char *priorityKeys[] = { "", "high", "normal", "low" };

        for (int p = HIGH; p <= LOW; p++)
        {
            if (countByPriority[p] > 0)
                response["metrics"]["waitByPriority"][priorityKeys[p]] = (double)waitByPriority[p] / countByPriority[p];
            else
                response["metrics"]["waitByPriority"][priorityKeys[p]] = nullptr;
        }

        response["race"]["counter"] = copy.raceCounter;
        response["race"]["expected"] = COUNT_TIMES * MAX_WORKERS;

        int count = 0;

        for (int i = copy.jobCount - 1; i >= 0; i--)
        {
            Job &job = copy.jobs[i];

            response["jobs"][count]["jobId"] = job.jobId;
            response["jobs"][count]["clientId"] = job.clientId;
            response["jobs"][count]["jobType"] = jobTypeName(job.jobType);
            response["jobs"][count]["priority"] = job.priority;
            response["jobs"][count]["status"] = jobStatusName(job.status);
            response["jobs"][count]["workerPid"] = job.workerPid;
            response["jobs"][count]["result"] = job.result;
            response["jobs"][count]["submitMs"] = (double)job.submitMs;
            response["jobs"][count]["startMs"] = (double)job.startMs;
            response["jobs"][count]["endMs"] = (double)job.endMs;
            response["jobs"][count]["cpuUs"] = job.cpuUs;
            count++;
        }

        if (count == 0)
            response["jobs"] = std::vector<int>();

        return crow::response(200, response);
    });

    CROW_ROUTE(app, "/api/logs")
    ([]()
    {
        std::ifstream file(LOG_FILE);
        std::vector<std::string> lines;
        std::string line;

        while (getline(file, line))
        {
            lines.push_back(line);

            if (lines.size() > 50)
                lines.erase(lines.begin());
        }

        crow::json::wvalue response;
        response["logs"] = lines;

        return crow::response(200, response);
    });

    CROW_ROUTE(app, "/api/queue-stats")
    ([]()
    {
        int queueId = getQueueId();

        if (queueId == -1)
            return sendError(503, "Job server is not running");

        struct msqid_ds info;

        if (msgctl(queueId, IPC_STAT, &info) == -1)
            return sendError(500, "Queue monitoring failed");

        crow::json::wvalue response;

        response["pendingJobs"] = info.msg_qnum;
#ifdef __linux__
        response["currentBytes"] = info.__msg_cbytes;
#else
        response["currentBytes"] = info.msg_cbytes;
#endif
        response["maxBytes"] = info.msg_qbytes;

        return crow::response(200, response);
    });

    std::thread resultThread(readResults);
    resultThread.detach();

    app.port(18080).multithreaded().run();

    return 0;
}
