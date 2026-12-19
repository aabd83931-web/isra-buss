/// @file Json.h
/// @brief Single place that includes nlohmann/json and defines the alias used everywhere.
#pragma once
#include "../../../third_party/json.hpp"

namespace ib {
using json = nlohmann::json;
}
