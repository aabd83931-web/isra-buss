// Unit tests for Israa Bus (doctest).   Build & run:  ./build-linux.sh test   or   ctest
#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include "../third_party/doctest.h"

#include "ib/core/Errors.h"
#include "ib/core/Logger.h"
#include "ib/core/RateLimiter.h"
#include "ib/core/Repository.h"
#include "ib/core/TimeUtils.h"
#include "ib/models/Area.h"
#include "ib/models/Bus.h"
#include "ib/models/Trip.h"
#include "ib/models/User.h"
#include "ib/services/DispatchAdvisor.h"
#include "ib/services/ReportService.h"
#include "ib/services/TransportService.h"
#include "ib/storage/Database.h"

#include <filesystem>
#include <fstream>

using namespace ib;
namespace fs = std::filesystem;

static const Ms T0 = 1'800'000'000'000LL;   // fixed "now" for repeatable tests
static const Ms MIN = 60'000;

// keep the test output clean (the logger prints to the console by default)
static const bool kQuietLogger = (ib::Logger::instance().setConsole(false), true);

// ------------------------------------------------------------------ helpers
struct TempDb {
    fs::path file;
    Database db;
    TempDb() : file(fs::temp_directory_path() / ("ib_test_" + std::to_string(std::rand()) + ".json")), db(file) {
        fs::remove(file);
        db.load();  // creates demo data (47 lines, admin, 2 drivers, 2 buses)
    }
    ~TempDb() {
        std::error_code ec;
        fs::remove(file, ec);
    }
    int areaId(const std::string& name) {
        return db.areas.findIf([&](const Area& a) { return a.name() == name; })->id();
    }
    const User& admin() {
        return **db.users.findIf([](const std::unique_ptr<User>& u) { return u->role() == Role::Admin; });
    }
};

// ================================================================== time
TEST_CASE("time: normalize schedule times") {
    CHECK(timeutil::normalizeTime("6:45") == "06:45");
    CHECK(timeutil::normalizeTime(" 11:00 ") == "11:00");
    CHECK(timeutil::normalizeTime("25:00").empty());
    CHECK(timeutil::normalizeTime("abc").empty());
    CHECK(timeutil::normalizeTime("6:45pm").empty());
}

TEST_CASE("time: 01:00 in the schedule means 1 PM") {
    CHECK(timeutil::scheduleMinutes("06:45") == 6 * 60 + 45);
    CHECK(timeutil::scheduleMinutes("01:00") == 13 * 60);
    CHECK(timeutil::scheduleMinutes("03:00") > timeutil::scheduleMinutes("11:00"));
}

// ================================================================== models
TEST_CASE("Area validates and sorts its times") {
    Area a(1, "  سحاب ", 15, {"مجمع سحاب", " ", "جامعة الإسراء"}, {"03:00", "6:45", "11:00", "06:45"});
    CHECK(a.name() == "سحاب");
    CHECK(a.stops().size() == 2);                            // empty stop removed
    CHECK(a.times() == std::vector<std::string>{"06:45", "11:00", "03:00"});  // sorted, duplicate removed
    CHECK(a.nextDeparture(7 * 60) == "11:00");
    CHECK(a.nextDeparture(16 * 60).empty());
    CHECK(a.matches("مجمع"));
    CHECK_FALSE(a.matches("الزرقاء"));
    CHECK_THROWS_AS(a.setName("   "), ValidationError);
    CHECK_THROWS_AS(a.setEtaMinutes(0), ValidationError);
    CHECK_THROWS_AS(a.setTimes({"7:99"}), ValidationError);
}

TEST_CASE("Bus validation") {
    Bus b(1, "12", 30);
    CHECK_THROWS_AS(b.setCapacity(0), ValidationError);
    CHECK_THROWS_AS(b.setNumber(""), ValidationError);
    b.setAreaIds({3, 1, 3});
    CHECK(b.areaIds() == std::vector<int>{1, 3});
    CHECK(b.serves(3));
    b.removeArea(3);
    CHECK_FALSE(b.serves(3));
}

// ================================================================== inheritance / polymorphism
TEST_CASE("User hierarchy: permissions are decided by the derived class") {
    Admin admin(1, "مسؤول", "admin");
    Driver driver(2, "سائق", "driver1", "0790000000");
    const User& u1 = admin;   // used through a base-class reference
    const User& u2 = driver;

    CHECK(u1.can(Permission::Dispatch));
    CHECK_FALSE(u1.can(Permission::DriveTrips));
    CHECK(u2.can(Permission::DriveTrips));
    CHECK_FALSE(u2.can(Permission::Dispatch));
    CHECK(u1.roleKey() == "admin");
    CHECK(u2.roleKey() == "driver");

    CHECK_THROWS_AS(admin.setPassword("12345"), ValidationError);  // admins need 6+
    CHECK_NOTHROW(driver.setPassword("1234"));                       // drivers need 4+
    CHECK(driver.checkPassword("1234"));
    CHECK_FALSE(driver.checkPassword("wrong"));
}

