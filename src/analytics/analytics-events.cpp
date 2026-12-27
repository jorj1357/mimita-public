// Owner rule R-ANALYTICS-PRIVACY-01
#include "analytics/analytics-events.h"

#include <array>
#include <utility>

namespace {

using EventCategory = std::pair<const char*, const char*>;

constexpr std::array<EventCategory, 1> kEvents{{
    {"crash_detected", "errors"},
}};

}

const char* AnalyticsEvents::categoryFor(const std::string& eventName)
{
    for (const auto& entry : kEvents)
        if (eventName == entry.first)
            return entry.second;
    return "custom";
}

bool AnalyticsEvents::isKnown(const std::string& eventName)
{
    for (const auto& entry : kEvents)
        if (eventName == entry.first)
            return true;
    return false;
}
