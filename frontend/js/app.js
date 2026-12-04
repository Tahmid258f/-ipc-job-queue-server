const jobTypes = {
    1: { name: "Factorial", hint: "A whole number from 0 to 20", example: "5", max: 20 },
    2: { name: "Prime Check", hint: "A whole number 0 or greater", example: "97" },
    3: { name: "Summation", hint: "Adds 1 to N. A whole number 0 or greater", example: "100" },
    4: { name: "Sorting", hint: "Whole numbers separated by spaces", example: "9 3 7 1" },
    5: { name: "Fibonacci", hint: "Number of terms, from 0 to 44", example: "10", max: 44, unit: " terms" },
    6: { name: "Sleep", hint: "Seconds to wait, from 1 to 60. Jobs longer than 10 seconds time out", example: "3", min: 1, max: 60, unit: " seconds" }
};

const SORTING = 4;
const MAX_NUMBER = 2147483647;

const jobForm = document.getElementById("jobForm");
const jobTypeSelect = document.getElementById("jobType");
const jobValueInput = document.getElementById("jobValue");
const submitButton = document.getElementById("submitJob");
const jobError = document.getElementById("jobError");
const formMessage = document.getElementById("formMessage");

function showHint() {
    const type = jobTypes[jobTypeSelect.value];

    document.getElementById("jobHint").textContent = type.hint;
    jobValueInput.placeholder = "e.g. " + type.example;
    jobValueInput.inputMode = Number(jobTypeSelect.value) === SORTING ? "text" : "numeric";
}

function showFieldError(message) {
    jobError.textContent = message;
    jobValueInput.setAttribute("aria-invalid", message === "" ? "false" : "true");
}

function showMessage(message, kind) {
    formMessage.textContent = message;
    formMessage.className = "form-message " + kind;
}

function checkInput(jobType, text) {
    if (text === "") {
        return jobType === SORTING ? "Enter numbers to sort, for example 9 3 7 1" : "Enter a number";
    }

    if (jobType === SORTING) {
        const parts = text.split(/\s+/);

        for (const part of parts) {
            if (!/^-?\d+$/.test(part) || Math.abs(Number(part)) > MAX_NUMBER) {
                return "Sorting needs whole numbers separated by spaces";
            }
        }

        if (text.length > 255) {
            return "Too many numbers. Keep the list under 255 characters";
        }

        return "";
    }

    if (!/^\d+$/.test(text) || Number(text) > MAX_NUMBER) {
        return "Enter a whole number 0 or greater";
    }

    const type = jobTypes[jobType];
    const min = type.min || 0;

    if (type.max !== undefined && (Number(text) > type.max || Number(text) < min)) {
        return type.name + " accepts " + min + " to " + type.max + (type.unit || "");
    }

    return "";
}

jobTypeSelect.addEventListener("change", function () {
    showHint();
    showFieldError("");
});

jobValueInput.addEventListener("input", function () {
    if (jobError.textContent !== "") {
        showFieldError("");
    }
});

jobForm.addEventListener("submit", async function (event) {
    event.preventDefault();

    const jobType = Number(jobTypeSelect.value);
    const text = jobValueInput.value.trim();
    const problem = checkInput(jobType, text);

    showMessage("", "");

    if (problem !== "") {
        showFieldError(problem);
        jobValueInput.focus();
        return;
    }

    showFieldError("");

    const jobData = {
        jobType: jobType,
        priority: Number(document.getElementById("priority").value)
    };

    if (jobType === SORTING) {
        jobData.inputData = text.split(/\s+/).join(" ");
    } else {
        jobData.value = Number(text);
    }

    submitButton.disabled = true;
    submitButton.textContent = "Sending...";

    try {
        const response = await fetch("http://localhost:18080/api/jobs", {
            method: "POST",
            headers: {
                "Content-Type": "application/json"
            },
            body: JSON.stringify(jobData)
        });

        const result = await response.json();

        if (response.status === 400) {
            showFieldError(result.message);
            jobValueInput.focus();
        }
        else if (!response.ok) {
            showMessage(result.message, "error");
        }
        else {
            jobValueInput.value = "";
            showMessage("Job " + result.jobId + " sent to the queue.", "success");
            loadDashboardData();
        }
    }
    catch (error) {
        showMessage("Could not reach the web API on port 18080. Start ./bin/web_api and try again.", "error");
    }

    submitButton.disabled = false;
    submitButton.textContent = "Submit Job";
});

showHint();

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

            if (text.includes("failed") || text.includes("crashed") || text.includes("terminated") || text.includes("Timed out")) {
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
