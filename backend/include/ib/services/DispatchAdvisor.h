/// @file DispatchAdvisor.h
/// @brief Suggests which bus to send to which line.
///
/// Algorithm:
///  1. Every line with waiting students gets a priority score
///     (number of students, how long the oldest one waited, closeness of the next scheduled time).
///  2. Lines are taken from a std::priority_queue, highest score first.
///  3. For each line we pick the best free bus ("best fit"): a bus that serves the line,
///     with a driver who is free, and the smallest capacity that still fits all students.
///     If no bus is big enough we take the biggest one.
#pragma once
#include "../core/TimeUtils.h"

#include <set>
#include <string>
#include <vector>

namespace ib {

class Area;
class Bus;
class Database;

struct DispatchSuggestion {
    int areaId = 0;
    std::string areaName;
    int busId = 0;
    std::string busNumber;
    int capacity = 0;
    int pending = 0;
    int waitedMinutes = 0;
    int score = 0;
    bool servesLine = false;
    std::string reason;
};

class DispatchAdvisor {
public:
    explicit DispatchAdvisor(const Database& db) : db_(db) {}

    std::vector<DispatchSuggestion> suggest(Ms now) const;

    /// Priority of a line (bigger = more urgent).
    static int score(int pending, int waitedMinutes, int minutesToNextDeparture);

    /// Best free bus for `pending` students on `area`, skipping buses in `used`. nullptr if none.
    const Bus* bestBusFor(const Area& area, int pending, const std::set<int>& used) const;

    /// A bus is available when it has no running trip and its driver is free.
    bool isBusAvailable(const Bus& bus) const;

private:
    const Database& db_;
};

} // namespace ib
