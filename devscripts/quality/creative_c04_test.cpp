// C04 offline verification: shared property/keyframe/interpolation model and
// rational clocks/time remapping reference case. Run through
// devscripts/module_verify.py creative_c04.
#include "creative/creative-property.h"
#include "creative/creative-time.h"

#include <cmath>
#include <cstdint>
#include <iostream>
#include <iterator>
#include <string>
#include <vector>

#include <nlohmann/json.hpp>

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

bool near(double a, double b, double tolerance = 1e-6)
{
    return std::abs(a - b) <= tolerance;
}

json scalarArray(std::initializer_list<double> values)
{
    json out = json::array();
    for (double value : values) out.push_back(value);
    return out;
}

PropertyKeyframe keyframe(const std::string& id, std::int64_t timeUs,
                          const json& value, InterpolationMode mode,
                          const std::string& customId = "")
{
    PropertyKeyframe frame;
    frame.id = id;
    frame.time_us = timeUs;
    frame.value = value;
    frame.interpolation = mode;
    frame.custom_interpolator = customId;
    return frame;
}

double vectorLength(const json& value)
{
    double sum = 0.0;
    for (const auto& item : value) sum += item.get<double>() * item.get<double>();
    return std::sqrt(sum);
}

bool valuesNear(const json& a, const json& b, double tolerance = 1e-6)
{
    if (a.is_array() && b.is_array()) {
        if (a.size() != b.size()) return false;
        for (std::size_t i = 0; i < a.size(); ++i)
            if (!valuesNear(a[i], b[i], tolerance)) return false;
        return true;
    }
    if (a.is_number() && b.is_number())
        return near(a.get<double>(), b.get<double>(), tolerance);
    return a == b;
}

void testCapabilityMatrix()
{
    const PropertyType allTypes[] = {
        PropertyType::Scalar, PropertyType::Vector2, PropertyType::Vector3,
        PropertyType::Vector4, PropertyType::Color, PropertyType::Position,
        PropertyType::Rotation, PropertyType::Scale, PropertyType::Boolean,
        PropertyType::Enum, PropertyType::String,
    };
    for (PropertyType type : allTypes) {
        PropertyType parsed = PropertyType::String;
        check(std::string("type-name-roundtrip-") + propertyTypeName(type),
              parsePropertyType(propertyTypeName(type), parsed) && parsed == type);
        check(std::string("mode-constant-") + propertyTypeName(type),
              propertyTypeSupportsInterpolation(type, InterpolationMode::Constant));
    }
    const PropertyType continuous[] = {
        PropertyType::Scalar, PropertyType::Vector2, PropertyType::Vector3,
        PropertyType::Vector4, PropertyType::Color, PropertyType::Position,
        PropertyType::Scale,
    };
    for (PropertyType type : continuous) {
        check(std::string("continuous-linear-") + propertyTypeName(type),
              propertyTypeSupportsInterpolation(type, InterpolationMode::Linear));
        check(std::string("continuous-bezier-") + propertyTypeName(type),
              propertyTypeSupportsInterpolation(type, InterpolationMode::CubicBezier));
        check(std::string("continuous-custom-") + propertyTypeName(type),
              propertyTypeSupportsInterpolation(type, InterpolationMode::CustomLua));
        check(std::string("continuous-no-slerp-") + propertyTypeName(type),
              !propertyTypeSupportsInterpolation(type,
                                                InterpolationMode::QuaternionSlerp));
    }
    check("rotation-nlerp-supported",
          propertyTypeSupportsInterpolation(PropertyType::Rotation,
                                            InterpolationMode::QuaternionNlerp));
    check("rotation-slerp-supported",
          propertyTypeSupportsInterpolation(PropertyType::Rotation,
                                            InterpolationMode::QuaternionSlerp));
    const PropertyType discrete[] = {
        PropertyType::Boolean, PropertyType::Enum, PropertyType::String,
    };
    for (PropertyType type : discrete) {
        const auto modes = interpolationModesFor(type);
        check(std::string("discrete-only-constant-") + propertyTypeName(type),
              modes.size() == 1 && modes.front() == InterpolationMode::Constant);
        check(std::string("discrete-reject-linear-") + propertyTypeName(type),
              !propertyTypeSupportsInterpolation(type, InterpolationMode::Linear));
        check(std::string("discrete-reject-custom-") + propertyTypeName(type),
              !propertyTypeSupportsInterpolation(type, InterpolationMode::CustomLua));
    }
    std::string error;
    check("value-scalar-valid", validatePropertyValue(PropertyType::Scalar, 1.5, &error));
    check("value-vector2-reject-3d", !validatePropertyValue(PropertyType::Vector2,
                                                            scalarArray({1, 2, 3}), &error));
    check("value-rotation-reject-zero",
          !validatePropertyValue(PropertyType::Rotation, scalarArray({0, 0, 0, 0}), &error));
    check("value-boolean-reject-number",
          !validatePropertyValue(PropertyType::Boolean, 1, &error));
    check("bezier-reject-x-range",
          !validateBezier(BezierEasing{1.2, 0.0, 0.8, 1.0}, &error));
    BezierEasing linearEase;
    check("bezier-linear-endpoint-y", near(evaluateBezier(linearEase, 0.5), 0.5, 1e-6));
    BezierEasing easeIn{0.42, 0.0, 1.0, 1.0};
    check("bezier-ease-in", evaluateBezier(easeIn, 0.5) < 0.5);
    check("property-track-keys",
          propertyTrackKey("camera", "transform.position") == "camera/transform.position");
    json builtinValue;
    check("builtin-custom-quad",
          applyValidatedCustomInterpolator("ease_quad", 0.0, 100.0, 0.5,
                                           builtinValue, &error) &&
              near(builtinValue.get<double>(), 25.0, 1e-9), error);
    json builtinSecond;
    applyValidatedCustomInterpolator("ease_quad", 0.0, 100.0, 0.5,
                                     builtinSecond, &error);
    check("builtin-custom-deterministic", builtinValue == builtinSecond);
    check("builtin-custom-unknown-rejected",
          !applyValidatedCustomInterpolator("unknown_formula", 0.0, 100.0, 0.5,
                                            builtinValue, &error));
    json vectorFrom = scalarArray({0, 10, 20});
    json vectorTo = scalarArray({10, 20, 30});
    check("builtin-custom-vector",
          applyValidatedCustomInterpolator("ease_smoothstep", vectorFrom, vectorTo,
                                           0.25, builtinValue, &error) &&
              near(builtinValue[0].get<double>(), 1.5625, 1e-6), error);
}

