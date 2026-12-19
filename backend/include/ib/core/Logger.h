/// @file Logger.h
/// @brief Thread-safe logger (Singleton) that writes to the console and to a log file.
#pragma once
#include <filesystem>
#include <fstream>
#include <mutex>
#include <sstream>
#include <string>

namespace ib {

enum class LogLevel { Debug, Info, Warn, Error };

/// Singleton logger. Usage: `Logger::instance().info("bus ", number, " dispatched");`
class Logger {
public:
    static Logger& instance();

    Logger(const Logger&) = delete;             // a singleton cannot be copied
    Logger& operator=(const Logger&) = delete;

    /// Opens (or creates) the log file. Safe to call once at start-up.
    void open(const std::filesystem::path& file);
    void setConsole(bool enabled) { console_ = enabled; }

    void write(LogLevel level, const std::string& message);

    /// Variadic templates + fold expression: build the message from any printable values.
    template <typename... Args> void debug(Args&&... a) { write(LogLevel::Debug, concat(std::forward<Args>(a)...)); }
    template <typename... Args> void info(Args&&... a)  { write(LogLevel::Info,  concat(std::forward<Args>(a)...)); }
    template <typename... Args> void warn(Args&&... a)  { write(LogLevel::Warn,  concat(std::forward<Args>(a)...)); }
    template <typename... Args> void error(Args&&... a) { write(LogLevel::Error, concat(std::forward<Args>(a)...)); }

private:
    Logger() = default;
    template <typename... Args> static std::string concat(Args&&... a) {
        std::ostringstream os;
        (os << ... << a);
        return os.str();
    }
    static const char* levelName(LogLevel level);

    std::mutex mutex_;
    std::ofstream file_;
    bool console_ = true;
};

} // namespace ib
