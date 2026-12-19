/// @file AuthService.h
/// @brief Login sessions (random tokens) and permission checks.
#pragma once
#include "../core/TimeUtils.h"
#include "../models/User.h"

#include <mutex>
#include <string>
#include <unordered_map>

namespace ib {

class Database;

class AuthService {
public:
    static constexpr Ms kSessionLifetime = 12LL * 3600 * 1000;  // 12 hours

    explicit AuthService(Database& db) : db_(db) {}

    struct LoginResult {
        std::string token;
        const User* user = nullptr;
    };

    /// Checks the password; `expectedRole` ("admin"/"driver"/"") makes sure a driver does not
    /// log in from the admin page and vice versa. Caller must hold a database lock.
    LoginResult login(const std::string& username, const std::string& password, const std::string& expectedRole);
    void logout(const std::string& authorizationHeader);

    /// Returns the logged-in user or throws AuthError. Caller must hold a database lock.
    User& authenticate(const std::string& authorizationHeader);
    /// Same as authenticate() + checks the permission (polymorphic `User::can`).
    User& require(const std::string& authorizationHeader, Permission permission);

    void dropSessionsOf(int userId);
    size_t activeSessions();

private:
    struct Session {
        int userId = 0;
        Ms expires = 0;
    };
    static std::string tokenFromHeader(const std::string& header);
    static std::string newToken();

    Database& db_;
    std::mutex mutex_;
    std::unordered_map<std::string, Session> sessions_;
};

} // namespace ib
