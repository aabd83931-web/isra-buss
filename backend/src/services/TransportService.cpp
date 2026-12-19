#include "ib/services/TransportService.h"
#include "ib/core/Errors.h"
#include "ib/core/RateLimiter.h"
#include "ib/core/StringUtils.h"
#include "ib/services/DispatchAdvisor.h"
#include "ib/storage/Database.h"

#include <algorithm>
#include <cctype>

namespace ib {

namespace {
std::vector<std::string> stringList(const json& body, const char* key) {
    std::vector<std::string> out;
    if (body.contains(key) && body[key].is_array())
        for (const auto& x : body[key])
            if (x.is_string()) out.push_back(x.get<std::string>());
    return out;
}
} // namespace

// =====================================================================  queries
int TransportService::pendingCount(int areaId) const {
    return static_cast<int>(std::count_if(db_.pending.begin(), db_.pending.end(),
                                          [&](const StudentRequest& r) { return r.areaId == areaId; }));
}

const Trip* TransportService::busyTripOfBus(int busId) const {
    return db_.trips.findIf([&](const Trip& t) { return t.busId() == busId && t.isBusy(); });
}

bool TransportService::isDriverBusy(int driverId) const {
    return db_.trips.findIf([&](const Trip& t) { return t.driverId() == driverId && t.isBusy(); }) != nullptr;
}

Trip* TransportService::activeTripWithSeat(int areaId) {
    return db_.trips.findIf([&](const Trip& t) { return t.areaId() == areaId && t.isActive() && t.hasSeat(); });
}

const Trip* TransportService::tripOfDevice(const std::string& device, Ms now) const {
    // newest first; departed trips are shown for one hour
    for (auto it = db_.trips.all().rbegin(); it != db_.trips.all().rend(); ++it) {
        const Trip& t = *it;
        bool recent = (t.status() == TripStatus::Departed || t.status() == TripStatus::Completed) &&
                      now - t.departedAt() < 60 * 60000;
        if ((t.isActive() || recent) && t.hasRider(device)) return &t;
    }
    return nullptr;
}

bool TransportService::validDevice(const std::string& d) {
    if (d.size() < 8 || d.size() > 64) return false;
    return std::all_of(d.begin(), d.end(), [](unsigned char c) { return std::isalnum(c) || c == '-' || c == '_'; });
}

// =====================================================================  student
json TransportService::listAreas(Ms /*now*/) const {
    json arr = json::array();
    for (const auto& a : db_.areas) {
        json j = a.toJson();
        j["pending"] = pendingCount(a.id());
        j["activeTrips"] = static_cast<int>(db_.trips.countIf([&](const Trip& t) { return t.areaId() == a.id() && t.isActive(); }));
        arr.push_back(j);
    }
    return arr;
}

json TransportService::studentStatus(const std::string& device, int areaId, Ms now) const {
    if (!validDevice(device)) throw ValidationError("معرف الجهاز غير صالح");
    json out = {{"serverNow", now}, {"state", "none"}};

    auto it = std::find_if(db_.pending.begin(), db_.pending.end(), [&](const StudentRequest& r) { return r.device == device; });
    if (it != db_.pending.end()) {
        int position = 1;
        for (const auto& o : db_.pending)
            if (o.areaId == it->areaId && o.at < it->at) ++position;
        out["state"] = "pending";
        out["areaId"] = it->areaId;
        out["position"] = position;
        out["requestedAt"] = it->at;
        areaId = it->areaId;
    } else if (const Trip* t = tripOfDevice(device, now)) {
        out["state"] = t->isActive() ? "onTrip" : "departed";
        out["trip"] = t->view(now);
        out["areaId"] = t->areaId();
        areaId = t->areaId();
    }

    if (const Area* a = db_.areas.find(areaId)) {
        out["area"] = a->toJson();
        out["areaPending"] = pendingCount(a->id());
        json trips = json::array();
        for (const auto& t : db_.trips)
            if (t.areaId() == a->id() && t.isActive()) trips.push_back(t.view(now));
        out["areaTrips"] = trips;
    }
    return out;
}

json TransportService::requestBus(const std::string& device, int areaId, const std::string& clientKey, Ms now) {
    if (!validDevice(device)) throw ValidationError("معرف الجهاز غير صالح");
    const Area& area = db_.areas.get(areaId);

    // already on a bus that is coming -> nothing to do
    for (const auto& t : db_.trips)
        if (t.isActive() && t.hasRider(device)) return studentStatus(device, areaId, now);

    // already waiting -> maybe moved to another line
    for (auto& r : db_.pending) {
        if (r.device != device) continue;
        if (r.areaId != areaId) { r.areaId = areaId; r.at = now; }
        return studentStatus(device, areaId, now);
    }

    if (!limiter_.allow(clientKey, now))
        throw TooManyRequestsError("طلبات كثيرة من نفس الشبكة، حاول بعد قليل");

    StudentRequest request{device, areaId, now};
    db_.requestLog.push_back(RequestRecord{areaId, now});

    // a bus already heading to this line with a free seat? join it directly
    if (Trip* t = activeTripWithSeat(areaId)) {
        t->addRider(request);
        return studentStatus(device, areaId, now);
    }
    db_.pending.push_back(request);
    (void)area;
    return studentStatus(device, areaId, now);
}

json TransportService::cancelRequest(const std::string& device, int areaId, Ms now) {
    if (!validDevice(device)) throw ValidationError("معرف الجهاز غير صالح");
    db_.pending.erase(std::remove_if(db_.pending.begin(), db_.pending.end(),
                                     [&](const StudentRequest& r) { return r.device == device; }),
                      db_.pending.end());
    for (auto& t : db_.trips)
        if (t.isActive()) t.removeRider(device);
    return studentStatus(device, areaId, now);
}

// =====================================================================  manager
json TransportService::busJson(const Bus& b) const {
    json j = b.toJson();
    const Driver* d = db_.findDriver(b.driverId());
    j["driverName"] = d ? d->name() : "";
    const Trip* t = busyTripOfBus(b.id());
    j["busy"] = t != nullptr;
    j["tripId"] = t ? t->id() : 0;
    j["tripStatus"] = t ? statusKey(t->status()) : "";
    return j;
}

json TransportService::overview(Ms now) const {
    json areas = json::array();
    int nowMin = timeutil::localMinutesOfDay(now);
    for (const auto& a : db_.areas) {
        int pend = pendingCount(a.id());
        int cap = 0, n = 0;
        for (const auto& b : db_.buses)
            if (b.serves(a.id())) { cap += b.capacity(); ++n; }
        if (n == 0) for (const auto& b : db_.buses) { cap += b.capacity(); ++n; }
        int avg = n ? std::max(1, cap / n) : 40;
        json j = a.toJson();
        j["pending"] = pend;
        j["busesNeeded"] = (pend + avg - 1) / avg;
        j["activeTrips"] = static_cast<int>(db_.trips.countIf([&](const Trip& t) { return t.areaId() == a.id() && t.isActive(); }));
        j["nextDeparture"] = a.nextDeparture(nowMin);
        areas.push_back(j);
    }
    json buses = json::array();
    for (const auto& b : db_.buses) buses.push_back(busJson(b));
    json drivers = json::array();
    for (const auto& u : db_.users)
        if (u->role() == Role::Driver) drivers.push_back(u->publicJson());
    json active = json::array(), history = json::array();
    for (const auto& t : db_.trips)
        if (t.isBusy()) active.push_back(t.view(now));
    for (auto it = db_.trips.all().rbegin(); it != db_.trips.all().rend() && history.size() < 30; ++it)
        if (it->isFinished()) history.push_back(it->view(now));

    json suggestions = json::array();
    for (const auto& s : DispatchAdvisor(db_).suggest(now))
        suggestions.push_back({{"areaId", s.areaId}, {"areaName", s.areaName}, {"busId", s.busId},
                               {"busNumber", s.busNumber}, {"capacity", s.capacity}, {"pending", s.pending},
                               {"waitedMinutes", s.waitedMinutes}, {"score", s.score},
                               {"servesLine", s.servesLine}, {"reason", s.reason}});

    return {{"serverNow", now}, {"areas", areas}, {"buses", buses}, {"drivers", drivers},
            {"activeTrips", active}, {"history", history}, {"suggestions", suggestions},
            {"settings", {{"waitMinutes", db_.settings.waitMinutes}}},
            {"totalPending", static_cast<int>(db_.pending.size())}};
}

Trip& TransportService::dispatch(int areaId, int busId, const User& actor, Ms now) {
    const Area& area = db_.areas.get(areaId);
    const Bus& bus = db_.buses.get(busId);
    if (busyTripOfBus(bus.id())) throw ConflictError("هذا الباص في رحلة أخرى حالياً");
    const Driver* driver = db_.findDriver(bus.driverId());
    if (!driver) throw ValidationError("عيّن سائقاً لهذا الباص أولاً من قسم الباصات");
    if (isDriverBusy(driver->id())) throw ConflictError("السائق " + driver->name() + " في رحلة أخرى حالياً");

    Trip trip(db_.newId(), bus, *driver, area, db_.settings.waitMinutes, now);

    // the oldest requests of this line get the seats first
    std::stable_sort(db_.pending.begin(), db_.pending.end(),
                     [](const StudentRequest& a, const StudentRequest& b) { return a.at < b.at; });
    for (auto it = db_.pending.begin(); it != db_.pending.end();) {
        if (it->areaId == area.id() && trip.addRider(*it)) it = db_.pending.erase(it);
        else ++it;
    }
    Trip& stored = db_.trips.add(std::move(trip));
    db_.addActivity(actor.name(), "dispatch",
                    "إرسال الباص " + bus.number() + " إلى خط " + area.name() + " مع " +
                        std::to_string(stored.riders().size()) + " طالب");
    return stored;
}

void TransportService::cancelTrip(int tripId, const User& actor, Ms now) {
    Trip& t = db_.trips.get(tripId);
    for (auto& r : t.cancel(now)) db_.pending.push_back(r);
    db_.addActivity(actor.name(), "cancel", "إلغاء رحلة الباص " + t.busNumber() + " إلى " + t.areaName());
}

void TransportService::finishTrip(int tripId, const User& actor, Ms now) {
    Trip& t = db_.trips.get(tripId);
    t.complete(now);
    db_.addActivity(actor.name(), "complete", "إنهاء رحلة الباص " + t.busNumber() + " (" + t.areaName() + ")");
}

// ---------------- lines
Area& TransportService::addArea(const json& b, const User& actor) {
    Area a(0, b.value("name", ""), b.value("etaMinutes", 15), stringList(b, "stops"), stringList(b, "times"));
    if (db_.areas.findIf([&](const Area& x) { return x.name() == a.name(); })) throw ConflictError("هذا الخط موجود مسبقاً");
    a.setId(db_.newId());
    Area& stored = db_.areas.add(std::move(a));
    db_.addActivity(actor.name(), "edit", "إضافة خط " + stored.name());
    return stored;
}

Area& TransportService::updateArea(int id, const json& b, const User& actor) {
    Area& existing = db_.areas.get(id);
    Area copy = existing;  // validate on a copy, so a bad field changes nothing
    if (b.contains("name")) copy.setName(b.value("name", ""));
    if (b.contains("etaMinutes")) copy.setEtaMinutes(b.value("etaMinutes", 15));
    if (b.contains("stops")) copy.setStops(stringList(b, "stops"));
    if (b.contains("times")) copy.setTimes(stringList(b, "times"));
    if (db_.areas.findIf([&](const Area& x) { return x.id() != id && x.name() == copy.name(); }))
        throw ConflictError("هذا الخط موجود مسبقاً");
    existing = copy;
    db_.addActivity(actor.name(), "edit", "تعديل خط " + existing.name());
    return existing;
}

void TransportService::deleteArea(int id, const User& actor) {
    const Area& a = db_.areas.get(id);
    if (db_.trips.findIf([&](const Trip& t) { return t.areaId() == id && t.isActive(); }))
        throw ConflictError("يوجد باص في الطريق لهذا الخط");
    std::string name = a.name();
    db_.areas.remove(id);
    db_.pending.erase(std::remove_if(db_.pending.begin(), db_.pending.end(),
                                     [&](const StudentRequest& r) { return r.areaId == id; }),
                      db_.pending.end());
    for (auto& b : db_.buses) b.removeArea(id);
    db_.addActivity(actor.name(), "edit", "حذف خط " + name);
}

// ---------------- buses
void TransportService::readBus(const json& b, Bus& bus) const {
    if (b.contains("number")) bus.setNumber(b.value("number", ""));
    if (b.contains("line")) bus.setLine(b.value("line", ""));
    if (b.contains("capacity")) bus.setCapacity(b.value("capacity", 40));
    if (b.contains("driverId")) {
        int d = b.value("driverId", 0);
        if (d != 0 && !db_.findDriver(d)) throw NotFoundError("السائق غير موجود");
        bus.setDriverId(d);
    }
    if (b.contains("areaIds") && b["areaIds"].is_array()) {
        std::vector<int> ids;
        for (const auto& x : b["areaIds"])
            if (x.is_number_integer() && db_.areas.exists(x.get<int>())) ids.push_back(x.get<int>());
        bus.setAreaIds(ids);
    }
    if (db_.buses.findIf([&](const Bus& o) { return o.id() != bus.id() && o.number() == bus.number(); }))
        throw ConflictError("رقم الباص موجود مسبقاً");
}

Bus& TransportService::addBus(const json& b, const User& actor) {
    Bus bus(0, b.value("number", ""), b.value("capacity", 40));
    readBus(b, bus);
    bus.setId(db_.newId());
    Bus& stored = db_.buses.add(std::move(bus));
    db_.addActivity(actor.name(), "edit", "إضافة الباص " + stored.number());
    return stored;
}

Bus& TransportService::updateBus(int id, const json& b, const User& actor) {
    Bus& existing = db_.buses.get(id);
    Bus copy = existing;
    readBus(b, copy);
    existing = copy;
    db_.addActivity(actor.name(), "edit", "تعديل الباص " + existing.number());
    return existing;
}

void TransportService::deleteBus(int id, const User& actor) {
    const Bus& bus = db_.buses.get(id);
    if (busyTripOfBus(id)) throw ConflictError("الباص في رحلة حالياً");
    std::string number = bus.number();
    db_.buses.remove(id);
    db_.addActivity(actor.name(), "edit", "حذف الباص " + number);
}

// ---------------- drivers
Driver& TransportService::addDriver(const json& b, const User& actor) {
    auto d = std::make_unique<Driver>(0, b.value("name", ""), b.value("username", ""), b.value("phone", ""));
    if (db_.usernameTaken(d->username())) throw ConflictError("اسم المستخدم مستخدم مسبقاً");
    d->setPassword(b.value("password", ""));
    d->setId(db_.newId());
    Driver& stored = *d;
    db_.users.add(std::move(d));
    db_.addActivity(actor.name(), "edit", "إضافة السائق " + stored.name());
    return stored;
}

Driver& TransportService::updateDriver(int id, const json& b, const User& actor) {
    Driver* d = db_.findDriver(id);
    if (!d) throw NotFoundError("السائق غير موجود");
    Driver copy = *d;
    if (b.contains("name")) copy.setName(b.value("name", ""));
    if (b.contains("phone")) copy.setPhone(b.value("phone", ""));
    if (b.contains("username")) copy.setUsername(b.value("username", ""));
    if (db_.usernameTaken(copy.username(), id)) throw ConflictError("اسم المستخدم مستخدم مسبقاً");
    std::string pass = b.value("password", "");
    if (!pass.empty()) copy.setPassword(pass);
    *d = copy;
    db_.addActivity(actor.name(), "edit", "تعديل بيانات السائق " + d->name());
    return *d;
}

void TransportService::deleteDriver(int id, const User& actor) {
    Driver* d = db_.findDriver(id);
    if (!d) throw NotFoundError("السائق غير موجود");
    if (isDriverBusy(id)) throw ConflictError("السائق في رحلة حالياً");
    std::string name = d->name();
    db_.users.remove(id);
    for (auto& b : db_.buses)
        if (b.driverId() == id) b.setDriverId(0);
    db_.addActivity(actor.name(), "edit", "حذف السائق " + name);
}

// ---------------- settings
void TransportService::updateSettings(const json& b, const User& actor) {
    int w = b.value("waitMinutes", db_.settings.waitMinutes);
    if (w < 1 || w > 60) throw ValidationError("مدة الانتظار بين 1 و 60 دقيقة");
    db_.settings.waitMinutes = w;
    db_.addActivity(actor.name(), "edit", "تغيير مدة الانتظار إلى " + std::to_string(w) + " دقائق");
}

void TransportService::changePassword(User& user, const std::string& current, const std::string& next) {
    if (!user.checkPassword(current)) throw ValidationError("كلمة المرور الحالية غير صحيحة");
    user.setPassword(next);
    db_.addActivity(user.name(), "edit", "تغيير كلمة المرور");
}

json TransportService::activity(size_t limit) const {
    json arr = json::array();
    for (const auto& e : db_.activity) {
        if (arr.size() >= limit) break;
        arr.push_back(e);
    }
    return arr;
}

json TransportService::liveMap(Ms now) const {
    json arr = json::array();
    for (const auto& t : db_.trips)
        if (t.isBusy() && t.location()) arr.push_back(t.view(now));
    return {{"serverNow", now}, {"buses", arr}};
}

// =====================================================================  driver
json TransportService::driverDashboard(const Driver& driver, Ms now) const {
    json buses = json::array();
    for (const auto& b : db_.buses)
        if (b.driverId() == driver.id()) buses.push_back(busJson(b));
    json current = json::array(), history = json::array();
    for (const auto& t : db_.trips) {
        if (t.driverId() != driver.id() || !t.isBusy()) continue;
        json v = t.view(now);
        if (const Area* a = db_.areas.find(t.areaId())) v["stops"] = a->stops();
        current.push_back(v);
    }
    for (auto it = db_.trips.all().rbegin(); it != db_.trips.all().rend() && history.size() < 10; ++it)
        if (it->driverId() == driver.id() && it->status() == TripStatus::Completed) history.push_back(it->view(now));
    return {{"serverNow", now}, {"driver", driver.publicJson()}, {"buses", buses}, {"trips", current}, {"history", history}};
}

Trip& TransportService::driverAction(const Driver& driver, int tripId, const std::string& action, Ms now) {
    Trip& t = db_.trips.get(tripId);
    if (t.driverId() != driver.id()) throw ForbiddenError("هذه الرحلة ليست لك");
    if (action == "start") {
        t.start(now);
        db_.addActivity(driver.name(), "start", "انطلق الباص " + t.busNumber() + " نحو " + t.areaName());
    } else if (action == "arrive") {
        t.arrive(now);
        db_.addActivity(driver.name(), "arrive", "وصل الباص " + t.busNumber() + " إلى " + t.areaName());
    } else if (action == "complete") {
        t.complete(now);
        db_.addActivity(driver.name(), "complete", "أوصل الباص " + t.busNumber() + " طلاب " + t.areaName() + " للجامعة");
    } else {
        throw ValidationError("عملية غير معروفة");
    }
    return t;
}

void TransportService::updateLocation(const Driver& driver, int tripId, double lat, double lng, Ms now) {
    Trip& t = db_.trips.get(tripId);
    if (t.driverId() != driver.id()) throw ForbiddenError("هذه الرحلة ليست لك");
    t.updateLocation(lat, lng, now);
}

// =====================================================================  background
bool TransportService::tick(Ms now) {
    bool changed = false;
    for (auto& t : db_.trips) {
        if (t.departIfDue(now)) {
            changed = true;
            db_.addActivity("النظام", "depart",
                            "انتهى وقت الانتظار وانطلق الباص " + t.busNumber() + " من " + t.areaName() + " مع " +
                                std::to_string(t.riders().size()) + " طالب");
        }
    }
    return changed;
}

} // namespace ib