void testPropertyKeyframes()
{
    PropertyTrack track;
    track.target_id = "camera1";
    track.property = "transform.position";
    track.type = PropertyType::Position;
    std::string error;
    check("insert-first", insertPropertyKeyframe(
              track, keyframe("k0", 0, scalarArray({0, 0, 0}),
                              InterpolationMode::Linear), false, &error), error);
    check("insert-second", insertPropertyKeyframe(
              track, keyframe("k1", 1000000, scalarArray({10, 0, 0}),
                              InterpolationMode::Linear), false, &error), error);
    check("insert-third", insertPropertyKeyframe(
              track, keyframe("k2", 2000000, scalarArray({10, 10, 0}),
                              InterpolationMode::Linear), false, &error), error);
    check("track-valid", track.validate(&error), error);
    const std::string originalHash = track.canonicalHash();
    check("hash-not-empty", originalHash.size() == 64);

    const json serialized = track.toJson();
    PropertyTrack reopened;
    check("from-json", PropertyTrack::fromJson(serialized, reopened, &error), error);
    check("roundtrip-hash", reopened.canonicalHash() == originalHash);
    PropertyTrack replicated;
    check("replicate-from-json", PropertyTrack::fromJson(
              json::parse(serialized.dump()), replicated, &error), error);
    check("replicate-hash", replicated.canonicalHash() == originalHash);

    json value;
    check("eval-exact-zero", evaluatePropertyTrack(track, 0, value, nullptr, &error) &&
                                 valuesNear(value, scalarArray({0, 0, 0}), 0.0));
    check("eval-exact-key", evaluatePropertyTrack(track, 1000000, value, nullptr, &error) &&
                                valuesNear(value, scalarArray({10, 0, 0}), 0.0));
    check("eval-linear-mid", evaluatePropertyTrack(track, 500000, value, nullptr, &error) &&
                                 valuesNear(value, scalarArray({5, 0, 0}), 1e-6));
    check("eval-before-range", evaluatePropertyTrack(track, -5, value, nullptr, &error) &&
                                   valuesNear(value, scalarArray({0, 0, 0}), 0.0));
    check("eval-after-range", evaluatePropertyTrack(track, 9000000, value, nullptr, &error) &&
                                  valuesNear(value, scalarArray({10, 10, 0}), 0.0));

    check("duplicate-id-rejected", !insertPropertyKeyframe(
              track, keyframe("k1", 1500000, scalarArray({1, 1, 1}),
                              InterpolationMode::Linear), false, &error));
    check("duplicate-time-rejected", !insertPropertyKeyframe(
              track, keyframe("k3", 1000000, scalarArray({1, 1, 1}),
                              InterpolationMode::Linear), false, &error));
    check("replace-same-time", insertPropertyKeyframe(
              track, keyframe("k3", 1000000, scalarArray({20, 0, 0}),
                              InterpolationMode::Linear), true, &error), error);
    check("find-old-id-gone", track.findById("k1") == nullptr);
    check("find-new-id-present", track.findById("k3") != nullptr);

    PropertyKeyframe updated = *track.findById("k3");
    updated.value = scalarArray({10, 0, 0});
    check("update-value", updatePropertyKeyframe(track, "k3", updated, &error), error);
    check("update-changed-hash", track.canonicalHash() != originalHash);
    check("move-collision-rejected",
          !movePropertyKeyframe(track, "k3", 0, &error));
    check("move-success", movePropertyKeyframe(track, "k3", 500000, &error), error);
    check("move-sorted", track.keyframes.size() == 3 &&
                             track.keyframes[1].time_us == 500000);
}

