#include "ib/services/DispatchAdvisor.h"
#include "ib/storage/Database.h"

#include <algorithm>
#include <queue>

namespace ib {

int DispatchAdvisor::score(int pending, int waitedMinutes, int minutesToNextDeparture) {
    int s = pending * 10 + std::min(waitedMinutes, 60);
    if (minutesToNextDeparture >= 0 && minutesToNextDeparture <= 30) s += 30 - minutesToNextDeparture;
    return s;
}

bool DispatchAdvisor::isBusAvailable(const Bus& bus) const {
    if (!bus.hasDriver() || !db_.findDriver(bus.driverId())) return false;
    bool busBusy = db_.trips.findIf([&](const Trip& t) { return t.busId() == bus.id() && t.isBusy(); }) != nullptr;
    bool driverBusy = db_.trips.findIf([&](const Trip& t) { return t.driverId() == bus.driverId() && t.isBusy(); }) != nullptr;
    return !busBusy && !driverBusy;
}

const Bus* DispatchAdvisor::bestBusFor(const Area& area, int pending, const std::set<int>& used) const {
    const Bus* best = nullptr;
    // ranking: serves the line > fits everybody > smallest fitting (or biggest when none fits)
    auto better = [&](const Bus& a, const Bus& b) {
        bool aServes = a.serves(area.id()), bServes = b.serves(area.id());
        if (aServes != bServes) return aServes;
        bool aFits = a.capacity() >= pending, bFits = b.capacity() >= pending;
        if (aFits != bFits) return aFits;
        return aFits ? a.capacity() < b.capacity() : a.capacity() > b.capacity();
    };
    for (const auto& bus : db_.buses) {
        if (used.count(bus.id()) || !isBusAvailable(bus)) continue;
        if (!best || better(bus, *best)) best = &bus;
    }
    return best;
}

std::vector<DispatchSuggestion> DispatchAdvisor::suggest(Ms now) const {
    struct Demand {
        int score;
        const Area* area;
        int pending;
        int waited;
        bool operator<(const Demand& o) const { return score < o.score; }  // max-heap
    };
    std::priority_queue<Demand> queue;
    int nowMin = timeutil::localMinutesOfDay(now);

    for (const auto& area : db_.areas) {
        int pending = 0;
        Ms oldest = now;
        for (const auto& r : db_.pending)
            if (r.areaId == area.id()) { ++pending; oldest = std::min(oldest, r.at); }
        if (pending == 0) continue;
        int waited = static_cast<int>((now - oldest) / 60000);
        std::string next = area.nextDeparture(nowMin);
        int toNext = next.empty() ? -1 : timeutil::scheduleMinutes(next) - nowMin;
        queue.push({score(pending, waited, toNext), &area, pending, waited});
    }

    std::vector<DispatchSuggestion> out;
    std::set<int> used;
    while (!queue.empty()) {
        Demand d = queue.top();
        queue.pop();
        const Bus* bus = bestBusFor(*d.area, d.pending, used);
        if (!bus) continue;
        used.insert(bus->id());

        DispatchSuggestion s;
        s.areaId = d.area->id();
        s.areaName = d.area->name();
        s.busId = bus->id();
        s.busNumber = bus->number();
        s.capacity = bus->capacity();
        s.pending = d.pending;
        s.waitedMinutes = d.waited;
        s.score = d.score;
        s.servesLine = bus->serves(d.area->id());
        s.reason = std::to_string(d.pending) + " طالب بالانتظار";
        if (d.waited > 0) s.reason += "، أقدمهم ينتظر منذ " + std::to_string(d.waited) + " دقيقة";
        s.reason += s.servesLine ? "، والباص يخدم هذا الخط" : "، (الباص من خط آخر)";
        if (bus->capacity() < d.pending) s.reason += "، ويحتاج الخط أكثر من باص";
        out.push_back(s);
    }
    return out;
}

} // namespace ib
