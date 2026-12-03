// ==================================
// JOB SUBMISSION FORM (Tahmid)
// ==================================

// Get HTML elements
const jobForm = document.getElementById("jobForm");
const jobType = document.getElementById("jobType");
const priority = document.getElementById("priority");
const jobInput = document.getElementById("jobInput");
const responseMessage = document.getElementById("responseMessage");
const submitButton = document.getElementById("submitButton");

// Only run when the job submission form is on the page
if (jobForm) {

    // Change input placeholder according to job type
    jobType.addEventListener("change", function () {

        if (jobType.value === "4") {
            jobInput.placeholder = "Enter numbers separated by spaces";
        }
        else {
            jobInput.placeholder = "Enter a number";
        }

        jobInput.value = "";
        responseMessage.textContent = "";
    });

    // Handle form submission
    jobForm.addEventListener("submit", function (event) {

        event.preventDefault();

        const type = jobType.value;
        const input = jobInput.value.trim();
        const selectedPriority = priority.value;

        // Validate sorting input
        if (type === "4") {

            const numbers = input.split(/\s+/);

            if (numbers.some(number => !/^-?\d+$/.test(number))) {
                responseMessage.textContent = "Please enter a valid list of integers.";
                return;
            }

            if (input.length > 255) {
                responseMessage.textContent = "Input is too long.";
                return;
            }
        }

        // Validate numeric input
        else {

            if (!/^\d+$/.test(input)) {
                responseMessage.textContent = "Please enter a valid non-negative integer.";
                return;
            }

            const number = Number(input);

            if (!Number.isSafeInteger(number)) {
                responseMessage.textContent = "Number is too large.";
                return;
            }

            if (type === "1" && number > 20) {
                responseMessage.textContent = "Factorial supports numbers from 0 to 20.";
                return;
            }

            if (type === "5" && number > 93) {
                responseMessage.textContent = "Fibonacci supports numbers from 0 to 93.";
                return;
            }

            if (number > 2147483647) {
                responseMessage.textContent = "Number is too large.";
                return;
            }
        }

        responseMessage.textContent = "Submitting job...";

        submitButton.disabled = true;
        submitButton.textContent = "Submitting...";

            fetch("http://127.0.0.1:8080/api/jobs", {
            method: "POST",
            headers: {
                "Content-Type": "application/x-www-form-urlencoded"
            },
            body: new URLSearchParams({
                jobType: type,
                priority: selectedPriority,
                input: input
            })
        })
            .then(async response => {
                const message = await response.text();

                if (!response.ok) {
                    throw new Error(message);
                }

                responseMessage.textContent = message;
                jobInput.value = "";
            })
            .catch(error => {
                responseMessage.textContent = "Error: " + error.message;
            })
            .finally(() => {
                submitButton.disabled = false;
                submitButton.textContent = "Submit Job";
            });
    });
}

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