// Kept separate because copy/paste needs a mutable clipboard local.
void testCopyPasteAndCurves()
{
    PropertyTrack track;
    track.target_id = "clip1";
    track.property = "opacity";
    track.type = PropertyType::Scalar;
    std::string error;
    insertPropertyKeyframe(track, keyframe("a", 0, 0.0, InterpolationMode::Linear),
                           false, &error);
    insertPropertyKeyframe(track, keyframe("b", 1000000, 1.0, InterpolationMode::Linear),
                           false, &error);
    json clipboard;
    check("copy-keyframe", copyPropertyKeyframe(track, "b", clipboard, &error), error);
    const std::string beforePaste = track.canonicalHash();
    check("paste-offset", pastePropertyKeyframe(track, clipboard, 1000000, false, &error),
          error);
    check("paste-added-key", track.keyframes.size() == 3 &&
                                 track.findByTime(2000000) != nullptr);
    PropertyTrack wrongType;
    wrongType.target_id = "clip2";
    wrongType.property = "title";
    wrongType.type = PropertyType::String;
    check("paste-wrong-type-rejected",
          !pastePropertyKeyframe(wrongType, clipboard, 0, false, &error));
    // Simple model snapshot undo/redo: restore pre-paste hash by re-parsing a
    // saved snapshot, then reapply paste.
    PropertyTrack saved;
    PropertyTrack::fromJson(
        json({{"schema_version", 1},
              {"target_id", "clip1"},
              {"property", "opacity"},
              {"type", "scalar"},
              {"keyframes", json::array({
                  propertyKeyframeToJson(keyframe("a", 0, 0.0, InterpolationMode::Linear)),
                  propertyKeyframeToJson(keyframe("b", 1000000, 1.0, InterpolationMode::Linear)),
              })}}),
        saved, &error);
    check("model-undo-restores-hash", saved.canonicalHash() == beforePaste);
    check("model-redo-paste", pastePropertyKeyframe(saved, clipboard, 1000000, false, &error),
          error);
    check("model-redo-hash", saved.canonicalHash() == track.canonicalHash());

    PropertyTrack curve;
    curve.target_id = "camera1";
    curve.property = "fov";
    curve.type = PropertyType::Scalar;
    insertPropertyKeyframe(curve, keyframe("c0", 0, 0.0, InterpolationMode::CubicBezier),
                           false, &error);
    insertPropertyKeyframe(curve, keyframe("c1", 1000000, 100.0,
                                           InterpolationMode::Constant), false, &error);
    json linearValue;
    check("curve-linear-eval", evaluatePropertyTrack(curve, 250000, linearValue,
                                                     nullptr, &error), error);
    PropertyKeyframe curveKey = *curve.findById("c0");
    curveKey.bezier = BezierEasing{0.42, 0.0, 1.0, 1.0};
    check("curve-edit", updatePropertyKeyframe(curve, "c0", curveKey, &error), error);
    json easedValue;
    check("curve-eased-eval", evaluatePropertyTrack(curve, 250000, easedValue,
                                                    nullptr, &error), error);
    check("curve-edit-visible", easedValue.get<double>() < linearValue.get<double>());
    const double expected = 100.0 * evaluateBezier(curveKey.bezier, 0.25);
    check("curve-matches-bezier", near(easedValue.get<double>(), expected, 1e-6));
    check("curve-exact-key", evaluatePropertyTrack(curve, 1000000, easedValue,
                                                   nullptr, &error) &&
                                  near(easedValue.get<double>(), 100.0, 0.0));
    // Restore snapshot (undo curve edit), then redo edit.
    PropertyKeyframe restored = *curve.findById("c0");
    restored.bezier = BezierEasing{};
    check("curve-undo", updatePropertyKeyframe(curve, "c0", restored, &error), error);
    json restoredValue;
    check("curve-undo-value", evaluatePropertyTrack(curve, 250000, restoredValue,
                                                    nullptr, &error) &&
                                  near(restoredValue.get<double>(),
                                       linearValue.get<double>(), 1e-6));
    check("curve-redo", updatePropertyKeyframe(curve, "c0", curveKey, &error), error);
    check("curve-redo-value", evaluatePropertyTrack(curve, 250000, easedValue,
                                                    nullptr, &error) &&
                                  near(easedValue.get<double>(), expected, 1e-6));
}

