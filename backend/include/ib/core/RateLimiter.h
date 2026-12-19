/// @file RateLimiter.h
/// @brief Sliding-window rate limiter: at most N hits per key inside a time window.
///
/// Used to protect the student "I need a bus" button from spam (per IP address).
#pragma once
#include "TimeUtils.h"

#include <deque>
#include <mutex>
#include <string>
#include <unordered_map>

namespace ib {

class RateLimiter {
public:
    RateLimiter(size_t maxHits, Ms windowMs) : maxHits_(maxHits), windowMs_(windowMs) {}

    /// Records a hit for `key` and returns false when the limit is exceeded.
    bool allow(const std::string& key, Ms now);

    /// Forgets keys that have no hits inside the window (keeps memory small).
    void cleanup(Ms now);

    size_t trackedKeys() const;

private:
    size_t maxHits_;
    Ms windowMs_;
    mutable std::mutex mutex_;
    std::unordered_map<std::string, std::deque<Ms>> hits_;
};

} // namespace ib
