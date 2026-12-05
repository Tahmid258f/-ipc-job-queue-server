const API = "http://localhost:18080";
const priorityNames = { 1: "High", 2: "Normal", 3: "Low" };

function makeElement(tag, className) {
    const element = document.createElement(tag);
    element.className = className;
    return element;
}

function setText(element, text) {
    if (element.textContent !== String(text)) {
        element.textContent = text;
    }
}

function formatDuration(ms) {
    if (ms === null || ms === undefined) {
        return "-";
    }

    if (ms < 1000) {
        return Math.round(ms) + " ms";
    }

    if (ms < 60000) {
        return (ms / 1000).toFixed(1) + " s";
    }

    return Math.floor(ms / 60000) + " min " + Math.floor(ms % 60000 / 1000) + " s";
}

function setServerStatus(online, text) {
    const status = document.getElementById("serverStatus");

    status.className = "status " + (online ? "online" : "offline");
    setText(status, text || (online ? "Server online" : "Server offline"));
}
