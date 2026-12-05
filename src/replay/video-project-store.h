#pragma once

// Purpose: declare the bounded project operations used by the in-game video
// project command. Owner: video project store. Class: owner interface.

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace VideoProjectStore {

struct ReplayRange {
    std::string clipId;
    std::string sourceId;
    std::string trackId;
    std::string replayPath;
    std::uint64_t sourceInTick = 0;
    std::uint64_t sourceOutTick = 0;
    std::uint64_t startUs = 0;
};

bool queueCreate(const std::string& projectId, std::string& jobId,
                 std::string& error);
bool queueAddReplays(const std::string& projectId,
                     const std::string& trackId,
                     const std::vector<ReplayRange>& ranges,
                     std::string& jobId, std::string& error);
bool queueOpen(const std::string& projectId,
               std::optional<std::uint64_t> revision,
               std::string& jobId, std::string& error);
void rejectEdit(const std::string& projectId, const std::string& operation,
                const std::string& clipId, const std::string& reason);

} // namespace VideoProjectStore
