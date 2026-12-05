#include <iostream>
#include <cstring>
#include <string>
#include <unistd.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <sstream>
#include <map>
#include <cstdlib>
#include <cerrno>
#include <climits>

#include "job.hpp"
#include "job_manager.hpp"
#include "client_ipc.hpp"

using namespace std;

// Extract HTTP request body
string getRequestBody(const string &request)
{
    size_t bodyPosition = request.find("\r\n\r\n");

    if (bodyPosition == string::npos)
    {
        return "";
    }

    return request.substr(bodyPosition + 4);
}
// Decode URL-encoded form values
string urlDecode(const string &value)
{
    string result;

    for (size_t i = 0; i < value.length(); i++)
    {
        if (value[i] == '+')
        {
            result += ' ';
        }
        else if (value[i] == '%' && i + 2 < value.length())
        {
            string hexValue = value.substr(i + 1, 2);

            try
            {
                result += static_cast<char>(
                    stoi(hexValue, nullptr, 16));
                i += 2;
            }
            catch (...)
            {
                return "";
            }
        }
        else
        {
            result += value[i];
        }
    }

    return result;
}
// Parse URL-encoded form data
map<string, string> parseFormData(const string &body)
{
    map<string, string> formData;

    stringstream ss(body);
    string pair;

    while (getline(ss, pair, '&'))
    {
        size_t equalPosition = pair.find('=');

        if (equalPosition == string::npos)
        {
            continue;
        }

        string key = urlDecode(pair.substr(0, equalPosition));
        string value = urlDecode(pair.substr(equalPosition + 1));

        formData[key] = value;
    }

    return formData;
}

// Convert string to a valid non-negative integer
bool parseInteger(const string &value, int &number)
{
    if (value.empty())
    {
        return false;
    }

    char *end;

    errno = 0;

    long parsedValue = strtol(value.c_str(), &end, 10);

    if (errno == ERANGE ||
        end == value.c_str() ||
        *end != '\0' ||
        parsedValue < 0 ||
        parsedValue > INT_MAX)
    {
        return false;
    }

    number = static_cast<int>(parsedValue);

    return true;
}

// Create a Job from HTTP form data
bool buildJob(
    const map<string, string> &formData,
    Job &job)
{
    if (formData.count("jobType") == 0 ||
        formData.count("priority") == 0 ||
        formData.count("input") == 0)
    {
        return false;
    }

    int type;
    int priority;

    if (!parseInteger(formData.at("jobType"), type) ||
        !parseInteger(formData.at("priority"), priority))
    {
        return false;
    }

    if (type < FACTORIAL || type > COUNT ||
        priority < HIGH || priority > LOW)
    {
        return false;
    }

    int inputNumber = 0;

    const string &input = formData.at("input");

    if (hasTextInput(type))
    {
        if (input.empty() ||
            input.length() >= sizeof(job.inputData))
        {
            return false;
        }
    }
    else
    {
        if (!parseInteger(input, inputNumber))
        {
            return false;
        }
    }

    job = createJob(
        getpid(),
        static_cast<JobType>(type),
        static_cast<JobPriority>(priority),
        inputNumber);

    if (hasTextInput(type))
    {
        strncpy(
            job.inputData,
            input.c_str(),
            sizeof(job.inputData) - 1);
    }

    return validateJob(job);
}

int main()
{
    // Connect to the existing System V message queue
    int queueId = connectToMessageQueue();

    if (queueId == -1)
    {
        cerr << "Could not connect to the Job Server."
             << endl;
        return 1;
    }
    // Create a TCP socket
    int serverSocket = socket(AF_INET, SOCK_STREAM, 0);

    if (serverSocket == -1)
    {
        perror("Socket creation failed");
        return 1;
    }

    int reuse = 1;
    setsockopt(serverSocket, SOL_SOCKET, SO_REUSEADDR, &reuse, sizeof(reuse));

    // Configure server address
    sockaddr_in serverAddress{};

    serverAddress.sin_family = AF_INET;
    serverAddress.sin_port = htons(8080);
    serverAddress.sin_addr.s_addr = htonl(INADDR_LOOPBACK);

    // Bind socket to localhost
    if (::bind(serverSocket,
             (struct sockaddr *)&serverAddress,
             sizeof(serverAddress)) == -1)
    {
        perror("Bind failed");
        close(serverSocket);
        return 1;
    }

    // Start listening
    if (listen(serverSocket, 5) == -1)
    {
        perror("Listen failed");
        close(serverSocket);
        return 1;
    }

    cout << "HTTP API Server started." << endl;
    cout << "Listening on http://127.0.0.1:8080" << endl;

    // Accept client requests
    while (true)
    {
        sockaddr_in clientAddress{};
        socklen_t clientLength = sizeof(clientAddress);

        int clientSocket = accept(
            serverSocket,
            (struct sockaddr *)&clientAddress,
            &clientLength);

        if (clientSocket == -1)
        {
            perror("Accept failed");
            continue;
        }

        // Read HTTP request
        char buffer[4096];

        ssize_t bytesRead = recv(
            clientSocket,
            buffer,
            sizeof(buffer) - 1,
            0);

        if (bytesRead <= 0)
        {
            close(clientSocket);
            continue;
        }

        buffer[bytesRead] = '\0';

        string request(buffer);
        string body = getRequestBody(request);

        cout << "Request Body: " << body << endl;
        map<string, string> formData = parseFormData(body);

        cout << "Job Type: " << formData["jobType"] << endl;
        cout << "Priority: " << formData["priority"] << endl;
        cout << "Input: " << formData["input"] << endl;
        // Create and validate the job
        Job job{};

        cout << "\n----- Incoming HTTP Request -----"
             << endl;

        cout << request << endl;

        cout << "---------------------------------"
             << endl;

        // Prepare HTTP response
        string responseBody;
        string statusLine;

        if (formData.count("jobType") == 0 ||
            formData.count("priority") == 0 ||
            formData.count("input") == 0)
        {
            statusLine = "HTTP/1.1 400 Bad Request";
            responseBody = "Missing required job information.";
        }
        else
        {

            if (!buildJob(formData, job))
            {
                statusLine = "HTTP/1.1 400 Bad Request";
                responseBody = "Invalid job information.";
            }
            else if ((queueId = connectToMessageQueue()) != -1 &&
                     submitJob(queueId, job))
            {
                statusLine = "HTTP/1.1 200 OK";
                responseBody =
                    "Job submitted successfully! Job ID: " +
                    to_string(job.jobId);
            }
            else
            {
                statusLine = "HTTP/1.1 503 Service Unavailable";
                responseBody = "Job submission failed.";
            }
        }

        string response =
            statusLine + "\r\n" +
            "Content-Type: text/plain\r\n" +
            "Access-Control-Allow-Origin: *\r\n" +
            "Content-Length: " + to_string(responseBody.length()) + "\r\n" +
            "Connection: close\r\n" +
            "\r\n" +
            responseBody;

        send(clientSocket, response.c_str(), response.length(), 0);

        close(clientSocket);
    }

    close(serverSocket);

    return 0;
}