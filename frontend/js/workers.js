function timeOfDay(ms) {
    return new Date(ms).toLocaleTimeString([], { hour: "2-digit", minute: "2-digit", second: "2-digit" });
}

function createWorkerCard(workerId) {
    const card = makeElement("article", "worker-tile");
    card.id = "worker-" + workerId;

    const top = makeElement("div", "worker-top");
    const name = makeElement("h3", "worker-name");
    name.textContent = "Worker " + workerId;
    top.appendChild(name);
    top.appendChild(makeElement("span", "badge"));

    card.appendChild(top);
    card.appendChild(makeElement("p", "worker-pid mono"));
    card.appendChild(makeElement("p", "worker-now"));
    card.appendChild(makeElement("p", "worker-job mono"));
    card.appendChild(makeElement("dl", "fact-list"));

    return card;
}

function setFacts(list, facts) {
    if (list.children.length !== facts.length * 2) {
        list.textContent = "";

        facts.forEach(() => {
            list.appendChild(makeElement("dt", ""));
            list.appendChild(makeElement("dd", "mono"));
        });
    }

    facts.forEach((fact, i) => {
        setText(list.children[i * 2], fact[0]);
        setText(list.children[i * 2 + 1], fact[1]);
    });
}

function describeNow(worker, now) {
    if (worker.status === "BUSY" && worker.currentJob) {
        return "Running for " + formatDuration(worker.currentJob.runMs);
    }

    if (worker.status === "BUSY") {
        return "Starting a job";
    }

    if (worker.status === "RESTARTING") {
        return "Crashed. Restarting in " + formatDuration(Math.max(worker.restartAtMs - now, 0));
    }

    if (worker.status === "CRASHED") {
        return "Crashed and not restarted";
    }

    return "Waiting for a job";
}

function describeJob(worker) {
    const job = worker.currentJob;

    if (worker.status !== "BUSY" || !job) {
        return "";
    }

    return "Job " + job.jobId + " · " + job.jobType + " " + job.input + " · " + (priorityNames[job.priority] || job.priority);
}

function displayWorkers(data) {
    const list = document.getElementById("worker-list");

    data.workers.forEach(worker => {
        let card = document.getElementById("worker-" + worker.workerId);

        if (!card) {
            card = createWorkerCard(worker.workerId);
            list.appendChild(card);
        }

        const badge = card.querySelector(".badge");
        const alive = worker.status === "BUSY" || worker.status === "IDLE";

        card.classList.toggle("is-busy", worker.status === "BUSY");
        card.classList.toggle("is-down", !alive);
        badge.className = "badge badge-" + worker.status.toLowerCase();
        setText(badge, worker.status);

        setText(card.querySelector(".worker-pid"),
            !worker.pid ? "Not started" :
            alive ? "PID " + worker.pid + " · up " + formatDuration(data.nowMs - worker.startedMs) :
            "PID " + worker.pid + " (exited)");

        setText(card.querySelector(".worker-now"), describeNow(worker, data.nowMs));

        const jobLine = card.querySelector(".worker-job");
        setText(jobLine, describeJob(worker));
        jobLine.hidden = jobLine.textContent === "";

        setFacts(card.querySelector(".fact-list"), [
            ["Completed", worker.completedJobs],
            ["Failed", worker.failedJobs],
            ["Restarts", worker.restartCount + " of " + data.maxRestarts],
            ["Last crash", worker.lastExitMs > 0 ? worker.lastExitReason + " at " + timeOfDay(worker.lastExitMs) : "None"]
        ]);
    });

    setText(document.getElementById("restartNote"),
        "A crashed worker is restarted after " + data.restartDelayMs / 1000 + " seconds, at most " +
        data.maxRestarts + " times. Its running job is sent to the queue again, at most 2 times.");
}

function displaySummary(data) {
    const alive = data.workers.filter(worker => worker.status === "BUSY" || worker.status === "IDLE").length;
    const busy = data.workers.filter(worker => worker.status === "BUSY").length;
    const total = key => data.workers.reduce((sum, worker) => sum + worker[key], 0);

    setText(document.getElementById("sumAlive"), alive + " of " + data.workers.length);
    setText(document.getElementById("sumBusy"), busy + " busy");
    setText(document.getElementById("sumRestarts"), total("restartCount"));
    setText(document.getElementById("sumCompleted"), total("completedJobs"));
    setText(document.getElementById("sumFailed"), total("failedJobs"));
}

function displayRecentJobs(jobs) {
    const body = document.getElementById("recentJobs");
    const emptyRow = body.querySelector(".empty-row");

    emptyRow.hidden = jobs.length > 0;

    Array.from(body.querySelectorAll("tr")).forEach(row => {
        if (row !== emptyRow) {
            row.remove();
        }
    });

    jobs.forEach(job => {
        const row = body.insertRow();
        const priority = priorityNames[job.priority] || job.priority;

        row.insertCell().textContent = job.jobId;
        row.insertCell().textContent = "Worker " + job.workerId;
        row.insertCell().textContent = job.jobType;

        const priorityTag = makeElement("span", "priority priority-" + String(priority).toLowerCase());
        priorityTag.textContent = priority;
        row.insertCell().appendChild(priorityTag);

        const badge = makeElement("span", "badge badge-" + job.status.toLowerCase());
        badge.textContent = job.status;
        row.insertCell().appendChild(badge);

        row.insertCell().textContent = formatDuration(job.waitMs);
        row.insertCell().textContent = formatDuration(job.runMs);
        row.insertCell().textContent = job.cpuUs > 0 ? (job.cpuUs / 1000).toFixed(2) + " ms" : "-";

        [0, 5, 6, 7].forEach(i => row.cells[i].className = "mono");
    });
}

function showOffline(status, message) {
    setServerStatus(false, status);
    setText(document.getElementById("workerMessage"), message);
    document.getElementById("worker-list").classList.add("stale");
}

async function loadWorkers() {
    let response;

    try {
        response = await fetch(API + "/api/workers");
    }
    catch (error) {
        showOffline("Web API offline", "Could not reach the web API on port 18080. Start ./bin/web_api.");
        return;
    }

    if (!response.ok) {
        showOffline("Job server stopped", "The job server is not running. Start ./bin/server.");
        return;
    }

    const data = await response.json();

    setServerStatus(true);
    setText(document.getElementById("workerMessage"), "");
    document.getElementById("worker-list").classList.remove("stale");
    displaySummary(data);
    displayWorkers(data);
    displayRecentJobs(data.recentJobs);
}

document.getElementById("logWorker").addEventListener("change", function () {
    document.getElementById("logList").dataset.path = "/api/logs?worker=" + this.value;
    updateLogs();
});

loadWorkers();
setInterval(loadWorkers, 1000);
