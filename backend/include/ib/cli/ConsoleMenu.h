/// @file ConsoleMenu.h
/// @brief Text menu in the server window (runs while the web server is running).
#pragma once
#include <functional>
#include <iosfwd>

namespace ib {

class Database;
class ReportService;
class TransportService;

class ConsoleMenu {
public:
    ConsoleMenu(Database& db, TransportService& transport, ReportService& reports, int port,
                std::function<void()> onExit)
        : db_(db), transport_(transport), reports_(reports), port_(port), onExit_(std::move(onExit)) {}

    /// Reads commands until "0" or end of input.
    void run(std::istream& in, std::ostream& out);

private:
    void printMenu(std::ostream& out) const;
    void summary(std::ostream& out) const;
    void pendingByLine(std::ostream& out) const;
    void activeTrips(std::ostream& out) const;
    void buses(std::ostream& out) const;
    void activity(std::ostream& out) const;
    void todayReport(std::ostream& out) const;
    void saveNow(std::ostream& out) const;

    Database& db_;
    TransportService& transport_;
    ReportService& reports_;
    int port_;
    std::function<void()> onExit_;
};

} // namespace ib
