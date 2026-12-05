// ==================================
// LOAD REAL BACKEND DATA
// ==================================

async function loadDashboardData() {
    try {
        const response = await fetch("http://localhost:18080/api/dashboard");

        if (!response.ok) {
            throw new Error("Could not load dashboard data");
        }

        const data = await response.json();

        setServerStatus(true);
        displaySummary(data);
        displayWorkers(data);
        displayJobResults(data);
        displayRace(data);
        displayScheduling(data);
    }
    catch (error) {
        console.error("Dashboard loading error:", error);
        setServerStatus(false);
        showSummaryOffline();
    }
}

function setServerStatus(online) {
    const status = document.getElementById("serverStatus");

    status.className = "status " + (online ? "online" : "offline");

    if (online && formMessage.textContent.startsWith("Could not reach")) {
        showMessage("", "");
    }
    setText(status, online ? "Server online" : "Server offline");

    document.getElementById("worker-list").classList.toggle("stale", !online);
    document.getElementById("ipcList").classList.toggle("stale", !online);
}

// ==================================
// DISPLAY SUMMARY
// ==================================

function displaySummary(data) {
    document.getElementById("sumWorkers").textContent = data.totalWorkers;
    document.getElementById("sumBusy").textContent = data.summary.busy + " busy";
    document.getElementById("sumQueued").textContent = data.summary.pending;
    document.getElementById("sumCompleted").textContent = data.summary.completed;
    document.getElementById("sumFailed").textContent = data.summary.failed;
    document.getElementById("sumFailed").classList.toggle("has-failed", data.summary.failed > 0);
}

function showSummaryOffline() {
    ["sumWorkers", "sumQueued", "sumCompleted", "sumFailed"].forEach(id => {
        document.getElementById(id).textContent = "-";
    });

    document.getElementById("sumBusy").textContent = "server offline";
}

// ==================================
// DISPLAY WORKER STATUS
// ==================================

function makeElement(tag, className) {
    const element = document.createElement(tag);
    element.className = className;
    return element;
}

function setText(element, text) {
    if (element.textContent !== String(text)) {
        element.textContent = text;
    }
}

function createWorkerTile(workerId) {
    const tile = makeElement("article", "worker-tile");
    tile.id = "worker-" + workerId;

    const top = makeElement("div", "worker-top");
    const name = makeElement("h3", "worker-name");
    name.textContent = "Worker " + workerId;
    const badge = makeElement("span", "badge");
    top.appendChild(name);
    top.appendChild(badge);

    const pid = makeElement("p", "worker-pid mono");
    const job = makeElement("p", "worker-job");
    const counts = makeElement("p", "worker-counts");

    tile.appendChild(top);
    tile.appendChild(pid);
    tile.appendChild(job);
    tile.appendChild(counts);

    return tile;
}

function displayWorkers(data) {
    const workerList = document.getElementById("worker-list");

    data.workers.forEach(worker => {
        let tile = document.getElementById("worker-" + worker.workerId);

        if (!tile) {
            tile = createWorkerTile(worker.workerId);
            workerList.appendChild(tile);
        }

        const busy = worker.status === "BUSY";
        const badge = tile.querySelector(".badge");

        tile.classList.toggle("is-busy", busy);
        badge.className = "badge badge-" + worker.status.toLowerCase();
        setText(badge, worker.status);

        setText(tile.querySelector(".worker-pid"),
            worker.pid ? "PID " + worker.pid : "Not started");

        setText(tile.querySelector(".worker-job"),
            busy && worker.currentJobId ? "Running job " + worker.currentJobId :
            worker.status === "RESTARTING" ? "Crashed, restarting soon" :
            worker.status === "CRASHED" ? "Crashed too often, not restarted" : "Waiting for a job");

        setText(tile.querySelector(".worker-counts"),
            worker.completedJobs + " done · " + worker.failedJobs + " failed");
    });
}

// ==================================
// DISPLAY JOBS
// ==================================

const priorityNames = { 1: "High", 2: "Normal", 3: "Low" };