TEST_CASE("User::fromJson factory recreates the right derived type") {
    Driver d(5, "سائق", "drv", "0791234567");
    d.setPassword("secret");
    std::unique_ptr<User> copy = User::fromJson(d.toJson());
    REQUIRE(copy);
    CHECK(copy->role() == Role::Driver);
    auto* asDriver = dynamic_cast<Driver*>(copy.get());
    REQUIRE(asDriver != nullptr);
    CHECK(asDriver->phone() == "0791234567");
    CHECK(copy->checkPassword("secret"));
}

// ================================================================== templates
TEST_CASE("Repository<T> works for values and for unique_ptr") {
    Repository<Bus> buses("الباص غير موجود");
    buses.add(Bus(1, "10", 20));
    buses.add(Bus(2, "11", 40));
    CHECK(buses.size() == 2);
    CHECK(buses.get(2).number() == "11");
    CHECK_THROWS_AS(buses.get(99), NotFoundError);
    CHECK(buses.countIf([](const Bus& b) { return b.capacity() > 30; }) == 1);
    CHECK(buses.remove(1));
    CHECK_FALSE(buses.exists(1));

    Repository<std::unique_ptr<User>> users("المستخدم غير موجود");
    users.add(std::make_unique<Admin>(7, "أ", "admin"));
    CHECK(users.get(7)->roleKey() == "admin");
}

// ================================================================== state machine
TEST_CASE("Trip state machine") {
    Area area(1, "سحاب", 15);
    Bus bus(2, "7", 2);
    Driver driver(3, "سائق", "drv1", "");
    Trip trip(10, bus, driver, area, /*wait*/ 10, T0);

    CHECK(trip.status() == TripStatus::Assigned);
    CHECK(trip.addRider({"device-0001", 1, T0}));
    CHECK(trip.addRider({"device-0002", 1, T0}));
    CHECK_FALSE(trip.addRider({"device-0003", 1, T0}));  // bus is full (2 seats)
    CHECK_FALSE(trip.hasSeat());

    CHECK_THROWS_AS(trip.arrive(T0), ConflictError);     // cannot arrive before leaving
    trip.start(T0);
    CHECK(trip.status() == TripStatus::EnRoute);
    CHECK(trip.etaRemainingMs(T0 + 5 * MIN) == 10 * MIN);
    CHECK_THROWS_AS(trip.start(T0), ConflictError);

    trip.arrive(T0 + 14 * MIN);
    CHECK(trip.status() == TripStatus::Waiting);
    CHECK_FALSE(trip.departIfDue(T0 + 20 * MIN));         // 6 minutes waited only
    CHECK(trip.waitRemainingMs(T0 + 20 * MIN) == 4 * MIN);
    CHECK(trip.departIfDue(T0 + 24 * MIN));               // 10 minutes -> departs automatically
    CHECK(trip.status() == TripStatus::Departed);
    CHECK(trip.departedAt() == T0 + 24 * MIN);
    CHECK_THROWS_AS(trip.cancel(T0), ConflictError);      // too late to cancel

    trip.complete(T0 + 50 * MIN);
    CHECK(trip.isFinished());
}

TEST_CASE("cancelling a trip gives the riders back") {
    Trip trip(1, Bus(2, "7", 10), Driver(3, "س", "drv1", ""), Area(4, "خط", 15), 10, T0);
    trip.addRider({"device-0001", 4, T0});
    auto riders = trip.cancel(T0 + MIN);
    CHECK(riders.size() == 1);
    CHECK(trip.riders().empty());
    CHECK(trip.status() == TripStatus::Cancelled);
}

TEST_CASE("Trip survives a save/load round trip") {
    Trip trip(1, Bus(2, "7", 10), Driver(3, "س", "drv1", ""), Area(4, "خط", 20), 10, T0);
    trip.addRider({"device-0001", 4, T0});
    trip.start(T0 + MIN);
    trip.updateLocation(31.95, 35.93, T0 + 2 * MIN);
    Trip copy = Trip::fromJson(trip.toJson());
    CHECK(copy.status() == TripStatus::EnRoute);
    CHECK(copy.riders().size() == 1);
    REQUIRE(copy.location().has_value());
    CHECK(copy.location()->lat == doctest::Approx(31.95));
    CHECK_FALSE(trip.view(T0).contains("riders"));   // device ids are never sent to browsers
}

