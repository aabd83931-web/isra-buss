#include "ib/cli/ConsoleMenu.h"
#include "ib/services/ReportService.h"
#include "ib/services/TransportService.h"
#include "ib/storage/Database.h"

#include <iomanip>
#include <iostream>
#include <string>

namespace ib {

void ConsoleMenu::printMenu(std::ostream& out) const {
    out << "\n========== Israa Bus - Console ==========\n"
        << "  1) Summary\n"
        << "  2) Waiting students per line\n"
        << "  3) Running trips\n"
        << "  4) Buses\n"
        << "  5) Activity log (last 15)\n"
        << "  6) Today's report\n"
        << "  7) Save data now\n"
        << "  0) Stop the server\n"
        << "=========================================\n"
        << "Web: http://localhost:" << port_ << "/   choose> " << std::flush;
}

void ConsoleMenu::summary(std::ostream& out) const {
    auto lock = db_.readLock();
    size_t running = db_.trips.countIf([](const Trip& t) { return t.isBusy(); });
    size_t drivers = db_.users.countIf([](const std::unique_ptr<User>& u) { return u->role() == Role::Driver; });
    out << "\nLines: " << db_.areas.size() << " | Buses: " << db_.buses.size() << " | Drivers: " << drivers
        << "\nWaiting students: " << db_.pending.size() << " | Running trips: " << running
        << " | Wait time: " << db_.settings.waitMinutes << " min\n";
}

void ConsoleMenu::pendingByLine(std::ostream& out) const {
    auto lock = db_.readLock();
    out << "\n";
    bool any = false;
    for (const auto& a : db_.areas) {
        int n = transport_.pendingCount(a.id());
        if (n == 0) continue;
        any = true;
        out << "  " << std::setw(4) << n << "  students  - " << a.name() << "\n";
    }
    if (!any) out << "  No students are waiting.\n";
}

void ConsoleMenu::activeTrips(std::ostream& out) const {
    auto lock = db_.readLock();
    Ms now = timeutil::nowMs();
    out << "\n";
    bool any = false;
    for (const auto& t : db_.trips) {
        if (!t.isBusy()) continue;
        any = true;
        out << "  #" << t.id() << "  bus " << t.busNumber() << "  [" << statusKey(t.status()) << "]  "
            << t.riders().size() << "/" << t.capacity() << "  " << t.areaName();
        if (t.status() == TripStatus::EnRoute) out << "  (arrives in " << t.etaRemainingMs(now) / 60000 << " min)";
        if (t.status() == TripStatus::Waiting) out << "  (leaves in " << t.waitRemainingMs(now) / 1000 << " s)";
        out << "\n";
    }
    if (!any) out << "  No running trips.\n";
}

void ConsoleMenu::buses(std::ostream& out) const {
    auto lock = db_.readLock();
    out << "\n";
    for (const auto& b : db_.buses) {
        const Driver* d = db_.findDriver(b.driverId());
        out << "  bus " << std::setw(5) << std::left << b.number() << std::right << " seats " << std::setw(3)
            << b.capacity() << "  " << (transport_.busyTripOfBus(b.id()) ? "BUSY " : "free ") << " driver: "
            << (d ? d->name() : "-") << "\n";
    }
}

void ConsoleMenu::activity(std::ostream& out) const {
    auto lock = db_.readLock();
    out << "\n";
    int n = 0;
    for (const auto& e : db_.activity) {
        if (n++ >= 15) break;
        out << "  " << timeutil::formatLocal(e.at) << "  " << e.actor << ": " << e.text << "\n";
    }
}

void ConsoleMenu::todayReport(std::ostream& out) const {
    auto lock = db_.readLock();
    auto [from, to] = ReportService::rangeFor("today", timeutil::nowMs());
    json r = reports_.report(from, to);
    const auto& t = r["totals"];
    out << "\nToday: requests " << t["requests"].get<int>() << ", trips " << t["trips"].get<int>()
        << ", students " << t["students"].get<int>() << ", avg wait " << t["avgWaitMinutes"].get<double>() << " min\n";
}

void ConsoleMenu::saveNow(std::ostream& out) const {
    auto lock = db_.writeLock();
    db_.save();
    out << "\nSaved to " << db_.file().string() << "\n";
}

void ConsoleMenu::run(std::istream& in, std::ostream& out) {
    std::string line;
    while (true) {
        printMenu(out);
        if (!std::getline(in, line)) return;  // no console (e.g. running as a service)
        if (line == "1") summary(out);
        else if (line == "2") pendingByLine(out);
        else if (line == "3") activeTrips(out);
        else if (line == "4") buses(out);
        else if (line == "5") activity(out);
        else if (line == "6") todayReport(out);
        else if (line == "7") saveNow(out);
        else if (line == "0") { out << "Stopping...\n"; onExit_(); return; }
        else if (!line.empty()) out << "Unknown option\n";
    }
}

} // namespace ib
