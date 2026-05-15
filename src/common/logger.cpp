#include "common/logger.h"

#include <ctime>
#include <iostream>
#include <sstream>

Logger::Logger() {}

Logger::~Logger() {
    if (file_.is_open()) {
        file_.close();
    }
}

Logger& Logger::Instance() {
    static Logger logger;
    return logger;
}

bool Logger::Init(const std::string& file_path) {
    std::lock_guard<std::mutex> lock(mutex_);
    file_.open(file_path.c_str(), std::ios::out | std::ios::app);
    return file_.is_open();
}

void Logger::Info(const std::string& text) {
    Write("INFO", text);
}

void Logger::Error(const std::string& text) {
    Write("ERROR", text);
}

void Logger::Write(const std::string& level, const std::string& text) {
    std::lock_guard<std::mutex> lock(mutex_);
    const std::string line = "[" + NowString() + "][" + level + "] " + text;
    if (file_.is_open()) {
        file_ << line << std::endl;
    }
    std::cout << line << std::endl;
}

std::string Logger::NowString() const {
    std::time_t now = std::time(NULL);
    std::tm tm_now;
#ifdef _WIN32
    localtime_s(&tm_now, &now);
#else
    localtime_r(&now, &tm_now);
#endif
    std::ostringstream os;
    os << (tm_now.tm_year + 1900) << "-"
       << (tm_now.tm_mon + 1) << "-"
       << tm_now.tm_mday << " "
       << tm_now.tm_hour << ":"
       << tm_now.tm_min << ":"
       << tm_now.tm_sec;
    return os.str();
}
