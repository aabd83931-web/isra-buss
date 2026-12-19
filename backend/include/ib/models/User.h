/// @file User.h
/// @brief Users of the system: abstract base class User with two derived classes,
///        Admin (مسؤول الحركة) and Driver (السائق).
///
/// Demonstrates inheritance, pure virtual functions, overriding and a factory method
/// that rebuilds the right derived type from JSON.
#pragma once
#include "../core/Json.h"

#include <memory>
#include <string>

namespace ib {

enum class Role { Admin, Driver };

/// Things a user may be allowed to do.
enum class Permission { ManageLines, ManageBuses, ManageDrivers, Dispatch, ViewReports, DriveTrips };

class User {
public:
    User() = default;
    User(int id, std::string name, std::string username);
    virtual ~User() = default;

    // ---- polymorphic interface
    virtual Role role() const noexcept = 0;
    virtual std::string roleKey() const = 0;          ///< "admin" / "driver"
    virtual std::string roleTitle() const = 0;        ///< Arabic title
    virtual bool can(Permission p) const noexcept = 0;
    virtual size_t minPasswordLength() const noexcept { return 4; }
    virtual json toJson() const;                      ///< storage (includes password hash)
    virtual json publicJson() const;                  ///< safe for the web pages

    // ---- common behaviour
    bool checkPassword(const std::string& password) const;
    void setPassword(const std::string& password);    ///< validates length, new random salt

    int id() const noexcept { return id_; }
    const std::string& name() const noexcept { return name_; }
    const std::string& username() const noexcept { return username_; }
    void setId(int id) noexcept { id_ = id; }
    void setName(const std::string& name);
    void setUsername(const std::string& username);

    /// Factory method: creates an Admin or a Driver depending on j["role"].
    static std::unique_ptr<User> fromJson(const json& j);

protected:
    void loadBase(const json& j);

    int id_ = 0;
    std::string name_;
    std::string username_;
    std::string salt_;
    std::string passHash_;
};

/// مسؤول الحركة — can do everything except driving.
class Admin final : public User {
public:
    using User::User;
    Role role() const noexcept override { return Role::Admin; }
    std::string roleKey() const override { return "admin"; }
    std::string roleTitle() const override { return "مسؤول الحركة"; }
    bool can(Permission p) const noexcept override { return p != Permission::DriveTrips; }
    size_t minPasswordLength() const noexcept override { return 6; }
};

/// السائق — can only operate his own trips.
class Driver final : public User {
public:
    Driver() = default;
    Driver(int id, std::string name, std::string username, std::string phone);

    Role role() const noexcept override { return Role::Driver; }
    std::string roleKey() const override { return "driver"; }
    std::string roleTitle() const override { return "سائق"; }
    bool can(Permission p) const noexcept override { return p == Permission::DriveTrips; }
    json toJson() const override;
    json publicJson() const override;

    const std::string& phone() const noexcept { return phone_; }
    void setPhone(const std::string& phone);

    friend std::unique_ptr<User> User::fromJson(const json& j);

private:
    std::string phone_;
};

} // namespace ib