function createJobRow(jobId) {
    const row = document.createElement("tr");
    row.id = "job-" + jobId;

    const idCell = makeElement("td", "mono");
    idCell.textContent = jobId;
    row.appendChild(idCell);

    row.appendChild(makeElement("td", ""));

    const priorityCell = makeElement("td", "");
    priorityCell.appendChild(makeElement("span", "priority"));
    row.appendChild(priorityCell);

    row.appendChild(makeElement("td", "mono"));

    const statusCell = makeElement("td", "");
    const statusWrap = makeElement("div", "status-wrap");
    statusWrap.appendChild(makeElement("span", "badge"));
    statusCell.appendChild(statusWrap);

    const cancelButton = makeElement("button", "cancel-button");
    cancelButton.type = "button";
    cancelButton.textContent = "Cancel";
    cancelButton.hidden = true;
    cancelButton.setAttribute("aria-label", "Cancel job " + jobId);
    cancelButton.addEventListener("click", function () {
        cancelJob(jobId, cancelButton);
    });
    statusWrap.appendChild(cancelButton);

    row.appendChild(statusCell);

    row.appendChild(makeElement("td", "mono"));
    row.appendChild(makeElement("td", "mono"));

    const resultCell = makeElement("td", "result-cell");
    const resultButton = makeElement("button", "result-text mono");
    resultButton.type = "button";
    resultButton.setAttribute("aria-expanded", "false");
    resultButton.addEventListener("click", function () {
        const open = resultButton.getAttribute("aria-expanded") === "true";
        resultButton.setAttribute("aria-expanded", open ? "false" : "true");
    });
    resultCell.appendChild(resultButton);
    row.appendChild(resultCell);

    return row;
}

function displayJobResults(data) {
    const jobResults = document.getElementById("job-results");
    const emptyRow = jobResults.querySelector(".empty-row");
    const keep = {};

    if (emptyRow) {
        emptyRow.hidden = data.jobs.length > 0;
    }

    let previous = emptyRow;

    data.jobs.forEach(job => {
        let row = document.getElementById("job-" + job.jobId);

        if (!row) {
            row = createJobRow(job.jobId);
        }

        const cells = row.cells;
        const priority = priorityNames[job.priority] || job.priority;
        const priorityTag = cells[2].firstChild;
        const statusTag = cells[4].querySelector(".badge");
        const resultButton = cells[7].firstChild;

        setText(cells[1], job.jobType);
        priorityTag.className = "priority priority-" + String(priority).toLowerCase();
        setText(priorityTag, priority);
        setText(cells[3], job.workerPid || "-");
        statusTag.className = "badge badge-" + job.status.toLowerCase();
        setText(statusTag, job.status);

        const cancelButton = cells[4].querySelector(".cancel-button");
        cancelButton.hidden = job.status !== "RUNNING";

        if (cancelButton.hidden) {
            cancelButton.disabled = false;
            cancelButton.textContent = "Cancel";
        }
        setText(cells[5], job.startMs > 0 && job.submitMs > 0 ? formatSeconds(job.startMs - job.submitMs) : "-");
        setText(cells[6], job.endMs > 0 ? formatCpu(job.cpuUs) : "-");
        setText(resultButton, job.result || "-");
        resultButton.disabled = !job.result;

        const wanted = previous ? previous.nextElementSibling : jobResults.firstElementChild;

        if (row !== wanted) {
            jobResults.insertBefore(row, wanted);
        }

        previous = row;
        keep[row.id] = true;
    });

    Array.from(jobResults.querySelectorAll("tr")).forEach(row => {
        if (row !== emptyRow && !keep[row.id]) {
            row.remove();
        }
    });
}

async function cancelJob(jobId, button) {
    button.disabled = true;
    button.textContent = "Cancelling...";

    try {
        const response = await fetch("http://localhost:18080/api/jobs/" + jobId + "/cancel", {
            method: "POST"
        });

        const result = await response.json();

        if (!response.ok) {
            showMessage(result.message, "error");
            button.disabled = false;
            button.textContent = "Cancel";
            return;
        }

        showMessage("Cancel sent for job " + jobId + ".", "success");
        loadDashboardData();
    }
    catch (error) {
        showMessage("Could not reach the web API on port 18080. Start ./bin/web_api and try again.", "error");
        button.disabled = false;
        button.textContent = "Cancel";
    }
}

// ==================================
// RACE CONDITION DEMO
// ==================================

let raceRun = null;

function formatNumber(number) {
    return Number(number).toLocaleString("en-US");
}

function showRaceResult(useLock, value, note, kind) {
    const box = document.getElementById(useLock ? "raceResultLock" : "raceResultNoLock");

    box.className = "race-result " + kind;
    setText(box.querySelector(".race-value"), value);
    setText(box.querySelector(".race-note"), note);
}

function setRaceButtons(disabled) {
    document.getElementById("raceLock").disabled = disabled;
    document.getElementById("raceNoLock").disabled = disabled;
}

