document.getElementById("submitJob").addEventListener("click", async function () {

    const jobName = document.getElementById("jobName").value.trim();
    const jobType = Number(document.getElementById("jobType").value);
    const jobValueText = document.getElementById("jobValue").value.trim();
    const priorityText = document.getElementById("priority").value;

    const SORTING = 4;

    const priorityMap = {
        "High": 1,
        "Normal": 2,
        "Low": 3
    };

    if (jobName === "") {
        alert("Please enter a job name!");
        return;
    }

    const jobData = {
        jobType: jobType,
        priority: priorityMap[priorityText]
    };

    if (jobType === SORTING) {
        if (jobValueText === "") {
            alert("Please enter numbers for sorting!");
            return;
        }
        jobData.inputData = jobValueText;
    } else {
        const jobValue = Number(jobValueText);
        if (jobValueText === "" || !Number.isInteger(jobValue) || jobValue < 0) {
            alert("Please enter a valid job value!");
            return;
        }
        if (jobType === 1 && jobValue > 20) {
            alert("Factorial supports numbers from 0 to 20!");
            return;
        }
        if (jobType === 5 && jobValue > 90) {
            alert("Fibonacci supports numbers from 0 to 90!");
            return;
        }
        jobData.value = jobValue;
    }

    try {

        const response = await fetch("http://localhost:18080/api/jobs", {
            method: "POST",
            headers: {
                "Content-Type": "application/json"
            },
            body: JSON.stringify(jobData)
        });

        const result = await response.json();

        if (!response.ok) {
            throw new Error(result.message || "Job submission failed");
        }

        const table = document.getElementById("jobTable");
        const row = table.insertRow();

        row.insertCell().textContent = "J" + result.jobId;
        row.insertCell().textContent = jobName;
        row.insertCell().textContent = priorityText;
        row.insertCell().textContent = "Pending";

        document.getElementById("totalJobs").textContent =
            Number(document.getElementById("totalJobs").textContent) + 1;

        document.getElementById("pendingJobs").textContent =
            Number(document.getElementById("pendingJobs").textContent) + 1;

        alert("Job submitted successfully!");

        document.getElementById("jobName").value = "";
        document.getElementById("jobValue").value = "";

    } catch (error) {

        alert("Backend Error: " + error.message);

    }

});
async function updateQueueStats() {
    try {
        const response = await fetch("http://localhost:18080/api/queue-stats");

        if (!response.ok) {
            throw new Error("Failed to load queue stats");
        }

        const stats = await response.json();

        document.getElementById("pendingJobs").textContent =
            stats.pendingJobs;

    } catch (error) {
        console.log("Queue Stats Error:", error);
    }
}

updateQueueStats();
setInterval(updateQueueStats, 3000);
