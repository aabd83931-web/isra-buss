#include "ib/core/RateLimiter.h"

namespace ib {

bool RateLimiter::allow(const std::string& key, Ms now) {
    std::lock_guard<std::mutex> lock(mutex_);
    auto& q = hits_[key];
    while (!q.empty() && now - q.front() >= windowMs_) q.pop_front();
    if (q.size() >= maxHits_) return false;
    q.push_back(now);
    return true;
}

void RateLimiter::cleanup(Ms now) {
    std::lock_guard<std::mutex> lock(mutex_);
    for (auto it = hits_.begin(); it != hits_.end();) {
        auto& q = it->second;
        while (!q.empty() && now - q.front() >= windowMs_) q.pop_front();
        it = q.empty() ? hits_.erase(it) : std::next(it);
    }
}

size_t RateLimiter::trackedKeys() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return hits_.size();
}

} // namespace ib
