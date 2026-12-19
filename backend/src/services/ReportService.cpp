#include "ib/services/ReportService.h"
#include "ib/storage/Database.h"

#include <algorithm>
#include <map>
#include <sstream>

namespace ib {

std::pair<Ms, Ms> ReportService::rangeFor(const std::string& key, Ms now) {
    Ms day = 24LL * 3600 * 1000;
    Ms today = timeutil::startOfLocalDay(now);
    if (key == "week") return {today - 6 * day, now};
    if (key == "month") return {today - 29 * day, now};
    if (key == "all") return {0, now};
    return {today, now};
}

json ReportService::report(Ms from, Ms to) const {
    struct LineStats { int requests = 0, trips = 0, students = 0; };
    std::map<int, LineStats> perLine;
    std::vector<int> perHour(24, 0);
    int requests = 0, trips = 0, cancelled = 0, students = 0;
    double waitSum = 0, travelSum = 0, delaySum = 0;
    int waitCount = 0, travelCount = 0;

    for (const auto& r : db_.requestLog) {
        if (r.at < from || r.at > to) continue;
        ++requests;
        ++perLine[r.areaId].requests;
        ++perHour[timeutil::localHour(r.at)];
    }
    for (const auto& t : db_.trips) {
        if (t.createdAt() < from || t.createdAt() > to) continue;
        if (t.status() == TripStatus::Cancelled) { ++cancelled; continue; }
        ++trips;
        ++perLine[t.areaId()].trips;
        if (t.departedAt() > 0) {
            int n = static_cast<int>(t.riders().size());
            students += n;
            perLine[t.areaId()].students += n;
            for (const auto& r : t.riders()) {
                waitSum += static_cast<double>(t.departedAt() - r.at) / 60000.0;
                ++waitCount;
            }
        }
        if (t.startedAt() > 0 && t.arrivedAt() > 0) {
            double travel = static_cast<double>(t.arrivedAt() - t.startedAt()) / 60000.0;
            travelSum += travel;
            delaySum += travel - t.etaMinutes();
            ++travelCount;
        }
    }

    json lines = json::array();
    for (const auto& [areaId, s] : perLine) {   // structured bindings (C++17)
        const Area* a = db_.areas.find(areaId);
        std::string name = a ? a->name() : "خط محذوف";
        lines.push_back({{"areaId", areaId}, {"name", name}, {"requests", s.requests}, {"trips", s.trips}, {"students", s.students}});
    }
    std::sort(lines.begin(), lines.end(), [](const json& a, const json& b) {
        return a["requests"].get<int>() > b["requests"].get<int>();
    });

    int peakHour = static_cast<int>(std::max_element(perHour.begin(), perHour.end()) - perHour.begin());
    auto round1 = [](double v) { return static_cast<double>(static_cast<long long>(v * 10 + (v >= 0 ? .5 : -.5))) / 10; };

    return {{"from", from}, {"to", to},
            {"totals", {{"requests", requests}, {"trips", trips}, {"cancelled", cancelled}, {"students", students},
                        {"avgWaitMinutes", waitCount ? round1(waitSum / waitCount) : 0.0},
                        {"avgTravelMinutes", travelCount ? round1(travelSum / travelCount) : 0.0},
                        {"avgDelayMinutes", travelCount ? round1(delaySum / travelCount) : 0.0},
                        {"peakHour", requests ? peakHour : -1},
                        {"activeLines", static_cast<int>(lines.size())}}},
            {"perLine", lines}, {"perHour", perHour}};
}

std::string ReportService::csvEscape(const std::string& v) {
    if (v.find_first_of(",\"\n\r") == std::string::npos) return v;
    std::string out = "\"";
    for (char c : v) {
        if (c == '"') out += '"';
        out += c;
    }
    return out + "\"";
}

std::string ReportService::exportCsv(Ms from, Ms to) const {
    json r = report(from, to);
    std::ostringstream os;
    os << "\xEF\xBB\xBF";  // UTF-8 BOM
    os << "تقرير إسراء باص,من " << timeutil::formatLocal(from) << ",إلى " << timeutil::formatLocal(to) << "\n\n";
    const auto& t = r["totals"];
    os << "عدد الطلبات," << t["requests"].get<int>() << "\n"
       << "عدد الرحلات," << t["trips"].get<int>() << "\n"
       << "رحلات ملغاة," << t["cancelled"].get<int>() << "\n"
       << "طلاب تم نقلهم," << t["students"].get<int>() << "\n"
       << "متوسط الانتظار (دقيقة)," << t["avgWaitMinutes"].get<double>() << "\n\n";

    os << "الخط,الطلبات,الرحلات,الطلاب\n";
    for (const auto& l : r["perLine"])
        os << csvEscape(l["name"].get<std::string>()) << ',' << l["requests"].get<int>() << ','
           << l["trips"].get<int>() << ',' << l["students"].get<int>() << "\n";

    os << "\nالساعة,عدد الطلبات\n";
    const auto& hours = r["perHour"];
    for (int h = 0; h < 24; ++h)
        if (hours[h].get<int>() > 0) os << h << ":00," << hours[h].get<int>() << "\n";

    os << "\nرقم الرحلة,الخط,الباص,السائق,الحالة,الطلاب,وقت الإرسال,وقت الانطلاق\n";
    for (const auto& trip : db_.trips) {
        if (trip.createdAt() < from || trip.createdAt() > to) continue;
        os << trip.id() << ',' << csvEscape(trip.areaName()) << ',' << csvEscape(trip.busNumber()) << ','
           << csvEscape(trip.driverName()) << ',' << csvEscape(arabicName(trip.status())) << ','
           << trip.riders().size() << ',' << timeutil::formatLocal(trip.createdAt()) << ','
           << (trip.departedAt() ? timeutil::formatLocal(trip.departedAt()) : "") << "\n";
    }
    return os.str();
}

} // namespace ib