// ================================================================== rate limiter
TEST_CASE("RateLimiter allows N hits per window") {
    RateLimiter limiter(3, 10 * MIN);
    CHECK(limiter.allow("1.2.3.4", T0));
    CHECK(limiter.allow("1.2.3.4", T0 + 1));
    CHECK(limiter.allow("1.2.3.4", T0 + 2));
    CHECK_FALSE(limiter.allow("1.2.3.4", T0 + 3));
    CHECK(limiter.allow("5.6.7.8", T0 + 3));            // other key is independent
    CHECK(limiter.allow("1.2.3.4", T0 + 10 * MIN + 1)); // window passed
    limiter.cleanup(T0 + 30 * MIN);
    CHECK(limiter.trackedKeys() == 0);
}

// ================================================================== services
TEST_CASE("student request -> dispatch -> trip flow") {
    TempDb t;
    RateLimiter limiter(100, 10 * MIN);
    TransportService svc(t.db, limiter);
    int madaba = t.areaId("مأدبا الشرقي");

    svc.requestBus("device-0001", madaba, "ip", T0);
    svc.requestBus("device-0002", madaba, "ip", T0 + MIN);
    svc.requestBus("device-0002", madaba, "ip", T0 + 2 * MIN);   // pressing twice does nothing
    CHECK(svc.pendingCount(madaba) == 2);
    CHECK(svc.studentStatus("device-0002", madaba, T0)["position"] == 2);

    const Bus& bus12 = *t.db.buses.findIf([](const Bus& b) { return b.number() == "12"; });
    Trip& trip = svc.dispatch(madaba, bus12.id(), t.admin(), T0 + 3 * MIN);
    CHECK(trip.riders().size() == 2);
    CHECK(svc.pendingCount(madaba) == 0);
    CHECK_THROWS_AS(svc.dispatch(madaba, bus12.id(), t.admin(), T0), ConflictError);  // bus busy

    // a late student joins the bus that is already coming
    svc.requestBus("device-0003", madaba, "ip", T0 + 4 * MIN);
    CHECK(t.db.trips.get(trip.id()).riders().size() == 3);
    CHECK(svc.studentStatus("device-0003", madaba, T0)["state"] == "onTrip");

    // only the trip's own driver may operate it
    const Driver* own = t.db.findDriver(bus12.driverId());
    const Driver* other = t.db.findDriver(t.db.buses.findIf([](const Bus& b) { return b.number() == "7"; })->driverId());
    CHECK_THROWS_AS(svc.driverAction(*other, trip.id(), "start", T0), ForbiddenError);

    svc.driverAction(*own, trip.id(), "start", T0 + 5 * MIN);
    svc.driverAction(*own, trip.id(), "arrive", T0 + 20 * MIN);
    CHECK_FALSE(svc.tick(T0 + 25 * MIN));
    CHECK(svc.tick(T0 + 31 * MIN));                       // automatic departure (10 min)
    CHECK(t.db.trips.get(trip.id()).status() == TripStatus::Departed);
    svc.driverAction(*own, trip.id(), "complete", T0 + 60 * MIN);
    CHECK(svc.busyTripOfBus(bus12.id()) == nullptr);
}

TEST_CASE("rate limiter blocks spam from one network") {
    TempDb t;
    RateLimiter limiter(2, 10 * MIN);
    TransportService svc(t.db, limiter);
    int line = t.areaId("سحاب");
    svc.requestBus("device-0001", line, "same-ip", T0);
    svc.requestBus("device-0002", line, "same-ip", T0);
    CHECK_THROWS_AS(svc.requestBus("device-0003", line, "same-ip", T0), TooManyRequestsError);
}

TEST_CASE("DispatchAdvisor: priority queue + best fit") {
    TempDb t;
    RateLimiter limiter(1000, 10 * MIN);
    TransportService svc(t.db, limiter);
    int sahab = t.areaId("سحاب"), madaba = t.areaId("مأدبا الشرقي");
    for (int i = 0; i < 5; ++i) svc.requestBus("device-s" + std::to_string(100000 + i), sahab, "ip", T0);
    svc.requestBus("device-m100000", madaba, "ip", T0);

    auto list = DispatchAdvisor(t.db).suggest(T0 + MIN);
    REQUIRE(list.size() == 2);
    CHECK(list[0].areaId == sahab);        // more students -> higher priority
    CHECK(list[0].busNumber == "7");       // bus 7 serves سحاب
    CHECK(list[0].servesLine);
    CHECK(list[1].areaId == madaba);
    CHECK(list[1].busNumber == "12");
    CHECK(DispatchAdvisor::score(5, 0, -1) > DispatchAdvisor::score(1, 30, -1));
}

