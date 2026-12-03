
// ==========================================
// JOB SUBMISSION - TAHMID
// ==========================================

const jobForm = document.getElementById("jobForm");
const jobType = document.getElementById("jobType");
const priority = document.getElementById("priority");
const jobInput = document.getElementById("jobInput");
const responseMessage = document.getElementById("responseMessage");

// Change input placeholder according to job type
jobType.addEventListener("change", function () {

    if (jobType.value === "4") {
        jobInput.placeholder = "Enter numbers separated by spaces";
    } else {
        jobInput.placeholder = "Enter a number";
    }

    jobInput.value = "";
    responseMessage.textContent = "";
});

// Handle job submission
jobForm.addEventListener("submit", async function (event) {

    event.preventDefault();

    const type = jobType.value;
    const input = jobInput.value.trim();
    const selectedPriority = priority.value;

    if (type === "4") {

        const numbers = input.split(/\s+/);

        if (numbers.some(number => !/^-?\d+$/.test(number))) {
            responseMessage.textContent =
                "Please enter a valid list of integers.";
            return;
        }

        if (input.length > 255) {
            responseMessage.textContent = "Input is too long.";
            return;
        }

    } else {

        if (!/^\d+$/.test(input)) {
            responseMessage.textContent =
                "Please enter a valid non-negative integer.";
            return;
        }

        const number = Number(input);

        if (!Number.isSafeInteger(number) || number > 2147483647) {
            responseMessage.textContent = "Number is too large.";
            return;
        }

        if (type === "1" && number > 20) {
            responseMessage.textContent =
                "Factorial supports numbers from 0 to 20.";
            return;
        }

        if (type === "5" && number > 93) {
            responseMessage.textContent =
                "Fibonacci supports numbers from 0 to 93.";
            return;
        }
    }

    responseMessage.textContent = "Submitting job...";

    try {

        const response = await fetch(
            "http://127.0.0.1:8080/api/jobs",
            {
                method: "POST",
                headers: {
                    "Content-Type": "application/x-www-form-urlencoded"
                },
                body: new URLSearchParams({
                    jobType: type,
                    priority: selectedPriority,
                    input: input
                })
            }
        );

        const message = await response.text();

        if (!response.ok) {
            throw new Error(message);
        }

        responseMessage.textContent = message;

        jobForm.reset();
        jobInput.placeholder = "Enter a number or list of numbers";

    } catch (error) {

        responseMessage.textContent = "Error: " + error.message;
    }
});


// ==========================================
// LOAD REAL BACKEND DATA - TANZIM
// ==========================================

async function loadDashboardData() {

    try {

        const response = await fetch("data.json?t=" + Date.now());

        if (!response.ok) {
            throw new Error("Could not load dashboard data");
        }

        const data = await response.json();

        displayWorkers(data);
        displayJobResults(data);

    } catch (error) {

        console.error("Dashboard loading error:", error);
    }
}


// ==========================================
// DISPLAY WORKER STATUS
// ==========================================

function displayWorkers(data) {

    const workerList = document.getElementById("worker-list");

    if (!workerList) return;

    workerList.innerHTML = "";

    data.workers.forEach(worker => {

        const workerCard = document.createElement("div");
        workerCard.className = "worker-card";

        const heading = document.createElement("h3");
        heading.textContent = "Worker " + worker.workerId;

        const details = [
            "Process ID: " + (worker.pid || "Not Started"),
            "Status: " + worker.status,
            "Current Job: " + (worker.currentJobId || "No Active Job"),
            "Completed Jobs: " + worker.completedJobs
        ];

        workerCard.appendChild(heading);

        details.forEach(detail => {
            const paragraph = document.createElement("p");
            paragraph.textContent = detail;
            workerCard.appendChild(paragraph);
        });

        workerList.appendChild(workerCard);
    });

    const totalWorkers = document.getElementById("total-workers");

    if (totalWorkers) {
        totalWorkers.textContent = data.totalWorkers;
    }
}


// ==========================================
// DISPLAY JOB EXECUTION RESULTS
// ==========================================

function displayJobResults(data) {

    const jobResults = document.getElementById("job-results");

    if (!jobResults) return;

    jobResults.innerHTML = "";

    data.jobs.forEach(job => {

        const row = document.createElement("tr");

        const values = [
            job.jobId,
            job.jobType,
            job.workerPid,
            job.result,
            job.status
        ];

        values.forEach(value => {

            const cell = document.createElement("td");
            cell.textContent = value ?? "";
            row.appendChild(cell);

        });

        jobResults.appendChild(row);
    });

    const completedJobs = document.getElementById("completed-jobs");
    const runningJobs = document.getElementById("running-jobs");

    if (completedJobs) {
        completedJobs.textContent =
            data.jobs.filter(job => job.status === "COMPLETED").length;
    }

    if (runningJobs) {
        runningJobs.textContent =
            data.jobs.filter(job => job.status === "RUNNING").length;
    }
}


// ==========================================
// INITIALIZE DASHBOARD
// ==========================================

loadDashboardData();

setInterval(loadDashboardData, 1000);
