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

// C01 creative kernel bridge: synchronous entry points that reuse this store's
// validation, canonical content hash, immutable revision files and replay
// metadata verification. They do not replace the queued host-job API.
bool createProjectSync(const std::string& projectId,
                       std::string& contentHash,
                       std::uint64_t& revision,
                       std::string& error);
bool prepareReplayImportSync(const ReplayRange& range,
                             std::string& sourceJson,
                             std::string& clipJson,
                             std::string& error);
bool validateDocumentSync(const std::string& projectId,
                          const std::string& documentJson,
                          std::string& contentHash,
                          std::string& error);
bool saveDocumentSync(const std::string& projectId,
                      const std::string& documentJson,
                      std::uint64_t revision,
                      std::string& contentHash,
                      std::string& documentJsonOut,
                      std::string& error);
bool loadDocumentSync(const std::string& projectId,
                      std::optional<std::uint64_t> revision,
                      std::string& documentJson,
                      std::uint64_t& revisionOut,
                      std::string& contentHash,
                      std::string& error);

} // namespace VideoProjectStore