async function startRace(useLock) {
    setRaceButtons(true);
    showRaceResult(useLock, "...", "Running 3 Count jobs", "");

    try {
        const response = await fetch("http://localhost:18080/api/race", {
            method: "POST",
            headers: {
                "Content-Type": "application/json"
            },
            body: JSON.stringify({ lock: useLock })
        });

        const result = await response.json();

        if (!response.ok) {
            showRaceResult(useLock, "-", result.message, "bad");
            setRaceButtons(false);
            return;
        }

        raceRun = { lock: useLock, jobIds: result.jobIds };
    }
    catch (error) {
        showRaceResult(useLock, "-", "Could not reach the web API on port 18080", "bad");
        setRaceButtons(false);
    }
}

function displayRace(data) {
    if (raceRun === null || !data.race) {
        return;
    }

    const jobs = data.jobs.filter(job => raceRun.jobIds.includes(job.jobId));
    const done = jobs.filter(job => job.status !== "RUNNING" && job.status !== "PENDING");

    if (done.length < raceRun.jobIds.length) {
        return;
    }

    const useLock = raceRun.lock;
    raceRun = null;
    setRaceButtons(false);

    if (done.some(job => job.status !== "COMPLETED")) {
        showRaceResult(useLock, "-", "A Count job did not finish", "bad");
        return;
    }

    const lost = data.race.expected - data.race.counter;
    const note = "Expected " + formatNumber(data.race.expected) + " · Lost " + formatNumber(lost);

    showRaceResult(useLock, formatNumber(data.race.counter), note, lost === 0 ? "good" : "bad");
}

document.getElementById("raceLock").addEventListener("click", function () {
    startRace(true);
});

document.getElementById("raceNoLock").addEventListener("click", function () {
    startRace(false);
});

// ==================================
// SCHEDULING AND METRICS
// ==================================

const schedulerNames = { priority: "Priority", fifo: "FIFO", aging: "Priority with aging" };
const schedulerHints = {
    priority: "High jobs first, then Normal, then Low",
    fifo: "Jobs run in the order they arrived",
    aging: "Priority, but a waiting job moves up one level every second"
};

const schedulerSelect = document.getElementById("schedulerMode");
const workloadMessage = document.getElementById("workloadMessage");
const compareRows = {};
let workloadRun = null;

function formatSeconds(ms) {
    return (ms / 1000).toFixed(2) + " s";
}

function formatCpu(us) {
    return (us / 1000).toFixed(2) + " ms";
}

function average(values) {
    if (values.length === 0) {
        return 0;
    }

    return values.reduce((sum, value) => sum + value, 0) / values.length;
}

function showSchedulerHint(mode) {
    setText(document.getElementById("schedulerHint"), schedulerHints[mode]);
}

function displayScheduling(data) {
    if (document.activeElement !== schedulerSelect && workloadRun === null) {
        schedulerSelect.value = data.scheduler;
        showSchedulerHint(data.scheduler);
    }

    const metrics = data.metrics;
    const byPriority = metrics.waitByPriority;
    const parts = [];

    if (byPriority.high !== null) parts.push("High " + formatSeconds(byPriority.high));
    if (byPriority.normal !== null) parts.push("Normal " + formatSeconds(byPriority.normal));
    if (byPriority.low !== null) parts.push("Low " + formatSeconds(byPriority.low));

    setText(document.getElementById("metricThroughput"), metrics.throughput);
    setText(document.getElementById("metricWait"), metrics.finished > 0 ? formatSeconds(metrics.avgWaitMs) : "-");
    setText(document.getElementById("metricWaitByPriority"), parts.length > 0 ? parts.join(" · ") : "submit to start");
    setText(document.getElementById("metricTurnaround"), metrics.finished > 0 ? formatSeconds(metrics.avgTurnaroundMs) : "-");
    setText(document.getElementById("metricCpu"), metrics.finished > 0 ? formatCpu(metrics.avgCpuUs) : "-");

    const warning = document.getElementById("queueWarning");

    if (data.queueCapacity > 0 && data.queueCapacity < 28) {
        warning.hidden = false;
        setText(warning, "This system's message queue holds only " + data.queueCapacity +
            " jobs, so most of the workload waits outside the queue and every algorithm looks like FIFO. " +
            "Run the comparison on Ubuntu, where the queue holds 28 jobs.");
    }
    else {
        warning.hidden = true;
    }

    checkWorkload(data);
}

async function changeScheduler() {
    const mode = schedulerSelect.value;
    showSchedulerHint(mode);

    try {
        const response = await fetch("http://localhost:18080/api/scheduler", {
            method: "POST",
            headers: {
                "Content-Type": "application/json"
            },
            body: JSON.stringify({ mode: mode })
        });

        const result = await response.json();

        if (!response.ok) {
            showWorkloadMessage(result.message, "error");
        }
    }
    catch (error) {
        showWorkloadMessage("Could not reach the web API on port 18080", "error");
    }
}

