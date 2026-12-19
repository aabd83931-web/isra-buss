/// @file Scheduler.h
/// @brief Runs a task periodically on a background thread (RAII: stops in the destructor).
///
/// Used to depart buses automatically when the 10-minute waiting countdown ends.
#pragma once
#include <chrono>
#include <condition_variable>
#include <functional>
#include <mutex>
#include <thread>

namespace ib {

class Scheduler {
public:
    Scheduler(std::chrono::milliseconds interval, std::function<void()> task);
    ~Scheduler();

    Scheduler(const Scheduler&) = delete;
    Scheduler& operator=(const Scheduler&) = delete;

    void start();
    void stop();
    bool running() const noexcept { return thread_.joinable(); }

private:
    void loop();

    std::chrono::milliseconds interval_;
    std::function<void()> task_;
    std::thread thread_;
    std::mutex mutex_;
    std::condition_variable cv_;
    bool stopRequested_ = false;
};

} // namespace ib
