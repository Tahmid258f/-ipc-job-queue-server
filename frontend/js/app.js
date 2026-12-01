document.getElementById("submitJob").addEventListener("click", function () {

    const jobName = document.getElementById("jobName").value;
    const jobType = document.getElementById("jobType").value;
    const priority = document.getElementById("priority").value;

    if (jobName.trim() === "") {
        alert("Please enter a job name!");
        return;
    }

    alert("Job submitted successfully! (Frontend Demo)");

});