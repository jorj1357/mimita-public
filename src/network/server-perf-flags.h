#pragma once

#include <cstdlib>
#include <cstring>

// Phase flags for the server tick budget program.
//
// Phase 1 (catch-up cap + shared config watcher) ships enabled by default
// because the isolated dev-loop test harness cannot inject per-run environment.
// A value of 0/false/off in the environment disables a phase for A/B runs.
// Later phases add config-backed flags with the agreed default-off rollout.
namespace MimitaServerPerf {

inline bool envDisabled(const char* name)
{
    const char* value = std::getenv(name);
    if (!value || !value[0])
        return false;
    return value[0] == '0' || std::strcmp(value, "false") == 0 ||
           std::strcmp(value, "off") == 0;
}

inline bool catchupCapEnabled()
{
    static const bool enabled =
        !envDisabled("MIMITA_SERVER_TICK_CATCHUP_CAP");
    return enabled;
}

inline bool configWatcherEnabled()
{
    static const bool enabled =
        !envDisabled("MIMITA_SERVER_CONFIG_WATCHER");
    return enabled;
}

} // namespace MimitaServerPerf
