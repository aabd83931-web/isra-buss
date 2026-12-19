#include "ib/models/User.h"
#include "ib/core/Errors.h"
#include "ib/core/Sha256.h"
#include "ib/core/StringUtils.h"

#include <random>

namespace ib {

namespace {
std::string randomSalt() {
    static thread_local std::mt19937_64 gen(std::random_device{}());
    static const char* hex = "0123456789abcdef";
    std::string s;
    for (int i = 0; i < 16; ++i) s += hex[gen() & 0xf];
    return s;
}
std::string hashWith(const std::string& salt, const std::string& password) {
    return sha256::hash(salt + ":" + password);
}
} // namespace

User::User(int id, std::string name, std::string username) : id_(id) {
    setName(name);
    setUsername(username);
}

void User::setName(const std::string& name) {
    std::string n = trim(name);
    if (n.empty()) throw ValidationError("الاسم مطلوب");
    name_ = n;
}

void User::setUsername(const std::string& username) {
    std::string u = trim(username);
    if (u.size() < 3) throw ValidationError("اسم المستخدم 3 أحرف على الأقل");
    if (u.find(' ') != std::string::npos) throw ValidationError("اسم المستخدم بدون مسافات");
    username_ = u;
}

void User::setPassword(const std::string& password) {
    if (password.size() < minPasswordLength())
        throw ValidationError("كلمة المرور يجب أن تكون " + std::to_string(minPasswordLength()) + " أحرف على الأقل");
    salt_ = randomSalt();
    passHash_ = hashWith(salt_, password);
}

bool User::checkPassword(const std::string& password) const {
    return !passHash_.empty() && hashWith(salt_, password) == passHash_;
}

json User::toJson() const {
    return {{"id", id_}, {"role", roleKey()}, {"name", name_}, {"username", username_},
            {"salt", salt_}, {"passHash", passHash_}};
}

json User::publicJson() const {
    return {{"id", id_}, {"role", roleKey()}, {"roleTitle", roleTitle()}, {"name", name_}, {"username", username_}};
}

void User::loadBase(const json& j) {
    id_ = j.value("id", 0);
    name_ = j.value("name", "");
    username_ = j.value("username", "");
    salt_ = j.value("salt", "");
    passHash_ = j.value("passHash", "");
}

std::unique_ptr<User> User::fromJson(const json& j) {
    std::string role = j.value("role", "driver");
    std::unique_ptr<User> user;
    if (role == "admin") {
        user = std::make_unique<Admin>();
    } else {
        auto d = std::make_unique<Driver>();
        d->phone_ = j.value("phone", "");
        user = std::move(d);
    }
    user->loadBase(j);
    return user;
}

Driver::Driver(int id, std::string name, std::string username, std::string phone)
    : User(id, std::move(name), std::move(username)) {
    setPhone(phone);
}

void Driver::setPhone(const std::string& phone) {
    std::string p = trim(phone);
    for (char c : p)
        if (!(std::isdigit(static_cast<unsigned char>(c)) || c == '+' || c == ' ' || c == '-'))
            throw ValidationError("رقم الهاتف غير صحيح");
    phone_ = p;
}

json Driver::toJson() const {
    json j = User::toJson();   // call the base version, then extend it
    j["phone"] = phone_;
    return j;
}

json Driver::publicJson() const {
    json j = User::publicJson();
    j["phone"] = phone_;
    return j;
}

} // namespace ib
