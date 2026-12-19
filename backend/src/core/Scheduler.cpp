#include "ib/core/Scheduler.h"
#include "ib/core/Logger.h"

namespace ib {

Scheduler::Scheduler(std::chrono::milliseconds interval, std::function<void()> task)
    : interval_(interval), task_(std::move(task)) {}

Scheduler::~Scheduler() { stop(); }

void Scheduler::start() {
    if (thread_.joinable()) return;
    stopRequested_ = false;
    thread_ = std::thread(&Scheduler::loop, this);
}

void Scheduler::stop() {
    {
        std::lock_guard<std::mutex> lock(mutex_);
        stopRequested_ = true;
    }
    cv_.notify_all();
    if (thread_.joinable()) thread_.join();
}

void Scheduler::loop() {
    std::unique_lock<std::mutex> lock(mutex_);
    while (!stopRequested_) {
        // sleeps for `interval_` but wakes up immediately when stop() is called
        if (cv_.wait_for(lock, interval_, [this] { return stopRequested_; })) break;
        lock.unlock();
        try {
            task_();
        } catch (const std::exception& e) {
            Logger::instance().error("scheduler task failed: ", e.what());
        }
        lock.lock();
    }
}

} // namespace ib
