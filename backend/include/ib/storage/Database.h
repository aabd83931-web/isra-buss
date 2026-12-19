/// @file Database.h
/// @brief Holds all the data in memory, saves it to data.json and loads/migrates it.
///
/// Thread safety: the API takes `readLock()` (many readers at once) or `writeLock()`
/// (one writer) on the shared_mutex before touching the data.
#pragma once
#include "../core/Repository.h"
#include "../models/Area.h"
#include "../models/Bus.h"
#include "../models/Records.h"
#include "../models/Trip.h"
#include "../models/User.h"

#include <deque>
#include <filesystem>
#include <memory>
#include <mutex>
#include <shared_mutex>
#include <vector>

namespace ib {

class Database {
public:
    static constexpr int kDataVersion = 3;
    static constexpr size_t kMaxActivity = 400;
    static constexpr size_t kMaxRequestLog = 50000;
    static constexpr size_t kMaxFinishedTrips = 3000;

    explicit Database(std::filesystem::path file);
    Database(const Database&) = delete;
    Database& operator=(const Database&) = delete;

    void load();          ///< reads the file (creates demo data if missing, upgrades old files)
    /// Online deployments: sets the admin password from ADMIN_PASSWORD (trimmed, min 6 chars).
    /// Returns true when the password was applied.
    bool applyAdminPasswordFromEnv();
    void save() const;    ///< writes atomically (temp file + rename)
    int newId() { return nextId_++; }

    std::shared_lock<std::shared_mutex> readLock() const { return std::shared_lock<std::shared_mutex>(mutex_); }
    std::unique_lock<std::shared_mutex> writeLock() const { return std::unique_lock<std::shared_mutex>(mutex_); }

    // ---- helpers
    Driver* findDriver(int id);
    const Driver* findDriver(int id) const;
    User* findUserByUsername(const std::string& username);
    bool usernameTaken(const std::string& username, int exceptId = 0) const;
    void addActivity(const std::string& actor, const std::string& type, const std::string& text);
    void trimHistory();
    const std::filesystem::path& file() const noexcept { return file_; }

    // ---- data
    Settings settings;
    Repository<Area> areas{"الخط غير موجود"};
    Repository<Bus> buses{"الباص غير موجود"};
    Repository<Trip> trips{"الرحلة غير موجودة"};
    Repository<std::unique_ptr<User>> users{"المستخدم غير موجود"};
    std::vector<StudentRequest> pending;      ///< students waiting for a bus (queue)
    std::vector<RequestRecord> requestLog;    ///< history for reports
    std::deque<ActivityEvent> activity;       ///< newest first

private:
    void seed();
    void loadDefaultLines();
    void migrate(json& j);
    int areaIdByName(const std::string& name) const;

    std::filesystem::path file_;
    int nextId_ = 1;
    int dataVersion_ = kDataVersion;
    mutable std::shared_mutex mutex_;
};

} // namespace ib
