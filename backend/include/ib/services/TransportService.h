/// @file TransportService.h
/// @brief The business logic: student requests, dispatching buses, trips, lines, buses, drivers.
///
/// The service never locks by itself: the API layer holds the database lock (read for queries,
/// write for changes) while calling it, and saves the database after every change.
#pragma once
#include "../core/Json.h"
#include "../core/TimeUtils.h"

#include <string>

namespace ib {

class Area;
class Bus;
class Database;
class Driver;
class RateLimiter;
class Trip;
class User;

class TransportService {
public:
    TransportService(Database& db, RateLimiter& studentLimiter) : db_(db), limiter_(studentLimiter) {}

    // ---------------- student (no login)
    json listAreas(Ms now) const;
    json studentStatus(const std::string& device, int areaId, Ms now) const;
    /// the ONE button. `clientKey` (IP address) is used by the rate limiter.
    json requestBus(const std::string& device, int areaId, const std::string& clientKey, Ms now);
    json cancelRequest(const std::string& device, int areaId, Ms now);
    static bool validDevice(const std::string& device);

    // ---------------- transport manager
    json overview(Ms now) const;
    Trip& dispatch(int areaId, int busId, const User& actor, Ms now);
    void cancelTrip(int tripId, const User& actor, Ms now);
    void finishTrip(int tripId, const User& actor, Ms now);

    Area& addArea(const json& body, const User& actor);
    Area& updateArea(int id, const json& body, const User& actor);
    void deleteArea(int id, const User& actor);

    Bus& addBus(const json& body, const User& actor);
    Bus& updateBus(int id, const json& body, const User& actor);
    void deleteBus(int id, const User& actor);

    Driver& addDriver(const json& body, const User& actor);
    Driver& updateDriver(int id, const json& body, const User& actor);
    void deleteDriver(int id, const User& actor);

    void updateSettings(const json& body, const User& actor);
    void changePassword(User& user, const std::string& current, const std::string& next);
    json activity(size_t limit) const;
    json liveMap(Ms now) const;   ///< active buses with GPS positions

    // ---------------- driver
    json driverDashboard(const Driver& driver, Ms now) const;
    Trip& driverAction(const Driver& driver, int tripId, const std::string& action, Ms now);
    void updateLocation(const Driver& driver, int tripId, double lat, double lng, Ms now);

    // ---------------- background
    /// Called every second by the Scheduler thread: departs buses whose waiting time ended.
    bool tick(Ms now);

    // ---------------- queries
    int pendingCount(int areaId) const;
    const Trip* busyTripOfBus(int busId) const;
    bool isDriverBusy(int driverId) const;

private:
    json busJson(const Bus& bus) const;
    void readBus(const json& body, Bus& bus) const;
    Trip* activeTripWithSeat(int areaId);
    const Trip* tripOfDevice(const std::string& device, Ms now) const;

    Database& db_;
    RateLimiter& limiter_;
};

} // namespace ib
