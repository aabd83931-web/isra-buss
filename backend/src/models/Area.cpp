#include "ib/models/Area.h"
#include "ib/core/Errors.h"
#include "ib/core/StringUtils.h"
#include "ib/core/TimeUtils.h"

#include <algorithm>

namespace ib {

Area::Area(int id, std::string name, int etaMinutes, std::vector<std::string> stops, std::vector<std::string> times)
    : id_(id) {
    setName(name);
    setEtaMinutes(etaMinutes);
    setStops(stops);
    setTimes(times);
}

void Area::setName(const std::string& name) {
    std::string n = trim(name);
    if (n.empty()) throw ValidationError("اكتب اسم الخط / المنطقة");
    if (n.size() > 120) throw ValidationError("اسم الخط طويل جداً");
    name_ = n;
}

void Area::setEtaMinutes(int minutes) {
    if (minutes < 1 || minutes > 240) throw ValidationError("مدة الوصول يجب أن تكون بين 1 و 240 دقيقة");
    etaMinutes_ = minutes;
}

void Area::setStops(const std::vector<std::string>& stops) {
    std::vector<std::string> clean;
    for (const auto& s : stops) {
        std::string t = trim(s);
        if (!t.empty()) clean.push_back(t);
    }
    if (clean.size() > static_cast<size_t>(kMaxStops)) throw ValidationError("عدد المحطات كبير جداً");
    stops_ = std::move(clean);
}

void Area::setTimes(const std::vector<std::string>& times) {
    std::vector<std::string> clean;
    for (const auto& raw : times) {
        if (trim(raw).empty()) continue;
        std::string t = timeutil::normalizeTime(raw);
        if (t.empty()) throw ValidationError("الموعد غير صحيح: " + raw + " (اكتبه مثل 06:45)");
        if (std::find(clean.begin(), clean.end(), t) == clean.end()) clean.push_back(t);
    }
    if (clean.size() > static_cast<size_t>(kMaxTimes)) throw ValidationError("عدد المواعيد كبير جداً");
    // keep the times in the order of the day
    std::sort(clean.begin(), clean.end(), [](const std::string& a, const std::string& b) {
        return timeutil::scheduleMinutes(a) < timeutil::scheduleMinutes(b);
    });
    times_ = std::move(clean);
}

bool Area::matches(const std::string& text) const {
    if (text.empty()) return true;
    if (name_.find(text) != std::string::npos) return true;
    return std::any_of(stops_.begin(), stops_.end(), [&](const std::string& s) { return s.find(text) != std::string::npos; });
}

std::string Area::nextDeparture(int minutesOfDay) const {
    for (const auto& t : times_)
        if (timeutil::scheduleMinutes(t) >= minutesOfDay) return t;
    return "";
}

json Area::toJson() const {
    return {{"id", id_}, {"name", name_}, {"etaMinutes", etaMinutes_}, {"stops", stops_}, {"times", times_}};
}

Area Area::fromJson(const json& j) {
    Area a;
    a.id_ = j.value("id", 0);
    a.name_ = j.value("name", "");
    a.etaMinutes_ = j.value("etaMinutes", 15);
    a.stops_ = j.value("stops", std::vector<std::string>{});
    a.times_ = j.value("times", std::vector<std::string>{});
    return a;
}

} // namespace ib