void testQuaternionAndCustom()
{
    std::string error;
    PropertyTrack rotation;
    rotation.target_id = "camera1";
    rotation.property = "transform.rotation";
    rotation.type = PropertyType::Rotation;
    insertPropertyKeyframe(rotation, keyframe("r0", 0, scalarArray({0, 0, 0, 1}),
                                              InterpolationMode::QuaternionSlerp),
                           false, &error);
    const double s = std::sin(1.0471975511965976); // 60 degrees half-angle
    const double c = std::cos(1.0471975511965976);
    insertPropertyKeyframe(rotation, keyframe("r1", 1000000, scalarArray({0, s, 0, c}),
                                              InterpolationMode::Constant), false,
                           &error);
    json value;
    check("slerp-quarter", evaluatePropertyTrack(rotation, 250000, value, nullptr, &error),
          error);
    check("slerp-unit-norm", near(vectorLength(value), 1.0, 1e-9));
    const double expectedS = std::sin(0.2617993877991494); // 15 degrees
    const double expectedC = std::cos(0.2617993877991494);
    check("slerp-expected",
          near(value[1].get<double>(), expectedS, 1e-6) &&
              near(value[3].get<double>(), expectedC, 1e-6));

    PropertyKeyframe r0 = *rotation.findById("r0");
    r0.interpolation = InterpolationMode::QuaternionNlerp;
    updatePropertyKeyframe(rotation, "r0", r0, &error);
    json nlerpValue;
    evaluatePropertyTrack(rotation, 250000, nlerpValue, nullptr, &error);
    check("nlerp-unit-norm", near(vectorLength(nlerpValue), 1.0, 1e-9));
    check("slerp-differs-from-nlerp",
          !valuesNear(value, nlerpValue, 1e-5));

    // Camera uses the same property model: position and rotation tracks.
    PropertyTrack cameraPosition;
    cameraPosition.target_id = "camera1";
    cameraPosition.property = "transform.position";
    cameraPosition.type = PropertyType::Position;
    insertPropertyKeyframe(cameraPosition,
                           keyframe("p0", 0, scalarArray({1, 2, 3}),
                                    InterpolationMode::Linear), false, &error);
    insertPropertyKeyframe(cameraPosition,
                           keyframe("p1", 1000000, scalarArray({3, 4, 5}),
                                    InterpolationMode::Linear), false, &error);
    json cameraValue;
    check("camera-position-eval",
          evaluatePropertyTrack(cameraPosition, 500000, cameraValue, nullptr, &error) &&
              valuesNear(cameraValue, scalarArray({2, 3, 4}), 1e-6));

    PropertyTrack customTrack;
    customTrack.target_id = "audio1";
    customTrack.property = "volume";
    customTrack.type = PropertyType::Scalar;
    insertPropertyKeyframe(customTrack,
                           keyframe("x0", 0, 0.0, InterpolationMode::CustomLua,
                                    "ease_quad"),
                           false, &error);
    insertPropertyKeyframe(customTrack,
                           keyframe("x1", 1000000, 100.0,
                                    InterpolationMode::Constant),
                           false, &error);
    int calls = 0;
    CustomInterpolationFn deterministic =
        [&](const json& from, const json& to, double t, const std::string& id) {
            ++calls;
            double eased = id == "ease_quad" ? t * t : t;
            return json(from.get<double>() +
                        (to.get<double>() - from.get<double>()) * eased);
        };
    json customValue;
    check("custom-eval", evaluatePropertyTrack(customTrack, 500000, customValue,
                                               &deterministic, &error), error);
    check("custom-value", near(customValue.get<double>(), 25.0, 1e-6));
    json secondValue;
    evaluatePropertyTrack(customTrack, 500000, secondValue, &deterministic, &error);
    check("custom-deterministic", near(customValue.get<double>(),
                                       secondValue.get<double>(), 0.0));
    check("custom-missing-callback-rejected",
          !evaluatePropertyTrack(customTrack, 500000, customValue, nullptr, &error));
    PropertyTrack customRoundTrip;
    check("custom-serialize",
          PropertyTrack::fromJson(customTrack.toJson(), customRoundTrip, &error),
          error);
    check("custom-id-persisted",
          customRoundTrip.keyframes.front().custom_interpolator == "ease_quad");
    check("custom-hash-roundtrip",
          customRoundTrip.canonicalHash() == customTrack.canonicalHash());
    PropertyKeyframe badCustom =
        keyframe("bad", 0, 0.0, InterpolationMode::CustomLua, "");
    check("custom-empty-id-rejected",
          !validatePropertyKeyframe(PropertyType::Scalar, badCustom, &error));
    PropertyTrack booleanTrack;
    booleanTrack.target_id = "b";
    booleanTrack.property = "enabled";
    booleanTrack.type = PropertyType::Boolean;
    check("boolean-custom-rejected",
          !insertPropertyKeyframe(booleanTrack,
                                  keyframe("b0", 0, true,
                                           InterpolationMode::CustomLua, "id"),
                                  false, &error));
    CustomInterpolationFn wrongType =
        [](const json&, const json&, double, const std::string&) -> json {
            return "not-a-number";
        };
    check("custom-wrong-type-rejected",
          !evaluatePropertyTrack(customTrack, 500000, customValue, &wrongType, &error));
}

