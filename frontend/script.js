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
}

// ==================================
// DISPLAY SUMMARY
// ==================================

function displaySummary(data) {
    document.getElementById("sumWorkers").textContent = data.totalWorkers;
    document.getElementById("sumBusy").textContent = data.summary.busy + " busy";
    document.getElementById("sumQueued").textContent = data.summary.queued;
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
        badge.className = "badge " + (busy ? "badge-busy" : "badge-idle");
        setText(badge, worker.status);

        setText(tile.querySelector(".worker-pid"),
            worker.pid ? "PID " + worker.pid : "Not started");

        setText(tile.querySelector(".worker-job"),
            busy && worker.currentJobId ? "Running job " + worker.currentJobId : "Waiting for a job");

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
        const resultButton = cells[5].firstChild;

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
// NAVIGATION HIGHLIGHT
// ==================================

const navLinks = Array.from(document.querySelectorAll(".sidebar nav a"));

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
