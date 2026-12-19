#include "ib/services/AuthService.h"
#include "ib/core/Errors.h"
#include "ib/core/Logger.h"
#include "ib/core/StringUtils.h"
#include "ib/storage/Database.h"

#include <random>

namespace ib {

std::string AuthService::newToken() {
    static thread_local std::mt19937_64 gen(std::random_device{}() ^ static_cast<uint64_t>(timeutil::nowMs()));
    static const char* hex = "0123456789abcdef";
    std::string t;
    for (int i = 0; i < 48; ++i) t += hex[gen() & 0xf];
    return t;
}

std::string AuthService::tokenFromHeader(const std::string& header) {
    const std::string prefix = "Bearer ";
    return header.rfind(prefix, 0) == 0 ? header.substr(prefix.size()) : header;
}

AuthService::LoginResult AuthService::login(const std::string& username, const std::string& password,
                                            const std::string& expectedRole) {
    User* user = db_.findUserByUsername(trim(username));
    if (!user || !user->checkPassword(password)) {
        Logger::instance().warn("failed login for '", username, "'");
        throw AuthError("اسم المستخدم أو كلمة المرور غير صحيحة");
    }
    if (!expectedRole.empty() && expectedRole != user->roleKey())
        throw ForbiddenError(user->role() == Role::Admin ? "هذا حساب مسؤول الحركة، استخدم صفحة مسؤول الحركة"
                                                         : "هذا حساب سائق، استخدم صفحة السائق");
    std::string token = newToken();
    {
        std::lock_guard<std::mutex> lock(mutex_);
        sessions_[token] = Session{user->id(), timeutil::nowMs() + kSessionLifetime};
    }
    Logger::instance().info("login: ", user->username(), " (", user->roleKey(), ")");
    return {token, user};
}

void AuthService::logout(const std::string& header) {
    std::lock_guard<std::mutex> lock(mutex_);
    sessions_.erase(tokenFromHeader(header));
}

User& AuthService::authenticate(const std::string& header) {
    std::string token = tokenFromHeader(header);
    int userId = 0;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = sessions_.find(token);
        if (token.empty() || it == sessions_.end()) throw AuthError("الرجاء تسجيل الدخول");
        if (it->second.expires < timeutil::nowMs()) {
            sessions_.erase(it);
            throw AuthError("انتهت الجلسة، الرجاء تسجيل الدخول من جديد");
        }
        userId = it->second.userId;
    }
    auto* user = db_.users.find(userId);
    if (!user) {
        dropSessionsOf(userId);
        throw AuthError("تم حذف هذا الحساب");
    }
    return **user;
}

User& AuthService::require(const std::string& header, Permission permission) {
    User& user = authenticate(header);
    if (!user.can(permission)) throw ForbiddenError("غير مصرح لك بهذه العملية");
    return user;
}

void AuthService::dropSessionsOf(int userId) {
    std::lock_guard<std::mutex> lock(mutex_);
    for (auto it = sessions_.begin(); it != sessions_.end();)
        it = it->second.userId == userId ? sessions_.erase(it) : std::next(it);
}

size_t AuthService::activeSessions() {
    std::lock_guard<std::mutex> lock(mutex_);
    return sessions_.size();
}

} // namespace ib
