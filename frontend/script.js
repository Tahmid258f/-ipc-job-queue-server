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

        displaySummary(data);
        displayWorkers(data);
        displayJobResults(data);
    }
    catch (error) {
        console.error("Dashboard loading error:", error);
        showSummaryOffline();
    }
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

function displayWorkers(data) {
    const workerList = document.getElementById("worker-list");

    workerList.innerHTML = "";

    data.workers.forEach(worker => {
        const workerCard = document.createElement("div");

        workerCard.className = "worker-card";

        const title = document.createElement("h3");
        title.textContent = "Worker " + worker.workerId;
        workerCard.appendChild(title);

        const lines = [
            "Process ID: " + (worker.pid || "Not Started"),
            "Status: " + worker.status,
            "Current Job: " + (worker.currentJobId || "No Active Job"),
            "Completed Jobs: " + worker.completedJobs
        ];

        lines.forEach(text => {
            const line = document.createElement("p");
            line.textContent = text;
            workerCard.appendChild(line);
        });

        workerList.appendChild(workerCard);
    });
}

// ==================================
// DISPLAY JOB RESULTS
// ==================================

function displayJobResults(data) {
    const jobResults = document.getElementById("job-results");

    jobResults.innerHTML = "";

    data.jobs.forEach(job => {
        const row = document.createElement("tr");

        row.insertCell().textContent = job.jobId;
        row.insertCell().textContent = job.jobType;
        row.insertCell().textContent = job.workerPid;
        row.insertCell().textContent = job.result;
        row.insertCell().textContent = job.status;

        jobResults.appendChild(row);
    });
}

// ==================================
// INITIALIZE DASHBOARD
// ==================================

loadDashboardData();

setInterval(loadDashboardData, 1000);
