async function updateLogs() {
    try {
        const logList = document.getElementById("logList");

        if (!logList) {
            return;
        }

        const response = await fetch("http://localhost:18080" + (logList.dataset.path || "/api/logs"));

        if (!response.ok) {
            throw new Error("Failed to load logs");
        }

        const data = await response.json();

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

            if (text.includes("failed") || text.includes("crashed") || text.includes("terminated") || text.includes("Timed out") || text.includes("Killed by")) {
                line.className = "log-fail";
            }

            logList.appendChild(line);
        }

    } catch (error) {
        const logList = document.getElementById("logList");

        if (logList && logList.querySelector("p") === null) {
            logList.textContent = "Could not load the logs. Check that ./bin/web_api is running.";
        }
    }
}

updateLogs();
setInterval(updateLogs, 2000);