function showWorkloadMessage(message, kind) {
    workloadMessage.textContent = message;
    workloadMessage.className = "form-message " + kind;
}

async function runWorkload() {
    const button = document.getElementById("runWorkload");
    button.disabled = true;
    schedulerSelect.disabled = true;
    showWorkloadMessage("Starting...", "");

    try {
        const response = await fetch("http://localhost:18080/api/workload", { method: "POST" });
        const result = await response.json();

        if (!response.ok) {
            throw new Error(result.message);
        }

        workloadRun = { mode: result.mode, jobIds: result.jobIds };
    }
    catch (error) {
        showWorkloadMessage(error.message || "Could not reach the web API on port 18080", "error");
        button.disabled = false;
        schedulerSelect.disabled = false;
    }
}

function checkWorkload(data) {
    if (workloadRun === null) {
        return;
    }

    const jobs = data.jobs.filter(job => workloadRun.jobIds.includes(job.jobId));
    const done = jobs.filter(job => job.status !== "RUNNING" && job.status !== "PENDING");
    const name = schedulerNames[workloadRun.mode];

    if (done.length < workloadRun.jobIds.length) {
        showWorkloadMessage("Running with " + name + ": " + done.length + " of " + workloadRun.jobIds.length + " jobs done", "");
        return;
    }

    const mode = workloadRun.mode;
    workloadRun = null;
    document.getElementById("runWorkload").disabled = false;
    schedulerSelect.disabled = false;

    if (done.some(job => job.status !== "COMPLETED")) {
        showWorkloadMessage("Some workload jobs did not complete", "error");
        return;
    }

    const wait = job => job.startMs - job.submitMs;
    const high = done.filter(job => job.priority === 1).map(wait);
    const low = done.filter(job => job.priority === 3).map(wait);
    const start = Math.min(...done.map(job => job.submitMs));
    const end = Math.max(...done.map(job => job.endMs));

    compareRows[mode] = {
        high: average(high),
        low: average(low),
        lowLongest: Math.max(...low),
        all: average(done.map(wait)),
        finished: end - start
    };

    showWorkloadMessage(name + " run finished.", "success");
    drawComparison();
}

function barCell(row, value, max) {
    const cell = row.insertCell();
    const wrap = makeElement("div", "bar-cell");
    const track = makeElement("span", "bar-track");
    const bar = makeElement("span", "bar");
    const label = makeElement("span", "bar-label mono");

    bar.style.width = (max > 0 ? Math.max(value / max * 100, 1) : 0) + "%";
    label.textContent = formatSeconds(value);
    track.appendChild(bar);
    wrap.appendChild(track);
    wrap.appendChild(label);
    wrap.title = formatSeconds(value);
    cell.appendChild(wrap);
}

function drawComparison() {
    const body = document.getElementById("compareResults");
    const modes = ["fifo", "priority", "aging"].filter(mode => compareRows[mode]);
    let max = 0;

    modes.forEach(mode => {
        const r = compareRows[mode];
        max = Math.max(max, r.high, r.low, r.lowLongest, r.all);
    });

    body.textContent = "";

    modes.forEach(mode => {
        const r = compareRows[mode];
        const row = body.insertRow();

        row.insertCell().textContent = schedulerNames[mode];
        barCell(row, r.high, max);
        barCell(row, r.low, max);
        barCell(row, r.lowLongest, max);
        barCell(row, r.all, max);

        const finished = row.insertCell();
        finished.className = "mono";
        finished.textContent = formatSeconds(r.finished);
    });
}

schedulerSelect.addEventListener("change", changeScheduler);
document.getElementById("runWorkload").addEventListener("click", runWorkload);

// ==================================
// IPC RESOURCES
// ==================================

function pidName(pid, processes) {
    if (pid === 0) {
        return "none yet";
    }

    let name = "client";

    if (pid === processes.server) {
        name = "server";
    }
    else if (pid === processes.webApi) {
        name = "web API";
    }
    else if (processes.workers.includes(pid)) {
        name = "Worker " + (processes.workers.indexOf(pid) + 1);
    }

    return pid + " (" + name + ")";
}

function timeAgo(time, now) {
    if (time === 0) {
        return "";
    }

    return ", " + Math.max(now - time, 0) + " s ago";
}

function setFacts(card, facts) {
    const list = card.querySelector(".ipc-facts");

    if (list.children.length !== facts.length * 2) {
        list.textContent = "";

        facts.forEach(() => {
            list.appendChild(makeElement("dt"));
            list.appendChild(makeElement("dd", "mono"));
        });
    }

    facts.forEach((fact, i) => {
        setText(list.children[i * 2], fact[0]);
        setText(list.children[i * 2 + 1], fact[1]);
    });
}