TEST_CASE("reports count requests, trips and students") {
    TempDb t;
    RateLimiter limiter(1000, 10 * MIN);
    TransportService svc(t.db, limiter);
    ReportService reports(t.db);
    int line = t.areaId("مأدبا الشرقي");
    svc.requestBus("device-0001", line, "ip", T0);
    svc.requestBus("device-0002", line, "ip", T0);
    const Bus& bus = *t.db.buses.findIf([](const Bus& b) { return b.number() == "12"; });
    Trip& trip = svc.dispatch(line, bus.id(), t.admin(), T0 + MIN);
    const Driver& d = *t.db.findDriver(bus.driverId());
    svc.driverAction(d, trip.id(), "start", T0 + 2 * MIN);
    svc.driverAction(d, trip.id(), "arrive", T0 + 17 * MIN);
    svc.tick(T0 + 27 * MIN);

    json r = reports.report(T0 - MIN, T0 + 60 * MIN);
    CHECK(r["totals"]["requests"] == 2);
    CHECK(r["totals"]["trips"] == 1);
    CHECK(r["totals"]["students"] == 2);
    CHECK(r["totals"]["avgWaitMinutes"].get<double>() == doctest::Approx(27.0));
    CHECK(r["perLine"][0]["name"] == "مأدبا الشرقي");
    CHECK(reports.exportCsv(T0 - MIN, T0 + 60 * MIN).rfind("\xEF\xBB\xBF", 0) == 0);   // BOM for Excel
    CHECK(ReportService::csvEscape("a,b") == "\"a,b\"");
}

// ================================================================== storage
TEST_CASE("Database saves and loads everything") {
    TempDb t;
    t.db.settings.waitMinutes = 7;
    t.db.pending.push_back({"device-0001", t.areaId("سحاب"), T0});
    t.db.save();

    Database again(t.file);
    again.load();
    CHECK(again.areas.size() == 47);
    CHECK(again.settings.waitMinutes == 7);
    CHECK(again.pending.size() == 1);
    CHECK(again.findUserByUsername("admin")->checkPassword("admin123"));
    CHECK(again.findDriver(again.findUserByUsername("driver1")->id()) != nullptr);
}

TEST_CASE("an old (version 0) data file is upgraded") {
    fs::path file = fs::temp_directory_path() / "ib_test_old.json";
    {
        std::ofstream out(file);
        out << R"({"nextId":20,"settings":{"waitMinutes":10,"adminUser":"admin","adminSalt":"","adminHash":""},
                  "areas":[{"id":1,"name":"سحاب","etaMinutes":15}],
                  "drivers":[{"id":5,"name":"سائق","phone":"","username":"old","salt":"","passHash":""}],
                  "buses":[{"id":6,"number":"3","line":"","capacity":30,"driverId":5,"areaIds":[1]}],
                  "pending":[],"trips":[]})";
    }
    Database db(file);
    db.load();
    CHECK(db.areas.size() == 47);                               // official lines loaded
    CHECK(db.findDriver(5) != nullptr);                         // old driver kept
    const Bus& bus = db.buses.get(6);
    REQUIRE(bus.areaIds().size() == 1);
    CHECK(db.areas.get(bus.areaIds()[0]).name() == "سحاب");    // re-linked by name
    fs::remove(file);
}

static void setAdminEnv(const char* value) {
#ifdef _WIN32
    _putenv_s("ADMIN_PASSWORD", value ? value : "");
#else
    if (value) setenv("ADMIN_PASSWORD", value, 1); else unsetenv("ADMIN_PASSWORD");
#endif
}

TEST_CASE("ADMIN_PASSWORD from the environment sets the admin password") {
    TempDb t;
    auto* admin = t.db.findUserByUsername("admin");

    setAdminEnv("  Israa2027 \n");                  // pasted with spaces: they are ignored
    CHECK(t.db.applyAdminPasswordFromEnv());
    CHECK(admin->checkPassword("Israa2027"));
    CHECK_FALSE(admin->checkPassword("admin123"));

    setAdminEnv("12345");                           // too short: ignored, password unchanged
    CHECK_FALSE(t.db.applyAdminPasswordFromEnv());
    CHECK(admin->checkPassword("Israa2027"));

    setAdminEnv(nullptr);                           // not set: nothing happens
    CHECK_FALSE(t.db.applyAdminPasswordFromEnv());
}
