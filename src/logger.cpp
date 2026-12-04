#include <string>
#include <ctime>
#include <cerrno>
#include <cstdio>
#include <fcntl.h>
#include <unistd.h>
#include <sys/stat.h>

#include "logger.hpp"

using namespace std;

bool createLogFolder()
{
    if (mkdir(LOG_FOLDER, 0755) == -1 && errno != EEXIST)
    {
        perror("Log folder creation failed");
        return false;
    }

    return true;
}

void writeLog(const string &message)
{
    time_t now = time(nullptr);
    struct tm localTime;
    localtime_r(&now, &localTime);

    char timeText[32];
    strftime(timeText, sizeof(timeText), "%Y-%m-%d %H:%M:%S", &localTime);

    string line = "[" + string(timeText) + "] [PID " + to_string(getpid()) + "] " + message + "\n";

    int fd = open(LOG_FILE, O_WRONLY | O_CREAT | O_APPEND, 0644);

    if (fd == -1)
    {
        return;
    }

    if (write(fd, line.c_str(), line.size()) == -1)
    {
        perror("Log write failed");
    }

    close(fd);
}
