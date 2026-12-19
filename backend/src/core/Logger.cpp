#include "ib/core/Logger.h"
#include "ib/core/TimeUtils.h"

#include <iostream>

namespace ib {

Logger& Logger::instance() {
    static Logger logger;  // created once, thread-safe since C++11
    return logger;
}

void Logger::open(const std::filesystem::path& file) {
    std::lock_guard<std::mutex> lock(mutex_);
    std::error_code ec;
    std::filesystem::create_directories(file.parent_path(), ec);
    file_.open(file, std::ios::app);
}

const char* Logger::levelName(LogLevel level) {
    switch (level) {
        case LogLevel::Debug: return "DEBUG";
        case LogLevel::Info:  return "INFO ";
        case LogLevel::Warn:  return "WARN ";
        case LogLevel::Error: return "ERROR";
    }
    return "?";
}

void Logger::write(LogLevel level, const std::string& message) {
    std::string line = "[" + timeutil::formatLocal(timeutil::nowMs()) + "] " + levelName(level) + " " + message;
    std::lock_guard<std::mutex> lock(mutex_);
    if (file_.is_open()) file_ << line << '\n' << std::flush;
    if (console_ && level != LogLevel::Debug) (level >= LogLevel::Warn ? std::cerr : std::cout) << line << std::endl;
}

} // namespace ib
