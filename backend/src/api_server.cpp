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
#include "ipc_info.hpp"
#include "client_registry.hpp"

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
    if (status == WAITING) return "WAITING";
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

    bool onBoard = addPendingJob(message.job);

    for (int i = 0; i < 600; i++)
    {
        if (msgsnd(queueId, &message, sizeof(Job), IPC_NOWAIT) != -1)
            return true;

        if (errno != EAGAIN)
            break;

        usleep(50000);
    }

    if (onBoard)
        removePendingJob(job.jobId);

    return false;
}

void addQueueInfo(crow::json::wvalue &item, QueueInfo &info)
{
    item["id"] = info.id;
    item["key"] = info.key;
    item["mode"] = info.mode;
    item["messages"] = info.messages;
    item["capacity"] = info.maxBytes / (int)sizeof(JobMessage);
    item["bytes"] = info.bytes;
    item["maxBytes"] = info.maxBytes;
    item["lastSendPid"] = info.lastSendPid;
    item["lastReceivePid"] = info.lastReceivePid;
    item["lastSendTime"] = info.lastSendTime;
    item["lastReceiveTime"] = info.lastReceiveTime;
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

std::string jobInput(const Job &job)
{
    if (hasTextInput(job.jobType))
        return job.inputData;

    return std::to_string(job.inputNumber);
}

std::string workerStatusName(int status)
{
    if (status == WORKER_BUSY) return "BUSY";
    if (status == WORKER_RESTARTING) return "RESTARTING";
    if (status == WORKER_CRASHED) return "CRASHED";
    return "IDLE";
}

int clientFromRequest(const crow::request &req)
{
    return findClient(req.get_header_value("X-Client-Token"));
}

void addJobTimes(crow::json::wvalue &item, const Job &job, long long now)
{
    item["submitMs"] = (double)job.submitMs;
    item["startMs"] = (double)job.startMs;
    item["endMs"] = (double)job.endMs;

    if (job.startMs > 0 && job.submitMs > 0)
        item["waitMs"] = (double)(job.startMs - job.submitMs);
    else
        item["waitMs"] = nullptr;

    if (job.startMs > 0 && job.endMs > 0)
        item["runMs"] = (double)(job.endMs - job.startMs);
    else if (job.startMs > 0 && job.status == RUNNING)
        item["runMs"] = (double)(now - job.startMs);
    else
        item["runMs"] = nullptr;
}

crow::response submitWebJob(const crow::request &req, int clientNumber)
{
    auto data = crow::json::load(req.body);

    if (!data)
        return sendError(400, "Invalid JSON");

    if (!data.has("jobType") || !data.has("priority"))
        return sendError(400, "Job type and priority are required");

    int jobType = data["jobType"].i();
    int priority = data["priority"].i();
    int value = 0;

    if (!hasTextInput(jobType))
    {
        if (!data.has("value"))
            return sendError(400, "Job value is required");

        value = data["value"].i();
    }

    Job job = createJob(getpid(), (JobType)jobType, (JobPriority)priority, value);

    if (hasTextInput(jobType))
    {
        if (!data.has("inputData"))
            return sendError(400, jobType == SORTING ? "Numbers are required for sorting" : "A file path is required");

        std::string text = data["inputData"].s();

        if (text.size() >= sizeof(job.inputData))
            return sendError(400, jobType == SORTING ? "Too many numbers" : "The file path is too long");

        strcpy(job.inputData, text.c_str());
    }

    if (data.has("dependsOn"))
        job.dependsOn = data["dependsOn"].i();

    std::string problem = jobProblem(job);

    if (problem != "")
        return sendError(400, problem);

    int queueId = getQueueId();

    if (queueId == -1)
        return sendError(503, "Job server is not running");

    if (job.dependsOn > 0)
    {
        if (clientNumber > 0 && !clientOwnsJob(clientNumber, job.dependsOn))
            return sendError(400, "Job " + std::to_string(job.dependsOn) + " is not one of your jobs");

        if (!jobIsOnBoard(job.dependsOn))
            return sendError(400, "Job " + std::to_string(job.dependsOn) + " was not found");
    }

    if (!submitJob(queueId, job))
        return sendError(503, "Job queue is full or server stopped. Try again later.");

    job.submitMs = currentTimeMs();

    if (clientNumber > 0)
        addClientJob(clientNumber, job);

    writeLog("Web API submitted Job " + std::to_string(job.jobId) +
             " (" + jobTypeName(job.jobType) + ", " + priorityName(job.priority) + ")" +
             (job.dependsOn > 0 ? " to run after Job " + std::to_string(job.dependsOn) : "") +
             (clientNumber > 0 ? " for web client " + std::to_string(clientNumber) : ""));

    crow::json::wvalue response;
    response["message"] = "Job submitted successfully";
    response["jobId"] = job.jobId;

    return crow::response(200, response);
}

int main()
{
    crow::App<crow::CORSHandler> app;
    auto& cors = app.get_middleware<crow::CORSHandler>();

    cors.global()
        .origin("*")
        .methods("POST"_method, "GET"_method)
        .headers("Content-Type", "X-Client-Token");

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
        return submitWebJob(req, 0);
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

    CROW_ROUTE(app, "/api/clients").methods(crow::HTTPMethod::POST)
    ([]()
    {
        std::string token;
        int clientNumber = registerClient(token);

        writeLog("Web client " + std::to_string(clientNumber) + " registered");

        crow::json::wvalue response;
        response["clientId"] = clientNumber;
        response["token"] = token;

        return crow::response(200, response);
    });

    CROW_ROUTE(app, "/api/client/jobs").methods(crow::HTTPMethod::POST)
    ([](const crow::request &req)
    {
        int clientNumber = clientFromRequest(req);

        if (clientNumber == 0)
            return sendError(401, "Unknown client. Reload the page to get a new client ID.");

        return submitWebJob(req, clientNumber);
    });

    CROW_ROUTE(app, "/api/client/jobs").methods(crow::HTTPMethod::GET)
    ([](const crow::request &req)
    {
        int clientNumber = clientFromRequest(req);

        if (clientNumber == 0)
            return sendError(401, "Unknown client. Reload the page to get a new client ID.");

        std::vector<Job> jobs = getClientJobs(clientNumber);
        SharedMemoryData copy;
        bool serverRunning = readSharedMemory(copy);
        long long now = currentTimeMs();

        crow::json::wvalue response;
        response["clientId"] = clientNumber;
        response["serverRunning"] = serverRunning;
        response["nowMs"] = (double)now;

        int count = 0;

        for (int i = (int)jobs.size() - 1; i >= 0; i--)
        {
            Job job = jobs[i];
            bool found = false;

            {
                std::lock_guard<std::mutex> lock(resultsLock);

                if (results.count(job.jobId) > 0)
                {
                    job = results[job.jobId];
                    found = true;
                }
            }

            for (int j = 0; j < copy.jobCount && serverRunning && !found; j++)
            {
                if (copy.jobs[j].jobId == job.jobId)
                {
                    job = copy.jobs[j];
                    found = true;
                }
            }

            if (!found)
                job.status = PENDING;

            crow::json::wvalue &item = response["jobs"][count];

            item["jobId"] = job.jobId;
            item["jobType"] = jobTypeName(job.jobType);
            item["priority"] = job.priority;
            item["status"] = jobStatusName(job.status);
            item["input"] = jobInput(job);
            item["dependsOn"] = job.dependsOn;
            item["retryCount"] = job.retryCount;
            item["result"] = job.result;
            item["workerId"] = job.workerId;
            item["cpuUs"] = job.cpuUs;
            addJobTimes(item, job, now);

            count++;
        }

        if (count == 0)
            response["jobs"] = std::vector<int>();

        return crow::response(200, response);
    });

    CROW_ROUTE(app, "/api/client/jobs/<int>/cancel").methods(crow::HTTPMethod::POST)
    ([](const crow::request &req, int jobId)
    {
        int clientNumber = clientFromRequest(req);

        if (clientNumber == 0)
            return sendError(401, "Unknown client. Reload the page to get a new client ID.");

        if (!clientOwnsJob(clientNumber, jobId))
            return sendError(404, "Job " + std::to_string(jobId) + " is not one of your jobs");

        int result = cancelRunningJob(jobId);

        if (result == CANCEL_NO_SERVER)
            return sendError(503, "Job server is not running");

        if (result == CANCEL_NOT_RUNNING)
            return sendError(409, "Job " + std::to_string(jobId) + " is not running. Only running jobs can be cancelled.");

        writeLog("Web client " + std::to_string(clientNumber) + " asked to cancel Job " + std::to_string(jobId));

        crow::json::wvalue response;
        response["message"] = "Cancel sent to the worker";
        response["jobId"] = jobId;

        return crow::response(200, response);
    });

    CROW_ROUTE(app, "/api/workers")
    ([]()
    {
        SharedMemoryData copy;

        if (!readSharedMemory(copy))
            return sendError(503, "Job server is not running");

        long long now = currentTimeMs();
        crow::json::wvalue response;

        response["nowMs"] = (double)now;
        response["maxRestarts"] = MAX_RESTARTS;
        response["restartDelayMs"] = RESTART_DELAY_MS;

        for (int i = 0; i < MAX_WORKERS; i++)
        {
            WorkerInfo &worker = copy.workers[i];
            crow::json::wvalue &item = response["workers"][i];

            item["workerId"] = worker.workerId;
            item["pid"] = worker.pid;
            item["status"] = workerStatusName(worker.status);
            item["completedJobs"] = worker.completedJobs;
            item["failedJobs"] = worker.failedJobs;
            item["restartCount"] = worker.restartCount;
            item["startedMs"] = (double)worker.startedMs;
            item["lastExitMs"] = (double)worker.lastExitMs;
            item["restartAtMs"] = (double)worker.restartAtMs;
            item["lastExitReason"] = worker.lastExitReason;
            item["currentJob"] = nullptr;

            if (worker.status != WORKER_BUSY || worker.currentJobId == 0)
                continue;

            for (int j = 0; j < copy.jobCount; j++)
            {
                Job &job = copy.jobs[j];

                if (job.jobId != worker.currentJobId)
                    continue;

                item["currentJob"]["jobId"] = job.jobId;
                item["currentJob"]["jobType"] = jobTypeName(job.jobType);
                item["currentJob"]["priority"] = job.priority;
                item["currentJob"]["input"] = jobInput(job);
                addJobTimes(item["currentJob"], job, now);
            }
        }

        int count = 0;

        for (int j = copy.jobCount - 1; j >= 0 && count < 20; j--)
        {
            Job &job = copy.jobs[j];

            if (job.status == RUNNING || job.status == PENDING || job.workerId == 0)
                continue;

            crow::json::wvalue &item = response["recentJobs"][count];

            item["jobId"] = job.jobId;
            item["workerId"] = job.workerId;
            item["workerPid"] = job.workerPid;
            item["jobType"] = jobTypeName(job.jobType);
            item["priority"] = job.priority;
            item["status"] = jobStatusName(job.status);
            item["cpuUs"] = job.cpuUs;
            addJobTimes(item, job, now);

            count++;
        }

        if (count == 0)
            response["recentJobs"] = std::vector<int>();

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
            response["workers"][i]["status"] = workerStatusName(worker.status);
            response["workers"][i]["currentJobId"] = worker.currentJobId;
            response["workers"][i]["completedJobs"] = worker.completedJobs;
            response["workers"][i]["failedJobs"] = worker.failedJobs;
        }

        int boardPending = 0;
        int boardRunning = 0;
        int boardDone = 0;

        for (int i = 0; i < copy.jobCount; i++)
        {
            if (copy.jobs[i].status == PENDING || copy.jobs[i].status == WAITING)
                boardPending++;
            else if (copy.jobs[i].status == RUNNING)
                boardRunning++;
            else
                boardDone++;
        }

        response["board"]["pending"] = boardPending;
        response["board"]["running"] = boardRunning;
        response["board"]["done"] = boardDone;

        response["summary"]["busy"] = busy;
        response["summary"]["queued"] = queued;
        response["summary"]["pending"] = boardPending;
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
            response["jobs"][count]["dependsOn"] = job.dependsOn;
            response["jobs"][count]["retryCount"] = job.retryCount;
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
    ([](const crow::request &req)
    {
        std::ifstream file(LOG_FILE);
        std::vector<std::string> lines;
        std::string line;
        std::string worker = req.url_params.get("worker") ? req.url_params.get("worker") : "";
        std::string match = "";

        if (worker == "all")
            match = "Worker ";
        else if (worker == "1" || worker == "2" || worker == "3")
            match = "Worker " + worker + " ";

        while (getline(file, line))
        {
            if (match != "" && line.find(match) == std::string::npos)
                continue;

            lines.push_back(line);

            if (lines.size() > 50)
                lines.erase(lines.begin());
        }

        crow::json::wvalue response;
        response["logs"] = lines;

        return crow::response(200, response);
    });

    CROW_ROUTE(app, "/api/ipc")
    ([]()
    {
        QueueInfo jobQueue{};
        QueueInfo resultQueue{};
        MemoryInfo memory{};
        SemaphoreInfo semaphore{};
        SharedMemoryData copy;

        if (!readQueueInfo(IPC_PROJECT_ID, jobQueue) ||
            !readQueueInfo(RESULT_PROJECT_ID, resultQueue) ||
            !readMemoryInfo(memory) ||
            !readSemaphoreInfo(semaphore) ||
            !readSharedMemory(copy))
            return sendError(503, "Job server is not running");

        crow::json::wvalue response;

        response["now"] = (long)time(nullptr);

        addQueueInfo(response["jobQueue"], jobQueue);
        addQueueInfo(response["resultQueue"], resultQueue);

        response["sharedMemory"]["id"] = memory.id;
        response["sharedMemory"]["key"] = memory.key;
        response["sharedMemory"]["mode"] = memory.mode;
        response["sharedMemory"]["size"] = memory.size;
        response["sharedMemory"]["attached"] = memory.attached;
        response["sharedMemory"]["creatorPid"] = memory.creatorPid;
        response["sharedMemory"]["lastPid"] = memory.lastPid;
        response["sharedMemory"]["lastAttachTime"] = memory.lastAttachTime;

        response["semaphore"]["id"] = semaphore.id;
        response["semaphore"]["key"] = semaphore.key;
        response["semaphore"]["mode"] = semaphore.mode;
        response["semaphore"]["value"] = semaphore.value;
        response["semaphore"]["lastPid"] = semaphore.lastPid;
        response["semaphore"]["waiting"] = semaphore.waiting;
        response["semaphore"]["lastOperationTime"] = semaphore.lastOperationTime;

        response["processes"]["server"] = memory.creatorPid;
        response["processes"]["webApi"] = (int)getpid();

        for (int i = 0; i < MAX_WORKERS; i++)
        {
            response["processes"]["workers"][i] = copy.workers[i].pid;
        }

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
