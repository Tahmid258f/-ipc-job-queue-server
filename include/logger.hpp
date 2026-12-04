#ifndef LOGGER_HPP
#define LOGGER_HPP

#include <string>

#define LOG_FOLDER "logs"
#define LOG_FILE "logs/server.log"

bool createLogFolder();
void writeLog(const std::string &message);

#endif
