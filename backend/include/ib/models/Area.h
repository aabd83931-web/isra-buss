/// @file Area.h
/// @brief A bus line / area (خط): name, route stops, departure times and ETA.
#pragma once
#include "../core/Json.h"

#include <string>
#include <vector>

namespace ib {

class Area {
public:
    static constexpr int kMaxStops = 40;
    static constexpr int kMaxTimes = 30;

    Area() = default;
    Area(int id, std::string name, int etaMinutes = 15,
         std::vector<std::string> stops = {}, std::vector<std::string> times = {});

    int id() const noexcept { return id_; }
    const std::string& name() const noexcept { return name_; }
    int etaMinutes() const noexcept { return etaMinutes_; }
    const std::vector<std::string>& stops() const noexcept { return stops_; }
    const std::vector<std::string>& times() const noexcept { return times_; }

    // setters validate their input and throw ValidationError
    void setId(int id) noexcept { id_ = id; }
    void setName(const std::string& name);
    void setEtaMinutes(int minutes);
    void setStops(const std::vector<std::string>& stops);
    void setTimes(const std::vector<std::string>& times);  ///< accepts "6:45", stores "06:45"

    /// true when the name or one of the stops contains `text`
    bool matches(const std::string& text) const;

    /// next scheduled departure at/after `minutesOfDay` ("" when none left today)
    std::string nextDeparture(int minutesOfDay) const;

    json toJson() const;
    static Area fromJson(const json& j);

private:
    int id_ = 0;
    std::string name_;
    int etaMinutes_ = 15;
    std::vector<std::string> stops_;
    std::vector<std::string> times_;
};

} // namespace ib
