// C04 shared creative property, keyframe and interpolation model.
// One typed property/keyframe owner reused by camera, transform, audio, video,
// effects, image, 3D, animation and code editors. It does not own storage,
// undo history, network transport or UI; those reuse the C01 operation kernel
// and existing editor/widget owners.
#pragma once

#include <cstdint>
#include <functional>
#include <string>
#include <vector>

#include <nlohmann/json.hpp>

namespace MimitaCreative {

enum class PropertyType {
    Scalar,
    Vector2,
    Vector3,
    Vector4,
    Color,
    Position,
    Rotation,
    Scale,
    Boolean,
    Enum,
    String,
};

enum class InterpolationMode {
    Constant,
    Linear,
    CubicBezier,
    QuaternionNlerp,
    QuaternionSlerp,
    CustomLua,
};

const char* propertyTypeName(PropertyType type);
bool parsePropertyType(const std::string& name, PropertyType& out);
const char* interpolationModeName(InterpolationMode mode);
bool parseInterpolationMode(const std::string& name, InterpolationMode& out);

// Capability matrix: which interpolation modes each property type allows.
bool propertyTypeSupportsInterpolation(PropertyType type, InterpolationMode mode);
std::vector<InterpolationMode> interpolationModesFor(PropertyType type);

struct BezierEasing {
    double x1 = 0.0;
    double y1 = 0.0;
    double x2 = 1.0;
    double y2 = 1.0;
};

bool validateBezier(const BezierEasing& bezier, std::string* error = nullptr);
// Evaluate cubic-Bezier easing y(x) for normalized x in [0,1].
double evaluateBezier(const BezierEasing& bezier, double x);

struct PropertyKeyframe {
    std::string id;
    std::int64_t time_us = 0;
    nlohmann::json value;
    InterpolationMode interpolation = InterpolationMode::Constant;
    BezierEasing bezier;
    // Required stable Lua interpolator identifier when interpolation is
    // CustomLua. The Lua host supplies the validated callback at evaluation.
    std::string custom_interpolator;
};

bool validatePropertyValue(PropertyType type, const nlohmann::json& value,
                           std::string* error = nullptr);
bool validatePropertyKeyframe(PropertyType type, const PropertyKeyframe& keyframe,
                              std::string* error = nullptr);

nlohmann::json propertyKeyframeToJson(const PropertyKeyframe& keyframe);
bool propertyKeyframeFromJson(const nlohmann::json& json, PropertyKeyframe& out,
                              std::string* error = nullptr);

struct PropertyTrack {
    std::string target_id;
    std::string property;
    PropertyType type = PropertyType::Scalar;
    // Sorted by strictly increasing time_us; keyframe ids are unique.
    std::vector<PropertyKeyframe> keyframes;

    bool validate(std::string* error = nullptr) const;
    nlohmann::json toJson() const;
    static bool fromJson(const nlohmann::json& json, PropertyTrack& out,
                         std::string* error = nullptr);
    // Canonical serialization hash over kind/property/keyframes (no view state).
    std::string canonicalHash() const;
    const PropertyKeyframe* findById(const std::string& id) const;
    const PropertyKeyframe* findByTime(std::int64_t time_us) const;
};

// Canonical state key for one generalized property track.
std::string propertyTrackKey(const std::string& targetId,
                             const std::string& property);

// Custom Lua interpolation callback. The Lua host must pass a sandboxed,
// deterministic function; output is validated against the property type.
using CustomInterpolationFn =
    std::function<nlohmann::json(const nlohmann::json& from,
                                 const nlohmann::json& to,
                                 double t,
                                 const std::string& interpolatorId)>;

// Host-validated deterministic custom interpolation names available when no
// Lua callback is supplied (console/default path): ease_quad,
// ease_smoothstep, ease_cubic_in_out. Unknown ids are rejected; no code eval.
bool applyValidatedCustomInterpolator(const std::string& interpolatorId,
                                      const nlohmann::json& from,
                                      const nlohmann::json& to, double t,
                                      nlohmann::json& outValue,
                                      std::string* error = nullptr);

// Evaluate one property at time_us. Exact keyframe times always return the
// stored value exactly. Before/after the key range the first/last value holds.
// Interpolation mode is read from the left (earlier) keyframe.
bool evaluatePropertyTrack(const PropertyTrack& track, std::int64_t time_us,
                           nlohmann::json& outValue,
                           const CustomInterpolationFn* custom = nullptr,
                           std::string* error = nullptr);

// Deterministic keyframe edit operations. These are model primitives for the
// C01 operation applier; they do not emit events or own undo history.
bool insertPropertyKeyframe(PropertyTrack& track, const PropertyKeyframe& keyframe,
                            bool replaceSameTime, std::string* error = nullptr);
bool updatePropertyKeyframe(PropertyTrack& track, const std::string& id,
                            const PropertyKeyframe& updated,
                            std::string* error = nullptr);
bool deletePropertyKeyframe(PropertyTrack& track, const std::string& id,
                            std::string* error = nullptr);
bool movePropertyKeyframe(PropertyTrack& track, const std::string& id,
                          std::int64_t newTimeUs, std::string* error = nullptr);
bool copyPropertyKeyframe(const PropertyTrack& track, const std::string& id,
                          nlohmann::json& outClipboard,
                          std::string* error = nullptr);
bool pastePropertyKeyframe(PropertyTrack& track, const nlohmann::json& clipboard,
                           std::int64_t timeOffsetUs, bool replaceSameTime,
                           std::string* error = nullptr);

} // namespace MimitaCreative
