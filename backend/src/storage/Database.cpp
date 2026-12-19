#include "ib/storage/Database.h"
#include "ib/core/Logger.h"
#include "ib/core/Sha256.h"
#include "ib/core/StringUtils.h"
#include "ib/data/DefaultLines.h"

#include <cstdlib>
#include <fstream>
#include <map>

namespace ib {

namespace fs = std::filesystem;

/// ADMIN_PASSWORD from the environment without surrounding spaces ("" when not set).
static std::string envAdminPassword() {
    const char* env = std::getenv("ADMIN_PASSWORD");
    return env ? trim(env) : std::string();
}

/// First admin password: ADMIN_PASSWORD when valid (used when the site is published online),
/// otherwise the classroom default "admin123".
static std::string initialAdminPassword() {
    std::string env = envAdminPassword();
    return env.size() >= 6 ? env : "admin123";
}

Database::Database(fs::path file) : file_(std::move(file)) {}

// ------------------------------------------------------------ demo data
void Database::loadDefaultLines() {
    areas.clear();
    for (const auto& l : defaultLines()) areas.add(Area(newId(), l.name, 15, l.stops, l.times));
}

int Database::areaIdByName(const std::string& name) const {
    const Area* a = areas.findIf([&](const Area& x) { return x.name() == name; });
    return a ? a->id() : 0;
}

void Database::seed() {
    nextId_ = 1;
    settings = Settings{};
    areas.clear(); buses.clear(); trips.clear(); users.clear();
    pending.clear(); requestLog.clear(); activity.clear();
    dataVersion_ = kDataVersion;

    auto admin = std::make_unique<Admin>(newId(), "مسؤول الحركة", "admin");
    admin->setPassword(initialAdminPassword());
    users.add(std::move(admin));

    loadDefaultLines();

    auto d1 = std::make_unique<Driver>(newId(), "سائق تجريبي", "driver1", "0790000000");
    d1->setPassword("1234");
    int d1Id = d1->id();
    users.add(std::move(d1));

    auto d2 = std::make_unique<Driver>(newId(), "أبو أحمد", "driver2", "0791111111");
    d2->setPassword("1234");
    int d2Id = d2->id();
    users.add(std::move(d2));

    Bus b1(newId(), "12", 30);
    b1.setLine("مأدبا الشرقي");
    b1.setDriverId(d1Id);
    b1.setAreaIds({areaIdByName("مأدبا الشرقي"), areaIdByName("مأدبا المخيم")});
    buses.add(b1);

    Bus b2(newId(), "7", 25);
    b2.setLine("سحاب");
    b2.setDriverId(d2Id);
    b2.setAreaIds({areaIdByName("سحاب"), areaIdByName("البيادر")});
    buses.add(b2);

    addActivity("النظام", "system", "تم إنشاء قاعدة البيانات مع خطوط جدول 2026-2027");
    save();
    Logger::instance().info("created a new data file: ", file_.string());
}

// ------------------------------------------------------------ migration of older files
void Database::migrate(json& j) {
    int version = j.value("dataVersion", 0);
    if (version >= kDataVersion) return;

    // v0/v1/v2 -> v3 : admin + drivers become polymorphic "users"
    if (!j.contains("users")) {
        json users = json::array();
        const json s = j.value("settings", json::object());
        int next = j.value("nextId", 1);
        json admin = {{"id", next++}, {"role", "admin"}, {"name", "مسؤول الحركة"},
                      {"username", s.value("adminUser", "admin")},
                      {"salt", s.value("adminSalt", "")}, {"passHash", s.value("adminHash", "")}};
        users.push_back(admin);
        for (auto d : j.value("drivers", json::array())) {
            d["role"] = "driver";
            users.push_back(d);
        }
        j["users"] = users;
        j["nextId"] = next;
    }
    j["dataVersion"] = kDataVersion;
    j["_upgradedFrom"] = version;
}

void Database::load() {
    std::ifstream in(file_, std::ios::binary);
    if (!in) { seed(); return; }
    json j = json::parse(in, nullptr, false);
    in.close();
    if (j.is_discarded() || !j.is_object()) {
        std::error_code ec;
        fs::copy_file(file_, fs::path(file_) += ".broken", fs::copy_options::overwrite_existing, ec);
        Logger::instance().error("data.json is corrupted; a backup was saved and new data was created");
        seed();
        return;
    }

    int oldVersion = j.value("dataVersion", 0);
    migrate(j);

    nextId_ = j.value("nextId", 1);
    settings = j.value("settings", json::object()).get<Settings>();
    areas.clear(); buses.clear(); trips.clear(); users.clear();
    for (const auto& a : j.value("areas", json::array())) areas.add(Area::fromJson(a));
    for (const auto& b : j.value("buses", json::array())) buses.add(Bus::fromJson(b));
    for (const auto& t : j.value("trips", json::array())) trips.add(Trip::fromJson(t));
    for (const auto& u : j.value("users", json::array())) users.add(User::fromJson(u));
    pending = j.value("pending", std::vector<StudentRequest>{});
    requestLog = j.value("requestLog", std::vector<RequestRecord>{});
    activity.clear();
    for (const auto& e : j.value("activity", json::array())) activity.push_back(e.get<ActivityEvent>());

    // v0/v1 had demo areas only -> load the official lines and re-link buses by name
    if (oldVersion < 2) {
        std::map<int, std::string> oldNames;
        for (const auto& a : areas) oldNames[a.id()] = a.name();
        loadDefaultLines();
        for (auto& b : buses) {
            std::vector<int> ids;
            for (int id : b.areaIds())
                if (int n = areaIdByName(oldNames[id])) ids.push_back(n);
            b.setAreaIds(ids);
        }
        pending.clear();
    }
    // make sure there is always an admin account
    if (!users.findIf([](const std::unique_ptr<User>& u) { return u->role() == Role::Admin; })) {
        auto admin = std::make_unique<Admin>(newId(), "مسؤول الحركة", "admin");
        admin->setPassword(initialAdminPassword());
        users.add(std::move(admin));
    }
    if (oldVersion < kDataVersion) {
        addActivity("النظام", "system", "تم تحديث ملف البيانات إلى الإصدار " + std::to_string(kDataVersion));
        save();
        Logger::instance().info("upgraded data file from version ", oldVersion, " to ", kDataVersion);
    }
}

void Database::save() const {
    json j;
    j["dataVersion"] = dataVersion_;
    j["nextId"] = nextId_;
    j["settings"] = settings;
    j["areas"] = json::array();
    for (const auto& a : areas) j["areas"].push_back(a.toJson());
    j["buses"] = json::array();
    for (const auto& b : buses) j["buses"].push_back(b.toJson());
    j["trips"] = json::array();
    for (const auto& t : trips) j["trips"].push_back(t.toJson());
    j["users"] = json::array();
    for (const auto& u : users) j["users"].push_back(u->toJson());
    j["pending"] = pending;
    j["requestLog"] = requestLog;
    j["activity"] = json::array();
    for (const auto& e : activity) j["activity"].push_back(e);

    fs::path tmp = file_;
    tmp += ".tmp";
    {
        std::ofstream out(tmp, std::ios::binary | std::ios::trunc);
        if (!out) { Logger::instance().error("cannot write ", tmp.string()); return; }
        out << j.dump(1, ' ', false, json::error_handler_t::replace);
    }
    std::error_code ec;
    fs::remove(file_, ec);
    fs::rename(tmp, file_, ec);
    if (ec) Logger::instance().error("save failed: ", ec.message());
}

bool Database::applyAdminPasswordFromEnv() {
    if (!std::getenv("ADMIN_PASSWORD")) return false;
    std::string pass = envAdminPassword();
    if (pass.size() < 6) {
        Logger::instance().warn("ADMIN_PASSWORD ignored: it must be at least 6 characters (it has ",
                                pass.size(), "). The admin password was not changed.");
        return false;
    }
    User* admin = findUserByUsername("admin");
    if (!admin || admin->role() != Role::Admin)
        admin = users.findIf([](const std::unique_ptr<User>& u) { return u->role() == Role::Admin; })->get();
    admin->setPassword(pass);
    Logger::instance().info("admin password set from ADMIN_PASSWORD for user '", admin->username(), "'");
    return true;
}

// ------------------------------------------------------------ helpers
Driver* Database::findDriver(int id) {
    auto* u = users.find(id);
    return u ? dynamic_cast<Driver*>(u->get()) : nullptr;  // nullptr if the user is not a Driver
}
const Driver* Database::findDriver(int id) const { return const_cast<Database*>(this)->findDriver(id); }

User* Database::findUserByUsername(const std::string& username) {
    auto* u = users.findIf([&](const std::unique_ptr<User>& x) { return x->username() == username; });
    return u ? u->get() : nullptr;
}

bool Database::usernameTaken(const std::string& username, int exceptId) const {
    return users.findIf([&](const std::unique_ptr<User>& x) {
        return x->username() == username && x->id() != exceptId;
    }) != nullptr;
}

void Database::addActivity(const std::string& actor, const std::string& type, const std::string& text) {
    activity.push_front(ActivityEvent{timeutil::nowMs(), actor, type, text});
    while (activity.size() > kMaxActivity) activity.pop_back();
    Logger::instance().info("[", type, "] ", actor, ": ", text);
}

void Database::trimHistory() {
    if (requestLog.size() > kMaxRequestLog)
        requestLog.erase(requestLog.begin(), requestLog.begin() + (requestLog.size() - kMaxRequestLog));
    size_t finished = trips.countIf([](const Trip& t) { return t.isFinished(); });
    if (finished > kMaxFinishedTrips) {
        size_t toRemove = finished - kMaxFinishedTrips;
        trips.removeIf([&](const Trip& t) {
            if (toRemove > 0 && t.isFinished()) { --toRemove; return true; }
            return false;
        });
    }
}

} // namespace ib
