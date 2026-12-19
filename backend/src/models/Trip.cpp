#include "ib/models/Trip.h"
#include "ib/core/Errors.h"
#include "ib/models/Area.h"
#include "ib/models/Bus.h"
#include "ib/models/User.h"

#include <algorithm>

namespace ib {

std::string statusKey(TripStatus s) {
    switch (s) {
        case TripStatus::Assigned:  return "assigned";
        case TripStatus::EnRoute:   return "enroute";
        case TripStatus::Waiting:   return "waiting";
        case TripStatus::Departed:  return "departed";
        case TripStatus::Completed: return "completed";
        case TripStatus::Cancelled: return "cancelled";
    }
    return "assigned";
}

TripStatus tripStatusFromString(const std::string& s) {
    if (s == "enroute") return TripStatus::EnRoute;
    if (s == "waiting") return TripStatus::Waiting;
    if (s == "departed") return TripStatus::Departed;
    if (s == "completed") return TripStatus::Completed;
    if (s == "cancelled") return TripStatus::Cancelled;
    return TripStatus::Assigned;
}

std::string arabicName(TripStatus s) {
    switch (s) {
        case TripStatus::Assigned:  return "تم تخصيص الباص";
        case TripStatus::EnRoute:   return "في الطريق";
        case TripStatus::Waiting:   return "وصل وينتظر";
        case TripStatus::Departed:  return "انطلق للجامعة";
        case TripStatus::Completed: return "مكتملة";
        case TripStatus::Cancelled: return "ملغاة";
    }
    return "";
}

Trip::Trip(int id, const Bus& bus, const Driver& driver, const Area& area, int waitMinutes, Ms now)
    : id_(id), busId_(bus.id()), driverId_(driver.id()), areaId_(area.id()),
      busNumber_(bus.number()), busLine_(bus.line()), driverName_(driver.name()), driverPhone_(driver.phone()),
      areaName_(area.name()), capacity_(bus.capacity()), status_(TripStatus::Assigned), createdAt_(now),
      etaMinutes_(area.etaMinutes()), waitMinutes_(waitMinutes) {}

void Trip::require(TripStatus expected, const char* message) const {
    if (status_ != expected) throw ConflictError(message);
}

void Trip::start(Ms now) {
    require(TripStatus::Assigned, "الرحلة بدأت مسبقاً أو تم إلغاؤها");
    status_ = TripStatus::EnRoute;
    startedAt_ = now;
}

void Trip::arrive(Ms now) {
    require(TripStatus::EnRoute, "يجب الضغط على «انطلقت» قبل «وصلت»");
    status_ = TripStatus::Waiting;
    arrivedAt_ = now;
}

bool Trip::departIfDue(Ms now) {
    if (status_ != TripStatus::Waiting || now < departureTime()) return false;
    status_ = TripStatus::Departed;
    departedAt_ = departureTime();
    return true;
}

void Trip::complete(Ms now) {
    require(TripStatus::Departed, "الباص لم ينطلق من المنطقة بعد");
    status_ = TripStatus::Completed;
    completedAt_ = now;
}

std::vector<StudentRequest> Trip::cancel(Ms now) {
    if (!isActive()) throw ConflictError("لا يمكن إلغاء رحلة انطلقت أو انتهت");
    status_ = TripStatus::Cancelled;
    completedAt_ = now;
    std::vector<StudentRequest> out;
    out.swap(riders_);
    return out;
}

bool Trip::isActive() const noexcept {
    return status_ == TripStatus::Assigned || status_ == TripStatus::EnRoute || status_ == TripStatus::Waiting;
}

bool Trip::isBusy() const noexcept { return isActive() || status_ == TripStatus::Departed; }

Ms Trip::etaRemainingMs(Ms now) const noexcept {
    if (status_ != TripStatus::EnRoute) return 0;
    return std::max<Ms>(0, startedAt_ + static_cast<Ms>(etaMinutes_) * 60000 - now);
}

Ms Trip::waitRemainingMs(Ms now) const noexcept {
    if (status_ != TripStatus::Waiting) return 0;
    return std::max<Ms>(0, departureTime() - now);
}

bool Trip::addRider(const StudentRequest& r) {
    if (!isActive() || !hasSeat() || hasRider(r.device)) return false;
    riders_.push_back(r);
    return true;
}

bool Trip::removeRider(const std::string& device) {
    auto before = riders_.size();
    riders_.erase(std::remove_if(riders_.begin(), riders_.end(),
                                 [&](const StudentRequest& r) { return r.device == device; }),
                  riders_.end());
    return riders_.size() != before;
}

bool Trip::hasRider(const std::string& device) const {
    return std::any_of(riders_.begin(), riders_.end(), [&](const StudentRequest& r) { return r.device == device; });
}

void Trip::updateLocation(double lat, double lng, Ms now) {
    if (lat < -90 || lat > 90 || lng < -180 || lng > 180) throw ValidationError("إحداثيات غير صحيحة");
    if (!isBusy()) throw ConflictError("الرحلة منتهية");
    location_ = GeoPoint{lat, lng, now};
}

json Trip::toJson() const {
    json j = {{"id", id_}, {"busId", busId_}, {"driverId", driverId_}, {"areaId", areaId_},
              {"busNumber", busNumber_}, {"busLine", busLine_}, {"driverName", driverName_},
              {"driverPhone", driverPhone_}, {"areaName", areaName_}, {"capacity", capacity_},
              {"status", statusKey(status_)}, {"createdAt", createdAt_}, {"startedAt", startedAt_},
              {"arrivedAt", arrivedAt_}, {"departedAt", departedAt_}, {"completedAt", completedAt_},
              {"etaMinutes", etaMinutes_}, {"waitMinutes", waitMinutes_}, {"riders", riders_}};
    if (location_) j["location"] = {{"lat", location_->lat}, {"lng", location_->lng}, {"at", location_->at}};
    return j;
}

Trip Trip::fromJson(const json& j) {
    Trip t;
    t.id_ = j.value("id", 0);
    t.busId_ = j.value("busId", 0);
    t.driverId_ = j.value("driverId", 0);
    t.areaId_ = j.value("areaId", 0);
    t.busNumber_ = j.value("busNumber", "");
    t.busLine_ = j.value("busLine", "");
    t.driverName_ = j.value("driverName", "");
    t.driverPhone_ = j.value("driverPhone", "");
    t.areaName_ = j.value("areaName", "");
    t.capacity_ = j.value("capacity", 40);
    t.status_ = tripStatusFromString(j.value("status", "assigned"));
    t.createdAt_ = j.value("createdAt", 0LL);
    t.startedAt_ = j.value("startedAt", 0LL);
    t.arrivedAt_ = j.value("arrivedAt", 0LL);
    t.departedAt_ = j.value("departedAt", 0LL);
    t.completedAt_ = j.value("completedAt", 0LL);
    t.etaMinutes_ = j.value("etaMinutes", 15);
    t.waitMinutes_ = j.value("waitMinutes", 10);
    t.riders_ = j.value("riders", std::vector<StudentRequest>{});
    if (j.contains("location") && j["location"].is_object()) {
        const auto& l = j["location"];
        t.location_ = GeoPoint{l.value("lat", 0.0), l.value("lng", 0.0), l.value("at", 0LL)};
    }
    return t;
}

json Trip::view(Ms now) const {
    json j = toJson();
    j.erase("riders");  // device ids are private
    j["riderCount"] = static_cast<int>(riders_.size());
    j["etaRemainingSec"] = etaRemainingMs(now) / 1000;
    j["waitRemainingSec"] = waitRemainingMs(now) / 1000;
    j["statusText"] = arabicName(status_);
    return j;
}

} // namespace ib
