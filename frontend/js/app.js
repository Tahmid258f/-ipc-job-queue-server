let nextJobId = 202;

document.getElementById("submitJob").addEventListener("click", async function () {

    const jobName = document.getElementById("jobName").value.trim();
    const jobType = document.getElementById("jobType").value;
    const jobValue = Number(document.getElementById("jobValue").value);
    const priorityText = document.getElementById("priority").value;

    const priorityMap = {
        "High": 1,
        "Normal": 2,
        "Low": 3
    };

    if (jobName === "") {
        alert("Please enter a job name!");
        return;
    }

    if (!Number.isInteger(jobValue) || jobValue < 1) {
        alert("Please enter a valid job value!");
        return;
    }

    const jobData = {
        jobId: nextJobId,
        jobName: jobName,
        jobType: jobType,
        priority: priorityMap[priorityText],
        value: jobValue
    };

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

        row.innerHTML = `
            <td>J${jobData.jobId}</td>
            <td>${jobName}</td>
            <td>${priorityText}</td>
            <td>Pending</td>
        `;

        document.getElementById("totalJobs").textContent =
            Number(document.getElementById("totalJobs").textContent) + 1;

        document.getElementById("pendingJobs").textContent =
            Number(document.getElementById("pendingJobs").textContent) + 1;

        nextJobId++;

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
