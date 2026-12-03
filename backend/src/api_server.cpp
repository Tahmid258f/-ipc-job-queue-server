#include "crow/middlewares/cors.h"
#include "crow.h"
#include <sys/ipc.h>
#include <sys/msg.h>
#include <cstring>
#include <cstdio>
#include <string>

#include "../include/job.h"

int main()
{
    crow::App<crow::CORSHandler> app;
auto& cors = app.get_middleware<crow::CORSHandler>();

cors.global()
    .origin("*")
    .methods("POST"_method, "GET"_method)
    .headers("Content-Type");

    key_t key = 1234;
    int queueId = msgget(key, IPC_CREAT | 0666);

    if (queueId == -1)
    {
        perror("Message Queue Error");
        return 1;
    }

    CROW_ROUTE(app, "/api/health")
    ([]()
    {
        crow::json::wvalue response;
        response["status"] = "online";
        response["message"] = "Crow API is working";
        return response;
    });

    CROW_ROUTE(app, "/api/jobs").methods(crow::HTTPMethod::POST)
    ([queueId](const crow::request& req)
    {
        auto data = crow::json::load(req.body);

        if (!data)
            return crow::response(400, "Invalid JSON");

        JobMessage job{};

        job.messageType = 1;
        job.jobId = data["jobId"].i();
        job.priority = data["priority"].i();
        job.value = data["value"].i();

        std::string jobName = data["jobName"].s();
        std::string jobType = data["jobType"].s();

        std::strncpy(job.jobName, jobName.c_str(), sizeof(job.jobName) - 1);
        std::strncpy(job.jobType, jobType.c_str(), sizeof(job.jobType) - 1);

        int result = msgsnd(
            queueId,
            &job,
            sizeof(JobMessage) - sizeof(long),
            0
        );

        if (result == -1)
        {
            perror("Message Sending Failed");
            return crow::response(500, "Job Sending Failed");
        }

        crow::json::wvalue response;
        response["message"] = "Job submitted successfully";
        response["jobId"] = job.jobId;

        return crow::response(200, response);
    });
CROW_ROUTE(app, "/api/queue-stats")
([queueId]()
{
    struct msqid_ds info;

    if (msgctl(queueId, IPC_STAT, &info) == -1)
        return crow::response(500, "Queue monitoring failed");

    crow::json::wvalue response;

    response["pendingJobs"] = info.msg_qnum;
    response["currentBytes"] = info.__msg_cbytes;
    response["maxBytes"] = info.msg_qbytes;

    return crow::response(200, response);
});
    app.port(18080).multithreaded().run();

    return 0;
}
