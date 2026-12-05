#include <iostream>
#include <string>
#include <map>
#include <cerrno>
#include <unistd.h>
#include <sys/wait.h>
#include <sys/ipc.h>
#include <sys/msg.h>
#include <sys/shm.h>
#include <sys/sem.h>

#include "job.hpp"
#include "job_manager.hpp"
#include "client_ipc.hpp"
#include "worker.hpp"
#include "ipc_config.hpp"

using namespace std;

#define CLIENTS 5
#define JOBS_PER_CLIENT 50
#define TIME_LIMIT_MS 120000

struct ClientReport
{
    int sent;
    int received;
    int duplicates;
    int wrong;
    int fullWaits;
    long long elapsedMs;
};

Job makeStressJob(int clientId, int n)
{
    JobType types[] = { FACTORIAL, PRIME_CHECK, SUMMATION, FIBONACCI };
    JobPriority priorities[] = { HIGH, MEDIUM, LOW };

    Job job = createJob(clientId, types[n % 4], priorities[n % 3], 0);

    if (job.jobType == FACTORIAL)
        job.inputNumber = n % 21;
    else if (job.jobType == PRIME_CHECK)
        job.inputNumber = 1000 + n * 7;
    else if (job.jobType == SUMMATION)
        job.inputNumber = n * 100;
    else
        job.inputNumber = n % 30;

    return job;
}

string expectedResult(const Job &job)
{
    if (job.jobType == FACTORIAL)
        return to_string(calculateFactorial(job.inputNumber));

    if (job.jobType == PRIME_CHECK)
        return isPrime(job.inputNumber) ? "Prime" : "Not Prime";

    if (job.jobType == SUMMATION)
        return to_string(calculateSummation(job.inputNumber));

    return generateFibonacci(job.inputNumber);
}

ClientReport runClient(int queueId, int resultQueueId)
{
    ClientReport report{};
    int clientId = getpid();
    map<int, Job> jobs;
    map<int, int> seen;

    for (int i = 0; i < JOBS_PER_CLIENT; i++)
    {
        Job job = makeStressJob(clientId, i);
        jobs[job.jobId] = job;
    }

    auto next = jobs.begin();
    long long start = currentTimeMs();

    while (report.received < JOBS_PER_CLIENT && currentTimeMs() - start < TIME_LIMIT_MS)
    {
        bool progress = false;

        if (next != jobs.end())
        {
            JobMessage message{};
            message.mtype = next->second.priority;
            message.job = next->second;
            message.job.submitMs = currentTimeMs();

            if (msgsnd(queueId, &message, sizeof(Job), IPC_NOWAIT) != -1)
            {
                report.sent++;
                next++;
                progress = true;
            }
            else if (errno == EAGAIN)
            {
                report.fullWaits++;
            }
        }

        JobMessage result{};

        while (msgrcv(resultQueueId, &result, sizeof(Job), clientId, IPC_NOWAIT) != -1)
        {
            progress = true;

            int jobId = result.job.jobId;

            if (jobs.count(jobId) == 0)
            {
                report.wrong++;
                continue;
            }

            seen[jobId]++;

            if (seen[jobId] > 1)
            {
                report.duplicates++;
                continue;
            }

            report.received++;

            if (result.job.status != COMPLETED || expectedResult(jobs[jobId]) != result.job.result)
                report.wrong++;
        }

        if (!progress)
            usleep(1000);
    }

    report.elapsedMs = currentTimeMs() - start;

    return report;
}

bool ipcIsGone()
{
    key_t queueKey = ftok(IPC_KEY_PATH, IPC_PROJECT_ID);
    key_t resultKey = ftok(IPC_KEY_PATH, RESULT_PROJECT_ID);
    key_t shmKey = ftok(IPC_KEY_PATH, 'S');
    key_t semKey = ftok(IPC_KEY_PATH, 'M');

    return msgget(queueKey, 0) == -1 &&
           msgget(resultKey, 0) == -1 &&
           shmget(shmKey, 0, 0) == -1 &&
           semget(semKey, 0, 0) == -1;
}

int main(int argc, char *argv[])
{
    if (argc > 1 && string(argv[1]) == "--check-clean")
    {
        bool gone = ipcIsGone();
        cout << (gone ? "All IPC objects were removed" : "Some IPC objects are still there") << endl;
        return gone ? 0 : 1;
    }

    int queueId = connectToMessageQueue();
    int resultQueueId = getResultQueue();

    if (queueId == -1 || resultQueueId == -1)
    {
        cout << "Server is not running" << endl;
        return 1;
    }

    cout << "Starting " << CLIENTS << " clients with " << JOBS_PER_CLIENT << " jobs each" << endl;

    int pipes[CLIENTS][2];
    pid_t children[CLIENTS];
    long long start = currentTimeMs();

    for (int i = 0; i < CLIENTS; i++)
    {
        pipe(pipes[i]);
        children[i] = fork();

        if (children[i] == 0)
        {
            close(pipes[i][0]);
            ClientReport report = runClient(queueId, resultQueueId);
            write(pipes[i][1], &report, sizeof(report));
            _exit(0);
        }

        close(pipes[i][1]);
    }

    int sent = 0;
    int received = 0;
    int duplicates = 0;
    int wrong = 0;
    int fullWaits = 0;

    for (int i = 0; i < CLIENTS; i++)
    {
        ClientReport report{};

        if (read(pipes[i][0], &report, sizeof(report)) != sizeof(report))
            cout << "Client " << i + 1 << " did not report" << endl;

        close(pipes[i][0]);
        waitpid(children[i], nullptr, 0);

        cout << "Client " << i + 1 << " (PID " << children[i] << "): sent " << report.sent
             << ", received " << report.received << ", wrong " << report.wrong
             << ", in " << report.elapsedMs << " ms" << endl;

        sent += report.sent;
        received += report.received;
        duplicates += report.duplicates;
        wrong += report.wrong;
        fullWaits += report.fullWaits;
    }

    long long elapsed = currentTimeMs() - start;
    int total = CLIENTS * JOBS_PER_CLIENT;

    cout << endl;
    cout << "Jobs sent:       " << sent << " of " << total << endl;
    cout << "Results:         " << received << " of " << total << endl;
    cout << "Lost:            " << total - received << endl;
    cout << "Duplicates:      " << duplicates << endl;
    cout << "Wrong results:   " << wrong << endl;
    cout << "Queue was full:  " << fullWaits << " times" << endl;
    cout << "Time:            " << elapsed << " ms (" << (elapsed > 0 ? total * 1000 / elapsed : 0) << " jobs per second)" << endl;

    if (sent != total || received != total || duplicates != 0 || wrong != 0)
    {
        cout << "Stress test failed" << endl;
        return 1;
    }

    cout << "Stress test passed" << endl;

    return 0;
}
