// C04 shared creative timeline model: tracks, clips, markers and local view
// state, reusing the shared property/keyframe model per track. Durable edits
// are deterministic model primitives for the C01 operation applier; selection,
// playhead, zoom and active tool are explicit non-durable view state.
#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "creative/creative-property.h"

namespace MimitaCreative {

struct TimelineClip {
    std::string id;
    std::string track_id;
    std::int64_t source_start_us = 0;
    std::int64_t source_end_us = 0;
    std::int64_t timeline_start_us = 0;
    std::int64_t timeline_end_us = 0;
};

struct TimelineTrack {
    std::string id;
    std::string kind = "generic";
    std::vector<TimelineClip> clips;
    // Shared property/keyframe tracks attached to this timeline track, for
    // example camera position/rotation, clip opacity or audio automation.
    std::vector<PropertyTrack> properties;
};

struct TimelineMarker {
    std::string id;
    std::int64_t time_us = 0;
    std::string label;
};

struct TimelineSelection {
    std::string track_id;
    std::string clip_id;
    std::string keyframe_id;
    std::vector<std::string> selected_clip_ids;
};

// Local presentation state only. Never persisted in durable project state or
// included in canonical hash.
struct TimelineViewState {
    double zoom = 1.0;
    std::int64_t playhead_us = 0;
    std::string active_tool = "select";
    TimelineSelection selection;
};

enum class RippleMode {
    None,
    CloseGap,
};

struct TimelineDocument {
    int schema_version = 1;
    std::string timeline_id;
    std::vector<TimelineTrack> tracks;
    std::vector<TimelineMarker> markers;

    bool validate(std::string* error = nullptr) const;
    nlohmann::json toJson() const;
    static bool fromJson(const nlohmann::json& json, TimelineDocument& out,
                         std::string* error = nullptr);
    std::string canonicalHash() const;

    TimelineTrack* findTrack(const std::string& id);
    const TimelineTrack* findTrack(const std::string& id) const;
    TimelineClip* findClip(const std::string& id, TimelineTrack** owner = nullptr);
    const TimelineClip* findClip(const std::string& id) const;
    TimelineMarker* findMarker(const std::string& id);
};

bool insertTimelineClip(TimelineDocument& document, const std::string& trackId,
                        const TimelineClip& clip, std::string* error = nullptr);
bool deleteTimelineClip(TimelineDocument& document, const std::string& clipId,
                        RippleMode ripple = RippleMode::None,
                        std::string* error = nullptr);
bool moveTimelineClip(TimelineDocument& document, const std::string& clipId,
                      std::int64_t newTimelineStartUs,
                      std::string* error = nullptr);
bool copyTimelineClip(const TimelineDocument& document, const std::string& clipId,
                      nlohmann::json& outClipboard,
                      std::string* error = nullptr);
bool pasteTimelineClip(TimelineDocument& document, const std::string& trackId,
                       const nlohmann::json& clipboard,
                       std::int64_t timeOffsetUs, std::string& outNewClipId,
                       std::string* error = nullptr);
bool insertTimelineMarker(TimelineDocument& document, const TimelineMarker& marker,
                          std::string* error = nullptr);
bool deleteTimelineMarker(TimelineDocument& document, const std::string& markerId,
                          std::string* error = nullptr);
bool moveTimelineMarker(TimelineDocument& document, const std::string& markerId,
                        std::int64_t newTimeUs, std::string* error = nullptr);

// Map a timeline position inside a track's clip to source time (linear 1:1
// within a clip until an explicit TimeRemap is attached by a later caller).
bool timelineToSourceTime(const TimelineDocument& document,
                          const std::string& trackId, std::int64_t timelineUs,
                          std::int64_t& outSourceUs,
                          std::string* error = nullptr);

void selectTimelineClip(TimelineViewState& view, const std::string& trackId,
                        const std::string& clipId);
void clearTimelineSelection(TimelineViewState& view);

} // namespace MimitaCreative
