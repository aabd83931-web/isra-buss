/// @file Bus.h
/// @brief A bus: number, line name, seats, its driver and the lines it serves.
#pragma once
#include "../core/Json.h"

#include <string>
#include <vector>

namespace ib {

class Bus {
public:
    Bus() = default;
    Bus(int id, std::string number, int capacity);

    int id() const noexcept { return id_; }
    const std::string& number() const noexcept { return number_; }
    const std::string& line() const noexcept { return line_; }
    int capacity() const noexcept { return capacity_; }
    int driverId() const noexcept { return driverId_; }
    bool hasDriver() const noexcept { return driverId_ != 0; }
    const std::vector<int>& areaIds() const noexcept { return areaIds_; }
    bool serves(int areaId) const;

    void setId(int id) noexcept { id_ = id; }
    void setNumber(const std::string& number);
    void setLine(const std::string& line);
    void setCapacity(int seats);
    void setDriverId(int driverId) noexcept { driverId_ = driverId; }
    void setAreaIds(std::vector<int> ids);
    void removeArea(int areaId);

    json toJson() const;
    static Bus fromJson(const json& j);

private:
    int id_ = 0;
    std::string number_;
    std::string line_;
    int capacity_ = 40;
    int driverId_ = 0;
    std::vector<int> areaIds_;
};

} // namespace ib
