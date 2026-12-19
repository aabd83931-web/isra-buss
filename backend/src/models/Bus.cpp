#include "ib/models/Bus.h"
#include "ib/core/Errors.h"
#include "ib/core/StringUtils.h"

#include <algorithm>

namespace ib {

Bus::Bus(int id, std::string number, int capacity) : id_(id) {
    setNumber(number);
    setCapacity(capacity);
}

bool Bus::serves(int areaId) const {
    return std::find(areaIds_.begin(), areaIds_.end(), areaId) != areaIds_.end();
}

void Bus::setNumber(const std::string& number) {
    std::string n = trim(number);
    if (n.empty()) throw ValidationError("اكتب رقم الباص");
    if (n.size() > 20) throw ValidationError("رقم الباص طويل جداً");
    number_ = n;
}

void Bus::setLine(const std::string& line) { line_ = trim(line); }

void Bus::setCapacity(int seats) {
    if (seats < 1 || seats > 100) throw ValidationError("عدد المقاعد يجب أن يكون بين 1 و 100");
    capacity_ = seats;
}

void Bus::setAreaIds(std::vector<int> ids) {
    std::sort(ids.begin(), ids.end());
    ids.erase(std::unique(ids.begin(), ids.end()), ids.end());
    areaIds_ = std::move(ids);
}

void Bus::removeArea(int areaId) {
    areaIds_.erase(std::remove(areaIds_.begin(), areaIds_.end(), areaId), areaIds_.end());
}

json Bus::toJson() const {
    return {{"id", id_}, {"number", number_}, {"line", line_}, {"capacity", capacity_},
            {"driverId", driverId_}, {"areaIds", areaIds_}};
}

Bus Bus::fromJson(const json& j) {
    Bus b;
    b.id_ = j.value("id", 0);
    b.number_ = j.value("number", "");
    b.line_ = j.value("line", "");
    b.capacity_ = j.value("capacity", 40);
    b.driverId_ = j.value("driverId", 0);
    b.areaIds_ = j.value("areaIds", std::vector<int>{});
    return b;
}

} // namespace ib
