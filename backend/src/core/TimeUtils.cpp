#include "ib/core/TimeUtils.h"

#include <chrono>
#include <cstdio>
#include <ctime>

namespace ib::timeutil {

Ms nowMs() {
    using namespace std::chrono;
    return duration_cast<milliseconds>(system_clock::now().time_since_epoch()).count();
}

static std::tm toLocal(Ms t) {
    std::time_t secs = static_cast<std::time_t>(t / 1000);
    std::tm tm{};
#ifdef _WIN32
    localtime_s(&tm, &secs);
#else
    localtime_r(&secs, &tm);
#endif
    return tm;
}

std::string normalizeTime(const std::string& text) {
    int h = -1, m = -1;
    char extra = 0;
    // skip spaces around the text
    size_t b = text.find_first_not_of(" \t"), e = text.find_last_not_of(" \t");
    if (b == std::string::npos) return "";
    std::string t = text.substr(b, e - b + 1);
    if (std::sscanf(t.c_str(), "%d:%d%c", &h, &m, &extra) != 2) return "";
    if (h < 0 || h > 23 || m < 0 || m > 59) return "";
    char buf[8];
    std::snprintf(buf, sizeof(buf), "%02d:%02d", h, m);
    return buf;
}

int scheduleMinutes(const std::string& hhmm) {
    int h = 0, m = 0;
    if (std::sscanf(hhmm.c_str(), "%d:%d", &h, &m) != 2) return -1;
    if (h < 6) h += 12;  // 01:00 .. 05:59 are in the afternoon
    return h * 60 + m;
}

int localMinutesOfDay(Ms t) {
    std::tm tm = toLocal(t);
    return tm.tm_hour * 60 + tm.tm_min;
}

int localHour(Ms t) { return toLocal(t).tm_hour; }

Ms startOfLocalDay(Ms t) {
    std::tm tm = toLocal(t);
    tm.tm_hour = 0;
    tm.tm_min = 0;
    tm.tm_sec = 0;
    tm.tm_isdst = -1;
    return static_cast<Ms>(std::mktime(&tm)) * 1000;
}

std::string formatLocal(Ms t) {
    std::tm tm = toLocal(t);
    char buf[32];
    std::strftime(buf, sizeof(buf), "%Y-%m-%d %H:%M", &tm);
    return buf;
}

} // namespace ib::timeutil
