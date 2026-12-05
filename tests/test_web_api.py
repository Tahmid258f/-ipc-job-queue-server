import json
import sys
import time
import urllib.error
import urllib.request

API = "http://localhost:18080"
failures = 0


def call(method, path, body=None, token=None):
    headers = {"Content-Type": "application/json"}

    if token is not None:
        headers["X-Client-Token"] = token

    data = json.dumps(body).encode() if body is not None else None
    request = urllib.request.Request(API + path, data=data, headers=headers, method=method)

    try:
        with urllib.request.urlopen(request, timeout=5) as response:
            return response.status, json.loads(response.read() or b"{}")
    except urllib.error.HTTPError as error:
        return error.code, json.loads(error.read() or b"{}")


def check(ok, name):
    global failures
    print(("  ok    " if ok else "  FAIL  ") + name)

    if not ok:
        failures += 1


def job_of(token, job_id):
    status, data = call("GET", "/api/client/jobs", token=token)

    for job in data.get("jobs", []):
        if job["jobId"] == job_id:
            return job

    return None


def wait_for(token, job_id, statuses, seconds):
    end = time.time() + seconds

    while time.time() < end:
        job = job_of(token, job_id)

        if job is not None and job["status"] in statuses:
            return job

        time.sleep(0.2)

    return job_of(token, job_id)


for i in range(20):
    try:
        if call("GET", "/api/health")[0] == 200:
            break
    except Exception:
        pass
    time.sleep(0.25)

status_a, client_a = call("POST", "/api/clients")
status_b, client_b = call("POST", "/api/clients")
token_a = client_a.get("token", "")
token_b = client_b.get("token", "")

check(status_a == 200 and status_b == 200 and client_a["clientId"] != client_b["clientId"], "two web clients get different client IDs")

check(call("GET", "/api/client/jobs")[0] == 401, "listing jobs without a token is refused")
check(call("GET", "/api/client/jobs", token="0" * 32)[0] == 401, "listing jobs with a wrong token is refused")
check(call("POST", "/api/client/jobs", {"jobType": 1, "priority": 1, "value": 5})[0] == 401, "sending a job without a token is refused")

status, bad = call("POST", "/api/client/jobs", {"jobType": 1, "priority": 1, "value": 99}, token_a)
check(status == 400 and "0 to 20" in bad.get("message", ""), "an invalid job is refused with the reason")

status, sleep_job = call("POST", "/api/client/jobs", {"jobType": 6, "priority": 1, "value": 8}, token_a)
status2, fact_job = call("POST", "/api/client/jobs", {"jobType": 1, "priority": 2, "value": 5}, token_a)
status3, sort_job = call("POST", "/api/client/jobs", {"jobType": 4, "priority": 3, "inputData": "9 3 7 1"}, token_b)
sleep_id = sleep_job.get("jobId")
fact_id = fact_job.get("jobId")
sort_id = sort_job.get("jobId")

check(status == 200 and status2 == 200 and status3 == 200, "both clients can send jobs")

ids_a = [job["jobId"] for job in call("GET", "/api/client/jobs", token=token_a)[1]["jobs"]]
ids_b = [job["jobId"] for job in call("GET", "/api/client/jobs", token=token_b)[1]["jobs"]]

check(sleep_id in ids_a and fact_id in ids_a and sort_id not in ids_a, "client A sees only its own jobs")
check(sort_id in ids_b and sleep_id not in ids_b and fact_id not in ids_b, "client B sees only its own jobs")

running = wait_for(token_a, sleep_id, ["RUNNING"], 10)
check(running is not None and running["status"] == "RUNNING" and running["runMs"] is not None, "a running job shows RUNNING and its run time")

status, answer = call("POST", "/api/client/jobs/%d/cancel" % sleep_id, token=token_b)
check(status == 404, "client B cannot cancel client A's job")
check(job_of(token_a, sleep_id)["status"] == "RUNNING", "client A's job keeps running after client B tries to cancel it")

status, answer = call("POST", "/api/client/jobs/%d/cancel" % sleep_id, token=token_a)
check(status == 200, "client A can cancel its own running job")

