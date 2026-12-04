document.getElementById("submitJob").addEventListener("click", async function () {

    const jobType = Number(document.getElementById("jobType").value);
    const jobValueText = document.getElementById("jobValue").value.trim();
    const priorityText = document.getElementById("priority").value;

    const SORTING = 4;

    const priorityMap = {
        "High": 1,
        "Normal": 2,
        "Low": 3
    };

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

        document.getElementById("jobValue").value = "";
        loadDashboardData();

        alert("Job " + result.jobId + " submitted!");

    } catch (error) {

        alert("Backend Error: " + error.message);

    }

});
async function updateLogs() {
    try {
        const response = await fetch("http://localhost:18080/api/logs");

        if (!response.ok) {
            throw new Error("Failed to load logs");
        }

        const data = await response.json();
        const logList = document.getElementById("logList");

        if (data.logs.length === 0) {
            logList.textContent = "No logs yet.";
            return;
        }

        logList.textContent = "";

        for (let i = data.logs.length - 1; i >= 0; i--) {
            const text = data.logs[i];
            const line = document.createElement("p");
            const end = text.indexOf("] ");

            if (text.startsWith("[") && end !== -1) {
                const time = document.createElement("span");
                time.className = "log-time";
                time.textContent = text.slice(0, end + 1);
                line.appendChild(time);
                line.appendChild(document.createTextNode(text.slice(end + 1)));
            }
            else {
                line.textContent = text;
            }

            if (text.includes("failed") || text.includes("crashed") || text.includes("terminated")) {
                line.className = "log-fail";
            }

            logList.appendChild(line);
        }

    } catch (error) {
        console.log("Logs Error:", error);
    }
}

updateLogs();
setInterval(updateLogs, 2000);
