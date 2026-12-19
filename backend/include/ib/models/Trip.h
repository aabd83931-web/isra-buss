/// @file Trip.h
/// @brief A trip of one bus to one line, implemented as a finite state machine.
///
///   Assigned --start()--> EnRoute --arrive()--> Waiting --(timer)--> Departed --complete()--> Completed
///      \__________________cancel()_________________/
///
/// Every transition checks the current state and throws ConflictError when it is not allowed.
#pragma once
#include "../core/Json.h"
#include "../core/TimeUtils.h"
#include "Records.h"

#include <optional>
#include <string>
#include <vector>

namespace ib {

class Area;
class Bus;
class Driver;

enum class TripStatus { Assigned, EnRoute, Waiting, Departed, Completed, Cancelled };

std::string statusKey(TripStatus s);
TripStatus tripStatusFromString(const std::string& s);
std::string arabicName(TripStatus s);

/// Last GPS position sent by the driver's phone.
struct GeoPoint {
    double lat = 0, lng = 0;
    Ms at = 0;
};

class Trip {
public:
    Trip() = default;
    /// Creates a new trip (status Assigned). Names are copied so history stays readable
    /// even if the bus/driver/line is deleted later.
    Trip(int id, const Bus& bus, const Driver& driver, const Area& area, int waitMinutes, Ms now);

    // ---- state machine
    void start(Ms now);              ///< driver left towards the line   (Assigned -> EnRoute)
    void arrive(Ms now);             ///< driver reached the line        (EnRoute  -> Waiting)
    bool departIfDue(Ms now);        ///< waiting time ended             (Waiting  -> Departed)
    void complete(Ms now);           ///< students reached the university (Departed -> Completed)
    std::vector<StudentRequest> cancel(Ms now);  ///< returns the riders so they can be queued again

    TripStatus status() const noexcept { return status_; }
    bool isActive() const noexcept;  ///< students can still join (Assigned / EnRoute / Waiting)
    bool isBusy() const noexcept;    ///< bus is still occupied (active or Departed)
    bool isFinished() const noexcept { return !isBusy(); }

    // ---- timers
    Ms etaRemainingMs(Ms now) const noexcept;
    Ms waitRemainingMs(Ms now) const noexcept;
    Ms departureTime() const noexcept { return arrivedAt_ + static_cast<Ms>(waitMinutes_) * 60000; }

    // ---- riders
    bool hasSeat() const noexcept { return static_cast<int>(riders_.size()) < capacity_; }
    int freeSeats() const noexcept { return capacity_ - static_cast<int>(riders_.size()); }
    bool addRider(const StudentRequest& r);
    bool removeRider(const std::string& device);
    bool hasRider(const std::string& device) const;
    const std::vector<StudentRequest>& riders() const noexcept { return riders_; }

    // ---- GPS
    void updateLocation(double lat, double lng, Ms now);
    const std::optional<GeoPoint>& location() const noexcept { return location_; }

    // ---- getters
    int id() const noexcept { return id_; }
    int busId() const noexcept { return busId_; }
    int driverId() const noexcept { return driverId_; }
    int areaId() const noexcept { return areaId_; }
    int capacity() const noexcept { return capacity_; }
    const std::string& busNumber() const noexcept { return busNumber_; }
    const std::string& areaName() const noexcept { return areaName_; }
    const std::string& driverName() const noexcept { return driverName_; }
    Ms createdAt() const noexcept { return createdAt_; }
    Ms startedAt() const noexcept { return startedAt_; }
    Ms arrivedAt() const noexcept { return arrivedAt_; }
    Ms departedAt() const noexcept { return departedAt_; }
    Ms completedAt() const noexcept { return completedAt_; }
    int etaMinutes() const noexcept { return etaMinutes_; }
    int waitMinutes() const noexcept { return waitMinutes_; }

    /// Full JSON used for storage.
    json toJson() const;
    static Trip fromJson(const json& j);
    /// JSON for the web pages (adds remaining seconds, rider count, ...). No device ids.
    json view(Ms now) const;

private:
    void require(TripStatus expected, const char* message) const;

    int id_ = 0, busId_ = 0, driverId_ = 0, areaId_ = 0;
    std::string busNumber_, busLine_, driverName_, driverPhone_, areaName_;
    int capacity_ = 40;
    TripStatus status_ = TripStatus::Assigned;
    Ms createdAt_ = 0, startedAt_ = 0, arrivedAt_ = 0, departedAt_ = 0, completedAt_ = 0;
    int etaMinutes_ = 15;
    int waitMinutes_ = 10;
    std::vector<StudentRequest> riders_;
    std::optional<GeoPoint> location_;
};

} // namespace ib