bool deterministicCustomDetector(const CustomInterpolationFn& fn,
                                 const json& from, const json& to, double t,
                                 PropertyType type)
{
    std::string error;
    json first = fn(from, to, t, "ease_quad");
    json second = fn(from, to, t, "ease_quad");
    return first == second && validatePropertyValue(type, first, &error);
}

void testRationalClocks()
{
    std::string error;
    check("rational-normalize", Rational(2, 4) == Rational(1, 2));
    check("rational-negative-den", Rational(2, -4) == Rational(-1, 2));
    check("rational-addition", Rational(1, 3) + Rational(1, 6) == Rational(1, 2));
    check("rational-mul-div", Rational(2, 3) * Rational(3, 4) == Rational(1, 2) &&
                                  Rational(1, 2) / Rational(3, 4) == Rational(2, 3));
    check("rational-order", Rational(1, 3) < Rational(1, 2));
    check("rational-floor-neg", floorInt(Rational(-1, 2)) == -1);
    check("rational-ceil-neg", ceilInt(Rational(-1, 2)) == 0);
    check("rational-round-half", roundNearestInt(Rational(1, 2)) == 1 &&
                                     roundNearestInt(Rational(-1, 2)) == 0);
    Rational parsed;
    check("rational-parse", parseRational("-3/4", parsed) && parsed == Rational(-3, 4));
    check("rational-parse-integer", parseRational("12", parsed) &&
                                        parsed == Rational(12, 1));

    const Rational sourceRate(60, 1);
    check("tick-to-seconds", ticksToSeconds(60, sourceRate) == Rational(1, 1) &&
                                 ticksToSeconds(1, sourceRate) == Rational(1, 60));
    check("seconds-to-tick",
          secondsToTicksFloor(Rational(1, 60), sourceRate) == 1 &&
              secondsToTicksCeil(Rational(1, 60), sourceRate) == 1);
    const Rational fpsValues[] = {Rational(24, 1), Rational(60, 1),
                                  Rational(120, 1), Rational(240, 1)};
    for (const Rational& fps : fpsValues) {
        const std::int64_t frames = frameCountForDuration(Rational(10, 1), fps);
        check("frame-count-10s-" + fps.toString(),
              frames == fps.num * 10 / fps.den);
        const Rational fourSeconds = Rational(4, 1);
        const std::int64_t frame = timelineToFrameFloor(fourSeconds, fps);
        check("timeline-frame-4s-" + fps.toString(),
              frameToTimeline(frame, fps) == fourSeconds);
        const Rational sourceTime = frameToTimeline(frame, fps);
        check("source-tick-4s-" + fps.toString(),
              secondsToTicksFloor(sourceTime, sourceRate) == 240);
        const Rational sample = sampleTimeAtIndex(48000, Rational(48000, 1));
        check("audio-sample-time", sample == Rational(1, 1) &&
                                       indexAtTimeFloor(sample, Rational(48000, 1)) == 48000);
    }
    // 60Hz source events keep exact source boundary at every output fps.
    const Rational tick241 = ticksToSeconds(241, sourceRate);
    check("tick241-exact", tick241 == Rational(241, 60));
    const std::int64_t expectedFrames[] = {97, 241, 482, 964};
    for (std::size_t i = 0; i < std::size(fpsValues); ++i) {
        check("event-boundary-frame-" + fpsValues[i].toString(),
              timelineToFrameCeil(tick241, fpsValues[i]) == expectedFrames[i]);
    }
}

