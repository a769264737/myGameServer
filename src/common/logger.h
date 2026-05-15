#pragma once

#include <fstream>
#include <mutex>
#include <string>

class Logger {
public:
    static Logger& Instance();

    bool Init(const std::string& file_path);
    void Info(const std::string& text);
    void Error(const std::string& text);

private:
    Logger();
    ~Logger();

    void Write(const std::string& level, const std::string& text);
    std::string NowString() const;

    std::ofstream file_;
    std::mutex mutex_;
};
