// C09 creative video compositor, effect registry, media inventory, background
// export and portable project package. Reuses C01/C04 state/time/keyframes,
// C05/C06 scene schema, C03 Luau operation submissions and the existing audio,
// notification, host-job and external-FFmpeg process conventions.
#pragma once

#include <cstdint>
#include <string>

#include <nlohmann/json.hpp>

namespace MimitaCreative {

struct VideoExportOptions {
    int width = 0;               // 0 = project composition width
    int height = 0;              // 0 = project composition height
    std::string fps;             // empty = project fps; rational string e.g. "30"
    std::string container;       // empty = infer from output path (mp4/mov)
    std::string outputPath;      // required
    int crf = 23;
    int audioBitrateKbps = 192;
    bool includeAudio = true;
};

struct VideoPreviewOptions {
    int width = 0;
    int height = 0;
    std::string outputPath;      // optional PNG path
};

// Background export lifecycle. Only one C09 render job may be active at a time.
bool startVideoExport(const std::string& projectId,
                      const VideoExportOptions& options,
                      std::string& jobId, std::string& error);
// Called once per engine frame on the main thread. Emits bounded progress,
// completion/failure events and the completion notification.
void pollVideoExport();
bool videoExportActive();
nlohmann::json videoExportStatus();
bool cancelVideoExport(std::string& error);

// Shared preview evaluator. Renders composition at exact timeline time through
// the same renderCompositionFrame used by export, writes PNG, emits
// creative.render.preview, and returns pixel metadata.
bool renderVideoPreview(const std::string& projectId, std::int64_t timelineUs,
                        const VideoPreviewOptions& options,
                        nlohmann::json& result, std::string& error);

// Content-probed media inventory (images, WAV, verified C05 schema-v2
// recordings, portable package).
bool probeVideoMedia(const std::string& path, nlohmann::json& inventory,
                     std::string& reasonCode, std::string& error);

// Non-blocking C07 inline preview interface. requestReplayPreviewFrame queues
// one real 3D provider/compositor PNG job through the background host job
// service and returns immediately; pollReplayPreviewFrame never blocks the
// editor frame thread. outPngPath is stable under replays/exports/_previews.
// Poll result contains ready/ok/path/width/height/provider metadata + image
// metrics (non_black_pixels, distinct_colors, mean_luma, frame_sha256). On
// provider failure result.ok=false with explicit error_code/error and no
// placeholder image is ever written.
bool requestReplayPreviewFrame(const std::string& projectId,
                               std::int64_t timelineUs,
                               int width, int height,
                               std::uint64_t& outRequestId,
                               std::string& outPngPath,
                               nlohmann::json* outQueuedMeta,
                               std::string& error);
// C07 native host wrapper signature: returns pending/ready metadata directly.
bool requestReplayPreviewFrame(const std::string& projectId,
                               std::int64_t timelineUs,
                               int width, int height,
                               std::uint64_t& outRequestId,
                               nlohmann::json& outResult,
                               std::string& error);
bool pollReplayPreviewFrame(std::uint64_t requestId,
                            nlohmann::json& outResult,
                            std::string& error);
nlohmann::json previewSchedulerStatus();
std::uint64_t latestReplayPreviewRequestId();
void stopReplayPreviewProvider();

// Portable project package (single JSON file with embedded hashed assets).
bool packageVideoProject(const std::string& projectId,
                         const std::string& packagePath,
                         nlohmann::json& result, std::string& error);
bool importVideoProjectPackage(const std::string& packagePath,
                               const std::string& newProjectId,
                               nlohmann::json& result, std::string& error);
bool verifyVideoProjectPackageRoundTrip(const std::string& sourceProjectId,
                                        const std::string& importedProjectId,
                                        std::int64_t sampleTimeUs,
                                        nlohmann::json& result,
                                        std::string& error);

// Opens the last successful export containing folder/file using the Windows
// shell. Command and notification action both call this helper.
bool openVideoExportOutput(const std::string& projectId,
                           const std::string& mode, bool dryRun,
                           nlohmann::json& result, std::string& error);

// C02 native capabilities and console commands.
void registerCreativeVideoCapabilities();
void registerCreativeVideoCommands();

} // namespace MimitaCreative