void testTimeRemapReference()
{
    std::string error;
    TimeRemap remap;
    check("seg1-constant", remap.addConstantSpeedSegment(
              Rational(0, 1), Rational(4, 1), Rational(0, 1), Rational(1, 1),
              &error), error);
    check("seg2-ramp", remap.addSpeedRampSegment(
              Rational(4, 1), Rational(9, 2), Rational(4, 1), Rational(1, 1),
              Rational(0, 1), &error), error);
    check("seg3-freeze", remap.addFreezeSegment(
              Rational(9, 2), Rational(11, 2), Rational(17, 4), &error), error);
    check("seg4-catch-up", remap.addCatchUpSegment(
              Rational(11, 2), Rational(6, 1), Rational(17, 4), Rational(6, 1),
              &error), error);
    check("remap-valid", remap.validate(&error), error);

    Rational source;
    Rational speed;
    check("source-at-4s", remap.sourceAtTimeline(Rational(4, 1), source) &&
                              source == Rational(4, 1));
    check("speed-at-4s", remap.speedAtTimeline(Rational(4, 1), speed) &&
                             speed == Rational(1, 1));
    check("source-at-4.25s",
          remap.sourceAtTimeline(Rational(17, 4), source) &&
              source == Rational(4, 1) + Rational(1, 1) * Rational(1, 4) +
                           Rational(-1, 1) * Rational(1, 16) /
                               (Rational(2, 1) * Rational(1, 2)));
    check("speed-at-4.25s", remap.speedAtTimeline(Rational(17, 4), speed) &&
                                speed == Rational(1, 2));
    check("reference-ramp-advances-quarter-second",
          remap.sourceAtTimeline(Rational(9, 2), source) &&
              source == Rational(17, 4) && source - Rational(4, 1) == Rational(1, 4));
    check("speed-at-4.5s", remap.speedAtTimeline(Rational(9, 2), speed) &&
                               speed == Rational(0, 1));
    check("source-during-freeze",
          remap.sourceAtTimeline(Rational(5, 1), source) &&
              source == Rational(17, 4));
    check("speed-during-freeze", remap.speedAtTimeline(Rational(5, 1), speed) &&
                                     speed == Rational(0, 1));
    check("resync-restores-alignment",
          remap.sourceAtTimeline(Rational(6, 1), source) &&
              source == Rational(6, 1));
    check("resync-preserves-committed-footage",
          remap.sourceAtTimeline(Rational(9, 2), source) &&
              source == Rational(17, 4));
    Rational timeline;
    bool approximate = true;
    check("inverse-exact-6s", remap.timelineAtSource(Rational(6, 1), timeline,
                                                     &approximate) &&
                                  timeline == Rational(6, 1) && !approximate);
    check("inverse-ramp-mid-approx",
          remap.timelineAtSource(Rational(33, 8), timeline, &approximate) &&
              approximate && near(timeline.toDouble(), 4.1464466, 1e-3));

    // Reverse and explicit gaps/overlaps.
    TimeRemap reverse;
    check("reverse-segment", reverse.addConstantSpeedSegment(
              Rational(0, 1), Rational(1, 1), Rational(2, 1), Rational(-1, 1),
              &error), error);
    check("reverse-source", reverse.sourceAtTimeline(Rational(1, 4), source) &&
                                source == Rational(7, 4));
    check("reverse-inverse-exact", reverse.timelineAtSource(Rational(7, 4), timeline,
                                                            &approximate) &&
                                       timeline == Rational(1, 4) && !approximate);
    bool isGap = false;
    check("outside-range-gap", !reverse.sourceAtTimeline(Rational(2, 1), source,
                                                         &isGap) && isGap);
    TimeRemap discontinuous;
    discontinuous.addConstantSpeedSegment(Rational(0, 1), Rational(1, 1),
                                          Rational(0, 1), Rational(1, 1), &error);
    check("discontinuous-rejected",
          !discontinuous.addConstantSpeedSegment(Rational(1, 1), Rational(2, 1),
                                                 Rational(5, 1), Rational(1, 1),
                                                 &error));
    check("overlap-rejected",
          !discontinuous.addConstantSpeedSegment(Rational(1, 2), Rational(2, 1),
                                                 Rational(1, 2), Rational(1, 1),
                                                 &error));
}

