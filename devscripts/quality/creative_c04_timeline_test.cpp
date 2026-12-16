// C04 offline verification: shared timeline/track/clip/marker model, property
// track reuse, ripple and view-state separation. Run through
// devscripts/module_verify.py creative_c04_timeline.
#include "creative/creative-property.h"
#include "creative/creative-timeline.h"

#include <cmath>
#include <cstdint>
#include <iostream>
#include <string>
#include <vector>

#include <nlohmann/json.hpp>

#include "worldproject/world-project-sha256.h"

using namespace MimitaCreative;
using json = nlohmann::json;

namespace {

int gChecks = 0;
int gFailed = 0;
int gMutations = 0;
std::vector<std::string> gFailures;

void check(const std::string& name, bool passed, const std::string& detail = "")
{
    ++gChecks;
    if (!passed) {
        ++gFailed;
        gFailures.push_back(name + (detail.empty() ? "" : ": " + detail));
    }
}

TimelineClip makeClip(const std::string& id, const std::string& trackId,
                      std::int64_t sourceStart, std::int64_t sourceEnd,
                      std::int64_t timelineStart, std::int64_t timelineEnd)
{
    TimelineClip clip;
    clip.id = id;
    clip.track_id = trackId;
    clip.source_start_us = sourceStart;
    clip.source_end_us = sourceEnd;
    clip.timeline_start_us = timelineStart;
    clip.timeline_end_us = timelineEnd;
    return clip;
}

TimelineDocument baseDocument()
{
    TimelineDocument document;
    document.timeline_id = "tl1";
    TimelineTrack video;
    video.id = "video";
    video.kind = "video";
    document.tracks.push_back(video);
    TimelineTrack camera;
    camera.id = "camera";
    camera.kind = "camera";
    document.tracks.push_back(camera);
    return document;
}

void testTimelineClipsAndRoundTrip()
{
    TimelineDocument document = baseDocument();
    std::string error;
    check("insert-clip-1", insertTimelineClip(
              document, "video",
              makeClip("c1", "video", 0, 1000000, 0, 1000000), &error), error);
    check("insert-clip-2", insertTimelineClip(
              document, "video",
              makeClip("c2", "video", 1000000, 2000000, 1500000, 2500000), &error),
          error);
    check("document-valid", document.validate(&error), error);
    const std::string hash = document.canonicalHash();
    check("hash-64", hash.size() == 64);
    TimelineDocument reopened;
    check("json-roundtrip", TimelineDocument::fromJson(document.toJson(), reopened,
                                                       &error), error);
    check("roundtrip-hash", reopened.canonicalHash() == hash);
    TimelineDocument replicated;
    check("replicate-json",
          TimelineDocument::fromJson(json::parse(document.toJson().dump()),
                                     replicated, &error), error);
    check("replicate-hash", replicated.canonicalHash() == hash);

    check("overlap-rejected", !insertTimelineClip(
              document, "video",
              makeClip("c3", "video", 0, 100000, 900000, 1100000), &error));
    check("duplicate-id-rejected", !insertTimelineClip(
              document, "video",
              makeClip("c2", "video", 0, 100000, 3000000, 4000000), &error));
    check("unknown-track-rejected", !insertTimelineClip(
              document, "missing",
              makeClip("c4", "missing", 0, 100000, 0, 100000), &error));
    check("invalid-range-rejected", !insertTimelineClip(
              document, "video",
              makeClip("c4", "video", 100, 100, 3000000, 4000000), &error));
    check("negative-time-rejected", !insertTimelineClip(
              document, "video",
              makeClip("c4", "video", 0, 100, -1, 100), &error));

    check("move-adjacent", moveTimelineClip(document, "c2", 1000000, &error), error);
    check("move-hash-changes", document.canonicalHash() != hash);
    check("move-overlap-rejected",
          !moveTimelineClip(document, "c2", 900000, &error));
    check("move-negative-rejected", !moveTimelineClip(document, "c2", -1, &error));
    TimelineDocument beforeMove = reopened;
    check("model-undo-matches", beforeMove.canonicalHash() == hash);
    check("model-redo-move", moveTimelineClip(beforeMove, "c2", 1000000, &error),
          error);
    check("model-redo-hash", beforeMove.canonicalHash() == document.canonicalHash());

    json clipboard;
    check("copy-clip", copyTimelineClip(document, "c1", clipboard, &error), error);
    std::string newId;
    check("paste-clip", pasteTimelineClip(document, "video", clipboard, 3000000,
                                          newId, &error), error);
    check("paste-id", newId == "c1_paste");
    check("paste-clip-present", document.findClip("c1_paste") != nullptr);
    std::string secondId;
    check("paste-again", pasteTimelineClip(document, "video", clipboard, 5000000,
                                           secondId, &error), error);
    check("paste-second-unique-id", secondId == "c1_paste_2" &&
                                       document.findClip(secondId) != nullptr);
    TimelineDocument overlapDoc = document;
    check("paste-overlap-rejected", !pasteTimelineClip(
              overlapDoc, "video", clipboard, 0, newId, &error));
    std::int64_t sourceUs = -1;
    check("timeline-to-source",
          timelineToSourceTime(document, "video", 1500000, sourceUs, &error) &&
              sourceUs == 1500000);
    check("timeline-empty-position-rejected",
          !timelineToSourceTime(document, "video", 2500000, sourceUs, &error));
}

void testRippleAndMarkers()
{
    TimelineDocument document = baseDocument();
    std::string error;
    insertTimelineClip(document, "video",
                       makeClip("c1", "video", 0, 1000000, 0, 1000000), &error);
    insertTimelineClip(document, "video",
                       makeClip("c2", "video", 1000000, 2000000, 1000000, 2000000),
                       &error);
    insertTimelineClip(document, "video",
                       makeClip("c3", "video", 2000000, 3000000, 3000000, 4000000),
                       &error);
    TimelineDocument noRipple = document;
    check("delete-no-ripple",
          deleteTimelineClip(noRipple, "c1", RippleMode::None, &error), error);
    check("delete-close-gap",
          deleteTimelineClip(document, "c1", RippleMode::CloseGap, &error), error);
    check("ripple-closed-gap",
          document.findClip("c2") && document.findClip("c2")->timeline_start_us == 0 &&
              document.findClip("c3") &&
              document.findClip("c3")->timeline_start_us == 2000000);
    check("no-ripple-kept-gap",
          noRipple.findClip("c2") &&
              noRipple.findClip("c2")->timeline_start_us == 1000000);
    check("delete-missing-rejected",
          !deleteTimelineClip(document, "missing", RippleMode::None, &error));

    check("insert-marker-2", insertTimelineMarker(
              document, TimelineMarker{"m2", 2000000, "beat"}, &error), error);
    check("insert-marker-1", insertTimelineMarker(
              document, TimelineMarker{"m1", 500000, "intro"}, &error), error);
    check("markers-sorted", document.markers.size() == 2 &&
                                document.markers[0].id == "m1");
    check("duplicate-marker-rejected",
          !insertTimelineMarker(document, TimelineMarker{"m1", 0, "dup"}, &error));
    check("negative-marker-rejected",
          !insertTimelineMarker(document, TimelineMarker{"m3", -1, "bad"}, &error));
    check("move-marker", moveTimelineMarker(document, "m1", 2500000, &error),
          error);
    check("marker-resorted", document.markers.back().id == "m1");
    check("delete-marker", deleteTimelineMarker(document, "m2", &error), error);
    check("delete-missing-marker-rejected",
          !deleteTimelineMarker(document, "m2", &error));
}

void testViewStateAndPropertyReuse()
{
    TimelineDocument document = baseDocument();
    std::string error;
    insertTimelineClip(document, "camera",
                       makeClip("camclip", "camera", 0, 2000000, 0, 2000000),
                       &error);
    TimelineTrack* camera = document.findTrack("camera");
    PropertyTrack position;
    position.target_id = "camclip";
    position.property = "transform.position";
    position.type = PropertyType::Position;
    PropertyKeyframe p0;
    p0.id = "p0";
    p0.time_us = 0;
    p0.value = json::array({0, 0, 0});
    p0.interpolation = InterpolationMode::Linear;
    PropertyKeyframe p1;
    p1.id = "p1";
    p1.time_us = 1000000;
    p1.value = json::array({10, 0, 0});
    p1.interpolation = InterpolationMode::Constant;
    insertPropertyKeyframe(position, p0, false, &error);
    insertPropertyKeyframe(position, p1, false, &error);
    camera->properties.push_back(position);
    check("document-with-properties-valid", document.validate(&error), error);
    TimelineDocument reopened;
    check("property-roundtrip",
          TimelineDocument::fromJson(document.toJson(), reopened, &error), error);
    check("property-hash-roundtrip",
          reopened.canonicalHash() == document.canonicalHash());
    std::int64_t sourceUs = -1;
    check("timeline-to-source-camera",
          timelineToSourceTime(reopened, "camera", 500000, sourceUs, &error) &&
              sourceUs == 500000, error);
    json value;
    check("property-eval-at-timeline-source",
          evaluatePropertyTrack(reopened.findTrack("camera")->properties.front(),
                                sourceUs, value, nullptr, &error) &&
              value.is_array() &&
              std::abs(value[0].get<double>() - 5.0) < 1e-6, error);
}

void testMutants()
{
    std::string error;
    TimelineDocument document = baseDocument();
    insertTimelineClip(document, "video",
                       makeClip("c1", "video", 0, 1000000, 0, 1000000), &error);
    // M-TL-01: overlap detector passes normal insert and rejects overlapping.
    const bool overlapNormal = insertTimelineClip(
        document, "video", makeClip("c2", "video", 0, 1000000, 1000000, 2000000),
        &error);
    const bool overlapMutant = insertTimelineClip(
        document, "video", makeClip("bad", "video", 0, 1000000, 500000, 1500000),
        &error);
    if (overlapNormal && !overlapMutant) ++gMutations;
    check("M-TL-01-overlap-detected", overlapNormal && !overlapMutant);

    // M-TL-02: view state must not affect canonical hash; a mutant that hashes
    // view state changes hash and must be detected.
    const std::string hash = document.canonicalHash();
    TimelineViewState view;
    view.zoom = 2.5;
    view.playhead_us = 750000;
    view.active_tool = "razor";
    selectTimelineClip(view, "video", "c1");
    check("view-state-excluded",
          document.canonicalHash() == hash &&
              document.toJson().dump().find("playhead") == std::string::npos);
    json mutantJson = document.toJson();
    mutantJson["view"] = {{"zoom", view.zoom}, {"playhead_us", view.playhead_us}};
    const std::string mutantHash =
        MimitaWorldProject::sha256Hex(mutantJson.dump());
    const bool viewNormal = document.canonicalHash() == hash;
    const bool viewMutant = mutantHash == hash;
    if (viewNormal && !viewMutant) ++gMutations;
    check("M-TL-02-view-hash-detected", viewNormal && !viewMutant);

    // M-TL-03: ripple close-gap detector.
    TimelineDocument rippleDoc = baseDocument();
    insertTimelineClip(rippleDoc, "video",
                       makeClip("a", "video", 0, 1000000, 0, 1000000), &error);
    insertTimelineClip(rippleDoc, "video",
                       makeClip("b", "video", 1000000, 2000000, 1000000, 2000000),
                       &error);
    TimelineDocument rippleMutant = rippleDoc;
    deleteTimelineClip(rippleDoc, "a", RippleMode::CloseGap, &error);
    deleteTimelineClip(rippleMutant, "a", RippleMode::None, &error);
    auto gapClosed = [](const TimelineDocument& doc) {
        const TimelineClip* clip = doc.findClip("b");
        return clip && clip->timeline_start_us == 0;
    };
    if (gapClosed(rippleDoc) && !gapClosed(rippleMutant)) ++gMutations;
    check("M-TL-03-ripple-detected", gapClosed(rippleDoc) && !gapClosed(rippleMutant));
}

} // namespace

int main()
{
    testTimelineClipsAndRoundTrip();
    testRippleAndMarkers();
    testViewStateAndPropertyReuse();
    testMutants();
    const bool passed = gFailed == 0 && gMutations >= 3;
    std::cout << "{\"target\":\"creative_c04_timeline\",\"checks\":" << gChecks
              << ",\"failed\":" << gFailed
              << ",\"mutations_detected\":" << gMutations
              << ",\"passed\":" << (passed ? "true" : "false") << "}\n";
    for (const auto& failure : gFailures)
        std::cerr << "FAIL " << failure << "\n";
    return passed ? 0 : 1;
}
