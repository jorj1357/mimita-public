#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace LuauRuntime {

struct RunResult {
    bool succeeded = false;
    std::string message;
    std::size_t memoryBytes = 0;
    std::uint64_t safepoints = 0;
};

// Empty `capabilities` is default-deny for every creative.* binding; the
// caller must grant an explicit list ("creative.submit" or "creative.*").
RunResult execute(const std::string& source,
                  std::size_t memoryLimitBytes = 8 * 1024 * 1024,
                  std::uint64_t safepointLimit = 100000,
                  const std::string& context = "luau_eval",
                  const std::vector<std::string>& capabilities = {});

} // namespace LuauRuntime
