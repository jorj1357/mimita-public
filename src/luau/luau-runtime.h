#pragma once

#include <cstddef>
#include <cstdint>
#include <string>

namespace LuauRuntime {

struct RunResult {
    bool succeeded = false;
    std::string message;
    std::size_t memoryBytes = 0;
    std::uint64_t safepoints = 0;
};

RunResult execute(const std::string& source,
                  std::size_t memoryLimitBytes = 8 * 1024 * 1024,
                  std::uint64_t safepointLimit = 100000);

} // namespace LuauRuntime