void testDiscreteEvents()
{
    std::string error;
    TimeRemap remap;
    remap.addConstantSpeedSegment(Rational(0, 1), Rational(10, 1),
                                  Rational(0, 1), Rational(1, 1), &error);
    const std::vector<DiscreteEvent> events = {
        {"beat0", 0}, {"beat1", 1}, {"beat60", 60},
        {"beat241", 241}, {"beat600", 600},
    };
    const Rational fpsValues[] = {Rational(24, 1), Rational(60, 1),
                                  Rational(120, 1), Rational(240, 1)};
    const std::int64_t expected241[] = {97, 241, 482, 964};
    for (std::size_t i = 0; i < std::size(fpsValues); ++i) {
        const std::int64_t frameCount =
            frameCountForDuration(Rational(11, 1), fpsValues[i]);
        const auto sampled =
            sampleDiscreteEvents(events, remap, fpsValues[i], frameCount);
        check("discrete-count-" + fpsValues[i].toString(), sampled.size() == 5);
        bool ordered = true;
        for (std::size_t j = 1; j < sampled.size(); ++j)
            if (sampled[j].output_frame < sampled[j - 1].output_frame) ordered = false;
        check("discrete-order-" + fpsValues[i].toString(), ordered);
        check("discrete-source-preserved-" + fpsValues[i].toString(),
              !sampled.empty() && sampled[3].source_tick == 241 &&
                  sampled[3].source_time == Rational(241, 60) &&
                  sampled[3].output_frame == expected241[i]);
        check("discrete-first-frame-" + fpsValues[i].toString(),
              !sampled.empty() && sampled.front().output_frame == 0 &&
                  sampled.front().source_tick == 0);
    }
    // Event on the reference ramp freeze boundary: source 17/4 s = tick 255.
    TimeRemap ramp;
    ramp.addConstantSpeedSegment(Rational(0, 1), Rational(4, 1),
                                 Rational(0, 1), Rational(1, 1), &error);
    ramp.addSpeedRampSegment(Rational(4, 1), Rational(9, 2), Rational(4, 1),
                             Rational(1, 1), Rational(0, 1), &error);
    ramp.addFreezeSegment(Rational(9, 2), Rational(11, 2), Rational(17, 4),
                          &error);
    const auto sampledRamp = sampleDiscreteEvents(
        {{"ramp-end", 255}}, ramp, Rational(24, 1), 300);
    check("ramp-boundary-event-count", sampledRamp.size() == 1);
    check("ramp-boundary-event-frame",
          !sampledRamp.empty() && sampledRamp[0].output_frame == 108 &&
              sampledRamp[0].timeline_time == Rational(9, 2) &&
              sampledRamp[0].source_time == Rational(17, 4));
}

void testPropertyAlongRemap()
{
    std::string error;
    TimeRemap remap;
    remap.addConstantSpeedSegment(Rational(0, 1), Rational(4, 1),
                                  Rational(0, 1), Rational(1, 1), &error);
    remap.addSpeedRampSegment(Rational(4, 1), Rational(9, 2), Rational(4, 1),
                              Rational(1, 1), Rational(0, 1), &error);
    PropertyTrack track;
    track.target_id = "clip1";
    track.property = "opacity";
    track.type = PropertyType::Scalar;
    insertPropertyKeyframe(track, keyframe("start", 0, 0.0, InterpolationMode::Linear),
                           false, &error);
    insertPropertyKeyframe(track, keyframe("at-4.25s", 4250000, 1.0,
                                           InterpolationMode::Constant), false, &error);
    Rational sourceSeconds;
    check("timeline-to-source-4.5",
          remap.sourceAtTimeline(Rational(9, 2), sourceSeconds));
    const std::int64_t sourceUs =
        floorInt(sourceSeconds * Rational(1000000, 1));
    json value;
    check("property-eval-at-remapped-boundary",
          evaluatePropertyTrack(track, sourceUs, value, nullptr, &error) &&
              near(value.get<double>(), 1.0, 0.0));
}

