let client = JSON.parse(localStorage.getItem("ipcClient") || "null");

function clientHeaders() {
    return client ? { "X-Client-Token": client.token } : {};
}

async function registerClient() {
    const response = await fetch(API + "/api/clients", { method: "POST" });

    if (!response.ok) {
        throw new Error("Could not register");
    }

    client = await response.json();
    localStorage.setItem("ipcClient", JSON.stringify(client));
}

function showClientInfo() {
    setText(document.getElementById("clientInfo"),
        client ? "You are client " + client.clientId + ". Your jobs and results are only visible to you." : "Connecting to the web API...");
}

function createJobRow(jobId) {
    const row = document.createElement("tr");
    row.id = "job-" + jobId;

    const idCell = makeElement("td", "mono");
    idCell.textContent = jobId;
    row.appendChild(idCell);

    row.appendChild(makeElement("td", ""));
    row.appendChild(makeElement("td", "mono input-cell"));

    const priorityCell = makeElement("td", "");
    priorityCell.appendChild(makeElement("span", "priority"));
    row.appendChild(priorityCell);

    const statusCell = makeElement("td", "");
    const statusWrap = makeElement("div", "status-wrap");
    statusWrap.appendChild(makeElement("span", "badge"));

    const cancelButton = makeElement("button", "cancel-button");
    cancelButton.type = "button";
    cancelButton.textContent = "Cancel";
    cancelButton.hidden = true;
    cancelButton.setAttribute("aria-label", "Cancel job " + jobId);
    cancelButton.addEventListener("click", () => cancelJob(jobId, cancelButton));
    statusWrap.appendChild(cancelButton);
    statusWrap.appendChild(makeElement("span", "retry-note"));

    statusCell.appendChild(statusWrap);
    row.appendChild(statusCell);

    row.appendChild(makeElement("td", "mono"));
    row.appendChild(makeElement("td", "mono"));

    const resultCell = makeElement("td", "result-cell");
    const resultText = makeElement("button", "result-text mono");
    resultText.type = "button";
    resultText.setAttribute("aria-expanded", "false");
    resultText.addEventListener("click", function () {
        const open = resultText.getAttribute("aria-expanded") === "true";
        resultText.setAttribute("aria-expanded", open ? "false" : "true");
    });
    resultCell.appendChild(resultText);
    row.appendChild(resultCell);

    return row;
}

function displayJobs(jobs) {
    const body = document.getElementById("job-results");
    const emptyRow = body.querySelector(".empty-row");
    const keep = {};
    let previous = emptyRow;

    emptyRow.hidden = jobs.length > 0;

    jobs.forEach(job => {
        let row = document.getElementById("job-" + job.jobId);

        if (!row) {
            row = createJobRow(job.jobId);
        }

        const cells = row.cells;
        const priority = priorityNames[job.priority] || job.priority;
        const priorityTag = cells[3].firstChild;
        const statusTag = cells[4].querySelector(".badge");
        const cancelButton = cells[4].querySelector(".cancel-button");
        const resultButton = cells[7].firstChild;

        setText(cells[1], job.jobType);
        setText(cells[2], job.input);
        cells[2].title = job.input;
        priorityTag.className = "priority priority-" + String(priority).toLowerCase();
        setText(priorityTag, priority);
        statusTag.className = "badge badge-" + job.status.toLowerCase();
        setText(statusTag, job.status);

        cancelButton.hidden = job.status !== "RUNNING";
        setText(cells[4].querySelector(".retry-note"), job.retryCount > 0 ? "retry " + job.retryCount + " of 2" : "");

        if (cancelButton.hidden) {
            cancelButton.disabled = false;
            cancelButton.textContent = "Cancel";
        }

        setText(cells[5], formatDuration(job.waitMs));
        setText(cells[6], formatDuration(job.runMs));
        setText(resultButton, job.result || "-");
        resultButton.disabled = !job.result;

        const wanted = previous.nextElementSibling;

        if (row !== wanted) {
            body.insertBefore(row, wanted);
        }

        previous = row;
        keep[row.id] = true;
    });

    Array.from(body.querySelectorAll("tr")).forEach(row => {
        if (row !== emptyRow && !keep[row.id]) {
            row.remove();
        }
    });
}

function displaySummary(jobs) {
    const count = statuses => jobs.filter(job => statuses.includes(job.status)).length;

    setText(document.getElementById("sumPending"), count(["PENDING", "WAITING"]));
    setText(document.getElementById("sumRunning"), count(["RUNNING"]));
    setText(document.getElementById("sumCompleted"), count(["COMPLETED"]));
    setText(document.getElementById("sumFailed"), count(["FAILED", "TIMEOUT", "CANCELLED"]));
}

async function loadDashboardData() {
    try {
        if (!client) {
            await registerClient();
        }

        let response = await fetch(API + "/api/client/jobs", { headers: clientHeaders() });

        if (response.status === 401) {
            await registerClient();
            response = await fetch(API + "/api/client/jobs", { headers: clientHeaders() });
        }

        if (!response.ok) {
            throw new Error("Could not load jobs");
        }

        const data = await response.json();

        showClientInfo();
        setServerStatus(data.serverRunning, data.serverRunning ? "Server online" : "Job server stopped");
        displaySummary(data.jobs);
        displayJobs(data.jobs);

        if (formMessage.textContent.startsWith("Could not reach")) {
            showMessage("", "");
        }
    }
    catch (error) {
        setServerStatus(false, "Web API offline");
    }
}

async function cancelJob(jobId, button) {
    button.disabled = true;
    button.textContent = "Cancelling...";

    try {
        const response = await fetch(API + "/api/client/jobs/" + jobId + "/cancel", {
            method: "POST",
            headers: clientHeaders()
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

showClientInfo();
loadDashboardData();
setInterval(loadDashboardData, 1000);
