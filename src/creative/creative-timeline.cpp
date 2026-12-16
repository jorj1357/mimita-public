// C04 shared creative timeline model implementation.
#include "creative/creative-timeline.h"

#include <algorithm>
#include <set>

#include "worldproject/world-project-sha256.h"

namespace MimitaCreative {

namespace {

void setError(std::string* error, const std::string& message)
{
    if (error) *error = message;
}

nlohmann::json clipToJson(const TimelineClip& clip)
{
    return {
        {"id", clip.id},
        {"track_id", clip.track_id},
        {"source_start_us", clip.source_start_us},
        {"source_end_us", clip.source_end_us},
        {"timeline_start_us", clip.timeline_start_us},
        {"timeline_end_us", clip.timeline_end_us},
    };
}

bool clipFromJson(const nlohmann::json& json, TimelineClip& out,
                  std::string* error)
{
    if (!json.is_object()) {
        setError(error, "clip must be an object");
        return false;
    }
    TimelineClip clip;
    clip.id = json.value("id", std::string());
    clip.track_id = json.value("track_id", std::string());
    if (!json.contains("source_start_us") || !json["source_start_us"].is_number_integer() ||
        !json.contains("source_end_us") || !json["source_end_us"].is_number_integer() ||
        !json.contains("timeline_start_us") || !json["timeline_start_us"].is_number_integer() ||
        !json.contains("timeline_end_us") || !json["timeline_end_us"].is_number_integer()) {
        setError(error, "clip time fields must be integers");
        return false;
    }
    clip.source_start_us = json["source_start_us"].get<std::int64_t>();
    clip.source_end_us = json["source_end_us"].get<std::int64_t>();
    clip.timeline_start_us = json["timeline_start_us"].get<std::int64_t>();
    clip.timeline_end_us = json["timeline_end_us"].get<std::int64_t>();
    out = clip;
    return true;
}

nlohmann::json markerToJson(const TimelineMarker& marker)
{
    return {{"id", marker.id}, {"time_us", marker.time_us}, {"label", marker.label}};
}

bool validateClipFields(const TimelineClip& clip, std::string* error)
{
    if (clip.id.empty()) {
        setError(error, "clip id must not be empty");
        return false;
    }
    if (clip.track_id.empty()) {
        setError(error, "clip track_id must not be empty");
        return false;
    }
    if (clip.source_end_us <= clip.source_start_us) {
        setError(error, "clip source range must be positive");
        return false;
    }
    if (clip.timeline_end_us <= clip.timeline_start_us) {
        setError(error, "clip timeline range must be positive");
        return false;
    }
    if (clip.timeline_start_us < 0) {
        setError(error, "clip timeline_start_us must be non-negative");
        return false;
    }
    return true;
}

} // namespace

bool TimelineDocument::validate(std::string* error) const
{
    std::set<std::string> trackIds;
    std::set<std::string> clipIds;
    for (const auto& track : tracks) {
        if (track.id.empty()) {
            setError(error, "track id must not be empty");
            return false;
        }
        if (track.kind.empty()) {
            setError(error, "track kind must not be empty");
            return false;
        }
        if (!trackIds.insert(track.id).second) {
            setError(error, "duplicate track id: " + track.id);
            return false;
        }
        std::int64_t previousEnd = 0;
        bool hasPrevious = false;
        for (const auto& clip : track.clips) {
            if (!validateClipFields(clip, error)) return false;
            if (clip.track_id != track.id) {
                setError(error, "clip track_id does not match parent track");
                return false;
            }
            if (!clipIds.insert(clip.id).second) {
                setError(error, "duplicate clip id: " + clip.id);
                return false;
            }
            if (hasPrevious && clip.timeline_start_us < previousEnd) {
                setError(error, "clips overlap on track " + track.id);
                return false;
            }
            previousEnd = clip.timeline_end_us;
            hasPrevious = true;
        }
        for (const auto& property : track.properties) {
            if (!property.validate(error)) return false;
            if (property.target_id.empty()) {
                setError(error, "property track target_id must not be empty");
                return false;
            }
        }
    }
    std::set<std::string> markerIds;
    for (const auto& marker : markers) {
        if (marker.id.empty()) {
            setError(error, "marker id must not be empty");
            return false;
        }
        if (!markerIds.insert(marker.id).second) {
            setError(error, "duplicate marker id: " + marker.id);
            return false;
        }
        if (marker.time_us < 0) {
            setError(error, "marker time_us must be non-negative");
            return false;
        }
    }
    return true;
}

nlohmann::json TimelineDocument::toJson() const
{
    nlohmann::json out;
    out["schema_version"] = schema_version;
    out["timeline_id"] = timeline_id;
    out["tracks"] = nlohmann::json::array();
    for (const auto& track : tracks) {
        nlohmann::json trackJson;
        trackJson["id"] = track.id;
        trackJson["kind"] = track.kind;
        trackJson["clips"] = nlohmann::json::array();
        for (const auto& clip : track.clips)
            trackJson["clips"].push_back(clipToJson(clip));
        trackJson["properties"] = nlohmann::json::array();
        for (const auto& property : track.properties)
            trackJson["properties"].push_back(property.toJson());
        out["tracks"].push_back(std::move(trackJson));
    }
    out["markers"] = nlohmann::json::array();
    for (const auto& marker : markers)
        out["markers"].push_back(markerToJson(marker));
    return out;
}

bool TimelineDocument::fromJson(const nlohmann::json& json, TimelineDocument& out,
                                std::string* error)
{
    if (!json.is_object()) {
        setError(error, "timeline document must be an object");
        return false;
    }
    TimelineDocument result;
    result.schema_version = json.value("schema_version", 1);
    result.timeline_id = json.value("timeline_id", std::string());
    if (json.contains("tracks")) {
        if (!json["tracks"].is_array()) {
            setError(error, "timeline tracks must be an array");
            return false;
        }
        for (const auto& trackItem : json["tracks"]) {
            if (!trackItem.is_object()) {
                setError(error, "timeline track must be an object");
                return false;
            }
            TimelineTrack track;
            track.id = trackItem.value("id", std::string());
            track.kind = trackItem.value("kind", std::string("generic"));
            if (trackItem.contains("clips")) {
                if (!trackItem["clips"].is_array()) {
                    setError(error, "timeline clips must be an array");
                    return false;
                }
                for (const auto& clipItem : trackItem["clips"]) {
                    TimelineClip clip;
                    if (!clipFromJson(clipItem, clip, error)) return false;
                    track.clips.push_back(std::move(clip));
                }
            }
            if (trackItem.contains("properties")) {
                if (!trackItem["properties"].is_array()) {
                    setError(error, "timeline properties must be an array");
                    return false;
                }
                for (const auto& propertyItem : trackItem["properties"]) {
                    PropertyTrack property;
                    if (!PropertyTrack::fromJson(propertyItem, property, error))
                        return false;
                    track.properties.push_back(std::move(property));
                }
            }
            result.tracks.push_back(std::move(track));
        }
    }
    if (json.contains("markers")) {
        if (!json["markers"].is_array()) {
            setError(error, "timeline markers must be an array");
            return false;
        }
        for (const auto& markerItem : json["markers"]) {
            if (!markerItem.is_object()) {
                setError(error, "timeline marker must be an object");
                return false;
            }
            TimelineMarker marker;
            marker.id = markerItem.value("id", std::string());
            marker.time_us = markerItem.value("time_us", std::int64_t(0));
            marker.label = markerItem.value("label", std::string());
            result.markers.push_back(std::move(marker));
        }
    }
    if (!result.validate(error)) return false;
    out = std::move(result);
    return true;
}

std::string TimelineDocument::canonicalHash() const
{
    return MimitaWorldProject::sha256Hex(toJson().dump());
}

TimelineTrack* TimelineDocument::findTrack(const std::string& id)
{
    for (auto& track : tracks)
        if (track.id == id) return &track;
    return nullptr;
}

const TimelineTrack* TimelineDocument::findTrack(const std::string& id) const
{
    for (const auto& track : tracks)
        if (track.id == id) return &track;
    return nullptr;
}

TimelineClip* TimelineDocument::findClip(const std::string& id,
                                         TimelineTrack** owner)
{
    for (auto& track : tracks) {
        for (auto& clip : track.clips) {
            if (clip.id == id) {
                if (owner) *owner = &track;
                return &clip;
            }
        }
    }
    return nullptr;
}

const TimelineClip* TimelineDocument::findClip(const std::string& id) const
{
    for (const auto& track : tracks)
        for (const auto& clip : track.clips)
            if (clip.id == id) return &clip;
    return nullptr;
}

TimelineMarker* TimelineDocument::findMarker(const std::string& id)
{
    for (auto& marker : markers)
        if (marker.id == id) return &marker;
    return nullptr;
}

bool insertTimelineClip(TimelineDocument& document, const std::string& trackId,
                        const TimelineClip& clip, std::string* error)
{
    if (!document.findTrack(trackId)) {
        setError(error, "target track not found: " + trackId);
        return false;
    }
    TimelineDocument candidate = document;
    TimelineTrack* track = candidate.findTrack(trackId);
    TimelineClip copy = clip;
    copy.track_id = trackId;
    if (!validateClipFields(copy, error)) return false;
    if (candidate.findClip(copy.id)) {
        setError(error, "duplicate clip id: " + copy.id);
        return false;
    }
    track->clips.push_back(copy);
    std::sort(track->clips.begin(), track->clips.end(),
              [](const TimelineClip& a, const TimelineClip& b) {
                  if (a.timeline_start_us != b.timeline_start_us)
                      return a.timeline_start_us < b.timeline_start_us;
                  return a.id < b.id;
              });
    if (!candidate.validate(error)) return false;
    document = std::move(candidate);
    return true;
}

bool deleteTimelineClip(TimelineDocument& document, const std::string& clipId,
                        RippleMode ripple, std::string* error)
{
    TimelineDocument candidate = document;
    TimelineTrack* owner = nullptr;
    TimelineClip* clip = candidate.findClip(clipId, &owner);
    if (!clip || !owner) {
        setError(error, "clip not found: " + clipId);
        return false;
    }
    const std::int64_t removedStart = clip->timeline_start_us;
    const std::int64_t duration = clip->timeline_end_us - clip->timeline_start_us;
    owner->clips.erase(
        std::remove_if(owner->clips.begin(), owner->clips.end(),
                       [&](const TimelineClip& item) { return item.id == clipId; }),
        owner->clips.end());
    if (ripple == RippleMode::CloseGap) {
        for (auto& item : owner->clips) {
            if (item.timeline_start_us >= removedStart) {
                item.timeline_start_us = std::max<std::int64_t>(
                    0, item.timeline_start_us - duration);
                item.timeline_end_us = item.timeline_start_us +
                                       (item.source_end_us - item.source_start_us);
            }
        }
    }
    if (!candidate.validate(error)) return false;
    document = std::move(candidate);
    return true;
}

bool moveTimelineClip(TimelineDocument& document, const std::string& clipId,
                      std::int64_t newTimelineStartUs, std::string* error)
{
    if (newTimelineStartUs < 0) {
        setError(error, "new clip timeline_start_us must be non-negative");
        return false;
    }
    TimelineDocument candidate = document;
    TimelineTrack* owner = nullptr;
    TimelineClip* clip = candidate.findClip(clipId, &owner);
    if (!clip || !owner) {
        setError(error, "clip not found: " + clipId);
        return false;
    }
    const std::int64_t duration = clip->timeline_end_us - clip->timeline_start_us;
    const std::int64_t newEnd = newTimelineStartUs + duration;
    for (const auto& other : owner->clips) {
        if (other.id == clipId) continue;
        if (newTimelineStartUs < other.timeline_end_us &&
            newEnd > other.timeline_start_us) {
            setError(error, "moved clip overlaps another clip on the track");
            return false;
        }
    }
    clip->timeline_start_us = newTimelineStartUs;
    clip->timeline_end_us = newEnd;
    std::sort(owner->clips.begin(), owner->clips.end(),
              [](const TimelineClip& a, const TimelineClip& b) {
                  if (a.timeline_start_us != b.timeline_start_us)
                      return a.timeline_start_us < b.timeline_start_us;
                  return a.id < b.id;
              });
    if (!candidate.validate(error)) return false;
    document = std::move(candidate);
    return true;
}

bool copyTimelineClip(const TimelineDocument& document, const std::string& clipId,
                      nlohmann::json& outClipboard, std::string* error)
{
    const TimelineClip* clip = document.findClip(clipId);
    if (!clip) {
        setError(error, "clip not found: " + clipId);
        return false;
    }
    outClipboard = {
        {"schema_version", 1},
        {"timeline_id", document.timeline_id},
        {"clip", clipToJson(*clip)},
    };
    return true;
}

bool pasteTimelineClip(TimelineDocument& document, const std::string& trackId,
                       const nlohmann::json& clipboard,
                       std::int64_t timeOffsetUs, std::string& outNewClipId,
                       std::string* error)
{
    if (!clipboard.is_object() || !clipboard.contains("clip")) {
        setError(error, "invalid clip clipboard payload");
        return false;
    }
    TimelineClip clip;
    if (!clipFromJson(clipboard["clip"], clip, error)) return false;
    const std::int64_t duration = clip.timeline_end_us - clip.timeline_start_us;
    clip.track_id = trackId;
    clip.timeline_start_us += timeOffsetUs;
    clip.timeline_end_us = clip.timeline_start_us + duration;
    const std::string base = clip.id + "_paste";
    std::string candidateId = base;
    int suffix = 2;
    while (document.findClip(candidateId))
        candidateId = base + "_" + std::to_string(suffix++);
    clip.id = candidateId;
    if (!insertTimelineClip(document, trackId, clip, error)) return false;
    outNewClipId = candidateId;
    return true;
}

bool insertTimelineMarker(TimelineDocument& document, const TimelineMarker& marker,
                          std::string* error)
{
    TimelineDocument candidate = document;
    for (const auto& existing : candidate.markers) {
        if (existing.id == marker.id) {
            setError(error, "duplicate marker id: " + marker.id);
            return false;
        }
    }
    candidate.markers.push_back(marker);
    std::sort(candidate.markers.begin(), candidate.markers.end(),
              [](const TimelineMarker& a, const TimelineMarker& b) {
                  if (a.time_us != b.time_us) return a.time_us < b.time_us;
                  return a.id < b.id;
              });
    if (!candidate.validate(error)) return false;
    document = std::move(candidate);
    return true;
}

bool deleteTimelineMarker(TimelineDocument& document, const std::string& markerId,
                          std::string* error)
{
    TimelineDocument candidate = document;
    const auto before = candidate.markers.size();
    candidate.markers.erase(
        std::remove_if(candidate.markers.begin(), candidate.markers.end(),
                       [&](const TimelineMarker& marker) {
                           return marker.id == markerId;
                       }),
        candidate.markers.end());
    if (candidate.markers.size() == before) {
        setError(error, "marker not found: " + markerId);
        return false;
    }
    if (!candidate.validate(error)) return false;
    document = std::move(candidate);
    return true;
}

bool moveTimelineMarker(TimelineDocument& document, const std::string& markerId,
                        std::int64_t newTimeUs, std::string* error)
{
    if (newTimeUs < 0) {
        setError(error, "marker time_us must be non-negative");
        return false;
    }
    TimelineDocument candidate = document;
    TimelineMarker* marker = candidate.findMarker(markerId);
    if (!marker) {
        setError(error, "marker not found: " + markerId);
        return false;
    }
    marker->time_us = newTimeUs;
    std::sort(candidate.markers.begin(), candidate.markers.end(),
              [](const TimelineMarker& a, const TimelineMarker& b) {
                  if (a.time_us != b.time_us) return a.time_us < b.time_us;
                  return a.id < b.id;
              });
    if (!candidate.validate(error)) return false;
    document = std::move(candidate);
    return true;
}

bool timelineToSourceTime(const TimelineDocument& document,
                          const std::string& trackId, std::int64_t timelineUs,
                          std::int64_t& outSourceUs, std::string* error)
{
    const TimelineTrack* track = document.findTrack(trackId);
    if (!track) {
        setError(error, "track not found: " + trackId);
        return false;
    }
    const TimelineClip* found = nullptr;
    for (const auto& clip : track->clips) {
        if (timelineUs >= clip.timeline_start_us &&
            timelineUs < clip.timeline_end_us) {
            found = &clip;
            break;
        }
        if (timelineUs == clip.timeline_end_us) found = &clip;
    }
    if (!found) {
        setError(error, "no clip covers timeline position " +
                            std::to_string(timelineUs));
        return false;
    }
    outSourceUs = found->source_start_us +
                  (timelineUs - found->timeline_start_us);
    return true;
}

void selectTimelineClip(TimelineViewState& view, const std::string& trackId,
                        const std::string& clipId)
{
    view.selection.track_id = trackId;
    view.selection.clip_id = clipId;
    view.selection.keyframe_id.clear();
    view.selection.selected_clip_ids = {clipId};
}

void clearTimelineSelection(TimelineViewState& view)
{
    view.selection = TimelineSelection{};
}

} // namespace MimitaCreative