cancelled = wait_for(token_a, sleep_id, ["CANCELLED"], 5)
check(cancelled is not None and cancelled["status"] == "CANCELLED", "the cancelled job shows CANCELLED")

done = wait_for(token_a, fact_id, ["COMPLETED"], 15)
check(done is not None and done["status"] == "COMPLETED" and done["result"] == "120", "client A gets the Factorial result")
check(done is not None and done["runMs"] is not None and done["waitMs"] is not None, "a finished job has wait and run time")

sorted_job = wait_for(token_b, sort_id, ["COMPLETED"], 15)
check(sorted_job is not None and sorted_job["result"] == "1 3 7 9", "client B gets the Sorting result")

status, answer = call("POST", "/api/client/jobs/%d/cancel" % fact_id, token=token_a)
check(status == 409, "a finished job cannot be cancelled")

status, word_job = call("POST", "/api/client/jobs", {"jobType": 7, "priority": 2, "inputData": "samples/sample.txt"}, token_a)
status2, missing_job = call("POST", "/api/client/jobs", {"jobType": 7, "priority": 2, "inputData": "samples/no_such_file.txt"}, token_a)
status3, empty_job = call("POST", "/api/client/jobs", {"jobType": 7, "priority": 2, "inputData": ""}, token_a)
check(status == 200 and status2 == 200 and status3 == 400, "word count jobs are sent and an empty path is refused")

counted = wait_for(token_a, word_job.get("jobId"), ["COMPLETED", "FAILED"], 15)
check(counted is not None and counted["result"] == "4 lines, 46 words, 251 characters" and counted["input"] == "samples/sample.txt", "client A gets the word count of the sample file")

status, parent_job = call("POST", "/api/client/jobs", {"jobType": 6, "priority": 1, "value": 2}, token_a)
status2, child_job = call("POST", "/api/client/jobs", {"jobType": 1, "priority": 1, "value": 6, "dependsOn": parent_job.get("jobId")}, token_a)
status3, stolen = call("POST", "/api/client/jobs", {"jobType": 1, "priority": 1, "value": 6, "dependsOn": parent_job.get("jobId")}, token_b)
status4, unknown = call("POST", "/api/client/jobs", {"jobType": 1, "priority": 1, "value": 6, "dependsOn": 999999999}, token_a)
check(status == 200 and status2 == 200 and status3 == 400 and status4 == 400, "a client can make a job wait for its own job only")

waiting = job_of(token_a, child_job.get("jobId"))
check(waiting is not None and waiting["status"] == "WAITING" and waiting["dependsOn"] == parent_job.get("jobId"), "the second job shows WAITING and which job it waits for")

child = wait_for(token_a, child_job.get("jobId"), ["COMPLETED", "FAILED"], 15)
check(child is not None and child["status"] == "COMPLETED" and child["result"] == "720", "the second job runs after the first one")

missing = wait_for(token_a, missing_job.get("jobId"), ["COMPLETED", "FAILED"], 15)
check(missing is not None and missing["status"] == "FAILED" and missing["result"].startswith("Cannot open file"), "a word count of a missing file is FAILED")

status, workers = call("GET", "/api/workers")
statuses = [worker["status"] for worker in workers.get("workers", [])]
check(status == 200 and len(statuses) == 3 and all(s in ["IDLE", "BUSY", "RESTARTING", "CRASHED"] for s in statuses), "the worker endpoint shows 3 workers")
check(any(job["jobId"] == fact_id and job["workerId"] in [1, 2, 3] for job in workers.get("recentJobs", [])), "the worker endpoint lists finished jobs with their worker")

status, logs = call("GET", "/api/logs?worker=1")
check(status == 200 and all("Worker 1 " in line for line in logs["logs"]), "worker 1 logs contain only Worker 1 lines")

status, overview = call("POST", "/api/jobs", {"jobType": 1, "priority": 1, "value": 3})
check(status == 200, "the overview page can still send jobs")

if failures > 0:
    print("Web API test failed")
    sys.exit(1)

print("Web API test passed")
