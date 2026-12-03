
// ==================================
// LOAD REAL BACKEND DATA
// ==================================

async function loadDashboardData() {
    try {
        const response = await fetch("data.json?t=" + Date.now());

        if (!response.ok) {
            throw new Error("Could not load dashboard data");
        }

        const data = await response.json();

        displayWorkers(data);
        displayJobResults(data);
    }
    catch (error) {
        console.error("Dashboard loading error:", error);
    }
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

        workerCard.innerHTML = `
            <h3>Worker ${worker.workerId}</h3>
            <p>Process ID: ${worker.pid || "Not Started"}</p>
            <p>Status: ${worker.status}</p>
            <p>Current Job: ${
                worker.currentJobId || "No Active Job"
            }</p>
            <p>Completed Jobs: ${worker.completedJobs}</p>
        `;

        workerList.appendChild(workerCard);
    });

    document.getElementById("total-workers").textContent =
        data.totalWorkers;
}

// ==================================
// DISPLAY JOB RESULTS
// ==================================

function displayJobResults(data) {
    const jobResults = document.getElementById("job-results");

    jobResults.innerHTML = "";

    data.jobs.forEach(job => {
        const row = document.createElement("tr");

        row.innerHTML = `
            <td>${job.jobId}</td>
            <td>${job.jobType}</td>
            <td>${job.workerPid}</td>
            <td>${job.result}</td>
            <td>${job.status}</td>
        `;

        jobResults.appendChild(row);
    });

    document.getElementById("completed-jobs").textContent =
        data.jobs.filter(job => job.status === "COMPLETED").length;

    document.getElementById("running-jobs").textContent =
        data.jobs.filter(job => job.status === "RUNNING").length;
}

// ==================================
// INITIALIZE DASHBOARD
// ==================================

loadDashboardData();

setInterval(loadDashboardData, 1000);