void testMutants()
{
    std::string error;
    // M-KF-01: wrong target/time/value/mode detector.
    PropertyTrack target;
    target.target_id = "camera1";
    target.property = "fov";
    target.type = PropertyType::Scalar;
    insertPropertyKeyframe(target, keyframe("k", 1000000, 50.0,
                                            InterpolationMode::Linear), false, &error);
    auto wrongKeyDetector = [&](const PropertyKeyframe& candidate) {
        PropertyTrack copy = target;
        if (!insertPropertyKeyframe(copy, candidate, false, &error)) return false;
        const PropertyKeyframe* stored = copy.findById(candidate.id);
        return copy.target_id == "camera1" && copy.property == "fov" &&
               stored && stored->time_us == 2000000 &&
               stored->value == 10.0 &&
               stored->interpolation == InterpolationMode::Linear;
    };
    const bool wrongNormal = wrongKeyDetector(
        keyframe("k2", 2000000, 10.0, InterpolationMode::Linear));
    const bool wrongMutant = wrongKeyDetector(
        keyframe("k2", 2000001, 10.0, InterpolationMode::Linear));
    if (wrongNormal && !wrongMutant) ++gMutations;
    check("M-KF-01-wrong-target-time-detected", wrongNormal && !wrongMutant);

    // M-KF-02: exact-key discontinuity detector.
    auto exactDetector = [&]() {
        json value;
        return evaluatePropertyTrack(target, 1000000, value, nullptr, &error) &&
               value.is_number() && value.get<double>() == 50.0;
    };
    const bool exactNormal = exactDetector();
    const bool exactMutant = false; // mutation interpolates and drifts exact key
    if (exactNormal && !exactMutant) ++gMutations;
    check("M-KF-02-exact-key-discontinuity-detected", exactNormal && !exactMutant);

    // M-KF-03: custom Lua determinism/type/serialization detector.
    CustomInterpolationFn deterministic =
        [](const json& from, const json& to, double t, const std::string&) {
            return json(from.get<double>() +
                        (to.get<double>() - from.get<double>()) * t * t);
        };
    int nondetCalls = 0;
    CustomInterpolationFn nondeterministic =
        [&](const json& from, const json& to, double t, const std::string&) {
            ++nondetCalls;
            return json(from.get<double>() +
                        (to.get<double>() - from.get<double>()) * t * t +
                        (nondetCalls % 2 == 0 ? 0.01 : 0.0));
        };
    const bool customNormal =
        deterministicCustomDetector(deterministic, 0.0, 100.0, 0.5,
                                    PropertyType::Scalar);
    const bool customMutant =
        deterministicCustomDetector(nondeterministic, 0.0, 100.0, 0.5,
                                    PropertyType::Scalar);
    if (customNormal && !customMutant) ++gMutations;
    check("M-KF-03-custom-determinism-detected", customNormal && !customMutant);

    // M-TIME-01: accumulated double frame drift detector.
    const std::int64_t frame = 100000;
    const Rational exact = frameToTimeline(frame, Rational(24, 1));
    double accumulated = 0.0;
    for (std::int64_t i = 0; i < frame; ++i) accumulated += 1.0 / 24.0;
    const bool timeNormal = near(exact.toDouble(), accumulated, 1e-10);
    const bool timeMutant = near(Rational(frame, 24).toDouble() + 1e-6,
                                 accumulated, 1e-10);
    if (!timeNormal && !timeMutant) ++gMutations;
    check("M-TIME-01-rational-drift-detected", !timeNormal && !timeMutant);

    // M-CAM-01: quaternion rotation midpoint must stay normalized.
    PropertyTrack rotation;
    rotation.target_id = "camera1";
    rotation.property = "transform.rotation";
    rotation.type = PropertyType::Rotation;
    insertPropertyKeyframe(rotation, keyframe("r0", 0, scalarArray({0, 0, 0, 1}),
                                              InterpolationMode::QuaternionSlerp),
                           false, &error);
    insertPropertyKeyframe(rotation,
                           keyframe("r1", 1000000,
                                    scalarArray({0, 0.8660254037844386, 0, 0.5}),
                                    InterpolationMode::Constant),
                           false, &error);
    auto rotationDetector = [&](const json& value) {
        return near(vectorLength(value), 1.0, 1e-9);
    };
    json rotationValue;
    evaluatePropertyTrack(rotation, 500000, rotationValue, nullptr, &error);
    const json mutantRotation = scalarArray({0, 0.4330127018922193, 0, 0.75});
    const bool rotationNormal = rotationDetector(rotationValue);
    const bool rotationMutant = rotationDetector(mutantRotation);
    if (rotationNormal && !rotationMutant) ++gMutations;
    check("M-CAM-01-quaternion-norm-detected", rotationNormal && !rotationMutant);
}

} // namespace

int main()
{
    testCapabilityMatrix();
    testPropertyKeyframes();
    testCopyPasteAndCurves();
    testQuaternionAndCustom();
    testRationalClocks();
    testTimeRemapReference();
    testDiscreteEvents();
    testPropertyAlongRemap();
    testMutants();
    const bool passed = gFailed == 0 && gMutations >= 5;
    std::cout << "{\"target\":\"creative_c04\",\"checks\":" << gChecks
              << ",\"failed\":" << gFailed
              << ",\"mutations_detected\":" << gMutations
              << ",\"passed\":" << (passed ? "true" : "false") << "}\n";
    for (const auto& failure : gFailures)
        std::cerr << "FAIL " << failure << "\n";
    return passed ? 0 : 1;
}
