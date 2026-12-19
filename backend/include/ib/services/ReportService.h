/// @file ReportService.h
/// @brief Statistics for the transport manager and CSV export (opens in Excel).
#pragma once
#include "../core/Json.h"
#include "../core/TimeUtils.h"

#include <string>

namespace ib {

class Database;

class ReportService {
public:
    explicit ReportService(const Database& db) : db_(db) {}

    /// Time range from a keyword: "today", "week" (last 7 days), "month" (last 30 days), "all".
    static std::pair<Ms, Ms> rangeFor(const std::string& key, Ms now);

    json report(Ms from, Ms to) const;
    /// CSV with a UTF-8 BOM so Excel shows Arabic correctly.
    std::string exportCsv(Ms from, Ms to) const;

    static std::string csvEscape(const std::string& value);

private:
    const Database& db_;
};

} // namespace ib
