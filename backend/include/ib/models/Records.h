/// @file Records.h
/// @brief Small value types (plain structs): a student request, a request history
///        record (for reports) and an activity-log entry.
#pragma once
#include "../core/Json.h"
#include "../core/TimeUtils.h"

#include <string>

namespace ib {

/// A student pressed "أحتاج باص". The student has no account: the phone is identified
/// by a random device id stored in the browser.
struct StudentRequest {
    std::string device;
    int areaId = 0;
    Ms at = 0;
};
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE_WITH_DEFAULT(StudentRequest, device, areaId, at)

/// History of every request, used for statistics.
struct RequestRecord {
    int areaId = 0;
    Ms at = 0;
};
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE_WITH_DEFAULT(RequestRecord, areaId, at)

/// One line of the activity log shown to the transport manager.
struct ActivityEvent {
    Ms at = 0;
    std::string actor;   ///< who did it ("مسؤول الحركة", driver name, "النظام")
    std::string type;    ///< dispatch, start, arrive, depart, complete, cancel, edit ...
    std::string text;    ///< human readable Arabic description
};
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE_WITH_DEFAULT(ActivityEvent, at, actor, type, text)

/// Global settings of the system.
struct Settings {
    int waitMinutes = 10;  ///< automatic waiting time when the bus arrives
};
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE_WITH_DEFAULT(Settings, waitMinutes)

} // namespace ib