function setIds(card, item) {
    const key = "0x" + (item.key >>> 0).toString(16);
    setText(card.querySelector(".ipc-ids"), "key " + key + " · id " + item.id + " · mode " + item.mode.toString(8));
}

function showQueue(card, queue, data) {
    setIds(card, queue);

    const fill = card.querySelector(".meter-fill");
    fill.style.width = Math.min(queue.bytes / queue.maxBytes * 100, 100) + "%";
    fill.classList.toggle("full", queue.capacity > 0 && queue.messages >= queue.capacity);

    setFacts(card, [
        ["Messages", queue.messages + " of " + queue.capacity],
        ["Bytes", queue.bytes.toLocaleString() + " of " + queue.maxBytes.toLocaleString()],
        ["Last send", pidName(queue.lastSendPid, data.processes) + timeAgo(queue.lastSendTime, data.now)],
        ["Last receive", pidName(queue.lastReceivePid, data.processes) + timeAgo(queue.lastReceiveTime, data.now)]
    ]);
}

function displayIpc(data) {
    showQueue(document.getElementById("ipcJobQueue"), data.jobQueue, data);
    showQueue(document.getElementById("ipcResultQueue"), data.resultQueue, data);

    const memory = data.sharedMemory;
    const memoryCard = document.getElementById("ipcMemory");

    setIds(memoryCard, memory);
    setFacts(memoryCard, [
        ["Size", memory.size.toLocaleString() + " bytes"],
        ["Attached", memory.attached + " processes"],
        ["Created by", pidName(memory.creatorPid, data.processes)],
        ["Last attach or detach", pidName(memory.lastPid, data.processes) + timeAgo(memory.lastAttachTime, data.now)]
    ]);

    const semaphore = data.semaphore;
    const semaphoreCard = document.getElementById("ipcSemaphore");

    setIds(semaphoreCard, semaphore);
    setFacts(semaphoreCard, [
        ["Value", semaphore.value + (semaphore.value === 1 ? " (unlocked)" : " (locked)")],
        ["Waiting", semaphore.waiting + " processes"],
        ["Last operation", pidName(semaphore.lastPid, data.processes) + timeAgo(semaphore.lastOperationTime, data.now)]
    ]);
}

async function loadIpc() {
    try {
        const response = await fetch("http://localhost:18080/api/ipc");

        if (response.ok) {
            displayIpc(await response.json());
        }
    }
    catch (error) {
    }
}

// ==================================
// NAVIGATION HIGHLIGHT
// ==================================

const navLinks = Array.from(document.querySelectorAll(".sidebar .section-nav a"));

function setActiveLink(id) {
    navLinks.forEach(link => {
        const active = link.getAttribute("href") === "#" + id;

        link.classList.toggle("active", active);

        if (!active) {
            link.removeAttribute("aria-current");
        }
        else if (!link.hasAttribute("aria-current")) {
            link.setAttribute("aria-current", "true");

            const nav = link.parentElement;

            if (nav.scrollWidth > nav.clientWidth) {
                nav.scrollLeft = link.offsetLeft - nav.offsetLeft - 16;
            }
        }
    });
}

let clickedSection = "";
let clickedTime = 0;

navLinks.forEach(link => {
    link.addEventListener("click", function () {
        clickedSection = link.getAttribute("href").slice(1);
        clickedTime = Date.now();
        setActiveLink(clickedSection);
    });
});

function updateActiveLink() {
    let current = "dashboard";

    navLinks.forEach(link => {
        const section = document.querySelector(link.getAttribute("href"));

        if (section && section.getBoundingClientRect().top <= 140) {
            current = section.id;
        }
    });

    const clicked = clickedSection ? document.getElementById(clickedSection) : null;

    if (clicked) {
        const box = clicked.getBoundingClientRect();

        if (Date.now() - clickedTime < 1000 || (box.top <= 140 && box.bottom > 140)) {
            current = clickedSection;
        }
        else if (box.bottom <= 140) {
            clickedSection = "";
        }
    }

    if (window.innerHeight + window.scrollY >= document.body.scrollHeight - 4) {
        current = navLinks[navLinks.length - 1].getAttribute("href").slice(1);
    }

    setActiveLink(current);
}

window.addEventListener("scroll", updateActiveLink, { passive: true });
updateActiveLink();

// ==================================
// INITIALIZE DASHBOARD
// ==================================

loadDashboardData();

setInterval(loadDashboardData, 1000);
setInterval(loadIpc, 1000);
loadIpc();
