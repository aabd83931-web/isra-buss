/// @file TimeUtils.h
/// @brief Time helpers (epoch milliseconds, local time, schedule times like "06:45").
#pragma once
#include <string>

namespace ib {

using Ms = long long;  ///< milliseconds since the Unix epoch

namespace timeutil {

/// Current time in epoch milliseconds.
Ms nowMs();

/// Normalises "6:45" -> "06:45". Returns an empty string when the text is not a valid time.
std::string normalizeTime(const std::string& text);

/// Minutes from midnight of a time written like the university schedule:
/// 06:00-11:59 are morning, 12:00-05:59 are afternoon (01:00 = 13:00).
int scheduleMinutes(const std::string& hhmm);

/// Minutes since local midnight for an epoch time.
int localMinutesOfDay(Ms t);

/// Local hour (0-23) of an epoch time.
int localHour(Ms t);

/// Local midnight (start of day) of an epoch time, in epoch ms.
Ms startOfLocalDay(Ms t);

/// "2026-12-18 08:15" in local time.
std::string formatLocal(Ms t);

} // namespace timeutil
} // namespace ib
