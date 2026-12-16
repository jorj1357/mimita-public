// C04 shared creative service: read-only evaluation/seek helpers plus C02
// native capability registration. Mutations all reuse CreativeKernel::submit.
#pragma once

#include <cstdint>
#include <string>

#include "creative/creative-property.h"

namespace MimitaCreative {

struct PropertyEvaluation {
    bool ok = false;
    std::string error;
    std::string value_json = "null";
    std::string target_id;
    std::string property;
    std::string type;
    std::string interpolation;
    std::int64_t time_us = 0;
    std::uint64_t revision = 0;
    std::string content_hash;
};

PropertyEvaluation evaluateProperty(const std::string& projectId,
                                    const std::string& targetId,
                                    const std::string& property,
                                    std::int64_t timeUs,
                                    const std::string& branchId = "main",
                                    const CustomInterpolationFn* custom = nullptr);

struct TimelineSeekResult {
    bool ok = false;
    std::string error;
    std::string project_id;
    std::string timeline_id;
    std::string track_id;
    std::string clip_id;
    std::int64_t timeline_us = 0;
    std::int64_t source_us = 0;
    std::int64_t output_frame = 0;
    std::string timeline_time;
    std::string source_time;
    std::string fps;
    bool has_remap = false;
    std::uint64_t revision = 0;
    std::string content_hash;
};

TimelineSeekResult seekTimeline(const std::string& projectId,
                                const std::string& timelineId,
                                std::int64_t timelineUs,
                                const std::string& trackId = "",
                                const std::string& fpsText = "24",
                                const std::string& branchId = "main");

// Registers the creative.* C02 native capability entries once per process.
void registerCreativeCapabilities();

} // namespace MimitaCreative
