// C04 shared creative property, keyframe and interpolation model.
#include "creative/creative-property.h"

#include <algorithm>
#include <cmath>
#include <limits>

#include "worldproject/world-project-sha256.h"

namespace MimitaCreative {

namespace {

void setError(std::string* error, const std::string& message)
{
    if (error) *error = message;
}

bool finiteNumber(const nlohmann::json& value)
{
    return value.is_number() && std::isfinite(value.get<double>());
}

bool numericVector(const nlohmann::json& value, std::size_t count)
{
    if (!value.is_array() || value.size() != count) return false;
    for (const auto& element : value)
        if (!finiteNumber(element)) return false;
    return true;
}

const char* typeNameInternal(PropertyType type)
{
    switch (type) {
        case PropertyType::Scalar: return "scalar";
        case PropertyType::Vector2: return "vector2";
        case PropertyType::Vector3: return "vector3";
        case PropertyType::Vector4: return "vector4";
        case PropertyType::Color: return "color";
        case PropertyType::Position: return "position";
        case PropertyType::Rotation: return "rotation";
        case PropertyType::Scale: return "scale";
        case PropertyType::Boolean: return "boolean";
        case PropertyType::Enum: return "enum";
        case PropertyType::String: return "string";
    }
    return "scalar";
}

const char* interpolationNameInternal(InterpolationMode mode)
{
    switch (mode) {
        case InterpolationMode::Constant: return "constant";
        case InterpolationMode::Linear: return "linear";
        case InterpolationMode::CubicBezier: return "cubic_bezier";
        case InterpolationMode::QuaternionNlerp: return "quaternion_nlerp";
        case InterpolationMode::QuaternionSlerp: return "quaternion_slerp";
        case InterpolationMode::CustomLua: return "custom_lua";
    }
    return "constant";
}

bool isDiscreteType(PropertyType type)
{
    return type == PropertyType::Boolean || type == PropertyType::Enum ||
           type == PropertyType::String;
}

bool isNumericType(PropertyType type)
{
    return type == PropertyType::Scalar || type == PropertyType::Vector2 ||
           type == PropertyType::Vector3 || type == PropertyType::Vector4 ||
           type == PropertyType::Color || type == PropertyType::Position ||
           type == PropertyType::Scale;
}

nlohmann::json lerpValue(PropertyType type, const nlohmann::json& a,
                         const nlohmann::json& b, double t)
{
    if (type == PropertyType::Scalar) {
        const double av = a.get<double>();
        const double bv = b.get<double>();
        return av + (bv - av) * t;
    }
    nlohmann::json out = nlohmann::json::array();
    for (std::size_t i = 0; i < a.size() && i < b.size(); ++i) {
        const double av = a[i].get<double>();
        const double bv = b[i].get<double>();
        out.push_back(av + (bv - av) * t);
    }
    return out;
}

bool quaternionValues(const nlohmann::json& value, double q[4])
{
    if (!value.is_array() || value.size() != 4) return false;
    for (int i = 0; i < 4; ++i) {
        if (!finiteNumber(value[i])) return false;
        q[i] = value[i].get<double>();
    }
    return true;
}

nlohmann::json quaternionJson(const double q[4])
{
    return nlohmann::json::array({q[0], q[1], q[2], q[3]});
}

void normalizeQuaternion(double q[4])
{
    const double length =
        std::sqrt(q[0] * q[0] + q[1] * q[1] + q[2] * q[2] + q[3] * q[3]);
    if (length <= std::numeric_limits<double>::epsilon()) return;
    for (int i = 0; i < 4; ++i) q[i] /= length;
}

nlohmann::json nlerpQuaternion(const nlohmann::json& a, const nlohmann::json& b,
                               double t)
{
    double qa[4]{};
    double qb[4]{};
    if (!quaternionValues(a, qa) || !quaternionValues(b, qb)) return a;
    double out[4]{};
    for (int i = 0; i < 4; ++i) out[i] = qa[i] + (qb[i] - qa[i]) * t;
    normalizeQuaternion(out);
    return quaternionJson(out);
}

nlohmann::json slerpQuaternion(const nlohmann::json& a, const nlohmann::json& b,
                               double t)
{
    double qa[4]{};
    double qb[4]{};
    if (!quaternionValues(a, qa) || !quaternionValues(b, qb)) return a;
    normalizeQuaternion(qa);
    normalizeQuaternion(qb);
    double dot = 0.0;
    for (int i = 0; i < 4; ++i) dot += qa[i] * qb[i];
    if (dot < 0.0) {
        for (int i = 0; i < 4; ++i) qb[i] = -qb[i];
        dot = -dot;
    }
    double out[4]{};
    if (dot > 0.9995) {
        for (int i = 0; i < 4; ++i) out[i] = qa[i] + (qb[i] - qa[i]) * t;
    } else {
        const double clamped = std::clamp(dot, -1.0, 1.0);
        const double theta = std::acos(clamped);
        const double sinTheta = std::sin(theta);
        const double wa = std::sin((1.0 - t) * theta) / sinTheta;
        const double wb = std::sin(t * theta) / sinTheta;
        for (int i = 0; i < 4; ++i) out[i] = wa * qa[i] + wb * qb[i];
    }
    normalizeQuaternion(out);
    return quaternionJson(out);
}

double bezierCoordinate(double u, double p1, double p2)
{
    const double oneMinus = 1.0 - u;
    return 3.0 * oneMinus * oneMinus * u * p1 +
           3.0 * oneMinus * u * u * p2 + u * u * u;
}

} // namespace

const char* propertyTypeName(PropertyType type)
{
    return typeNameInternal(type);
}

bool parsePropertyType(const std::string& name, PropertyType& out)
{
    static const PropertyType values[] = {
        PropertyType::Scalar, PropertyType::Vector2, PropertyType::Vector3,
        PropertyType::Vector4, PropertyType::Color, PropertyType::Position,
        PropertyType::Rotation, PropertyType::Scale, PropertyType::Boolean,
        PropertyType::Enum, PropertyType::String,
    };
    for (PropertyType value : values) {
        if (name == typeNameInternal(value)) {
            out = value;
            return true;
        }
    }
    return false;
}

const char* interpolationModeName(InterpolationMode mode)
{
    return interpolationNameInternal(mode);
}

bool parseInterpolationMode(const std::string& name, InterpolationMode& out)
{
    if (name == "constant" || name == "step" || name == "cut") {
        out = InterpolationMode::Constant;
        return true;
    }
    if (name == "linear") {
        out = InterpolationMode::Linear;
        return true;
    }
    if (name == "cubic_bezier" || name == "bezier" || name == "cubic") {
        out = InterpolationMode::CubicBezier;
        return true;
    }
    if (name == "quaternion_nlerp" || name == "nlerp") {
        out = InterpolationMode::QuaternionNlerp;
        return true;
    }
    if (name == "quaternion_slerp" || name == "slerp") {
        out = InterpolationMode::QuaternionSlerp;
        return true;
    }
    if (name == "custom_lua" || name == "custom") {
        out = InterpolationMode::CustomLua;
        return true;
    }
    return false;
}

bool propertyTypeSupportsInterpolation(PropertyType type, InterpolationMode mode)
{
    if (isDiscreteType(type)) return mode == InterpolationMode::Constant;
    if (type == PropertyType::Rotation) {
        return mode == InterpolationMode::Constant ||
               mode == InterpolationMode::Linear ||
               mode == InterpolationMode::CubicBezier ||
               mode == InterpolationMode::QuaternionNlerp ||
               mode == InterpolationMode::QuaternionSlerp ||
               mode == InterpolationMode::CustomLua;
    }
    if (isNumericType(type)) {
        return mode == InterpolationMode::Constant ||
               mode == InterpolationMode::Linear ||
               mode == InterpolationMode::CubicBezier ||
               mode == InterpolationMode::CustomLua;
    }
    return false;
}

std::vector<InterpolationMode> interpolationModesFor(PropertyType type)
{
    static const InterpolationMode all[] = {
        InterpolationMode::Constant,
        InterpolationMode::Linear,
        InterpolationMode::CubicBezier,
        InterpolationMode::QuaternionNlerp,
        InterpolationMode::QuaternionSlerp,
        InterpolationMode::CustomLua,
    };
    std::vector<InterpolationMode> out;
    for (InterpolationMode mode : all)
        if (propertyTypeSupportsInterpolation(type, mode)) out.push_back(mode);
    return out;
}

std::string propertyTrackKey(const std::string& targetId,
                             const std::string& property)
{
    return targetId + "/" + property;
}

bool applyValidatedCustomInterpolator(const std::string& interpolatorId,
                                      const nlohmann::json& from,
                                      const nlohmann::json& to, double t,
                                      nlohmann::json& outValue,
                                      std::string* error)
{
    double eased = t;
    if (interpolatorId == "ease_quad") {
        eased = t * t;
    } else if (interpolatorId == "ease_smoothstep") {
        eased = t * t * (3.0 - 2.0 * t);
    } else if (interpolatorId == "ease_cubic_in_out") {
        eased = t < 0.5 ? 4.0 * t * t * t
                        : 1.0 - std::pow(-2.0 * t + 2.0, 3.0) / 2.0;
    } else {
        setError(error, "unknown validated custom interpolator: " +
                            interpolatorId);
        return false;
    }
    if (from.is_number() && to.is_number()) {
        const double a = from.get<double>();
        const double b = to.get<double>();
        outValue = a + (b - a) * eased;
        return true;
    }
    if (from.is_array() && to.is_array() && from.size() == to.size()) {
        outValue = nlohmann::json::array();
        for (std::size_t i = 0; i < from.size(); ++i) {
            if (!from[i].is_number() || !to[i].is_number()) {
                setError(error, "validated custom interpolator requires numeric components");
                return false;
            }
            const double a = from[i].get<double>();
            const double b = to[i].get<double>();
            outValue.push_back(a + (b - a) * eased);
        }
        return true;
    }
    setError(error, "validated custom interpolator requires scalar or numeric vector");
    return false;
}

bool validateBezier(const BezierEasing& bezier, std::string* error)
{
    if (!std::isfinite(bezier.x1) || !std::isfinite(bezier.y1) ||
        !std::isfinite(bezier.x2) || !std::isfinite(bezier.y2)) {
        setError(error, "bezier control point is not finite");
        return false;
    }
    if (bezier.x1 < 0.0 || bezier.x1 > 1.0 || bezier.x2 < 0.0 ||
        bezier.x2 > 1.0) {
        setError(error, "bezier x control points must be in [0,1]");
        return false;
    }
    return true;
}

double evaluateBezier(const BezierEasing& bezier, double x)
{
    if (x <= 0.0) return 0.0;
    if (x >= 1.0) return 1.0;
    // Solve x(u) = x by Newton iteration with bisection fallback.
    double low = 0.0;
    double high = 1.0;
    double u = x;
    for (int i = 0; i < 8; ++i) {
        const double fx = bezierCoordinate(u, bezier.x1, bezier.x2) - x;
        if (std::abs(fx) < 1e-12) break;
        if (fx < 0.0) low = u;
        else high = u;
        const double oneMinus = 1.0 - u;
        const double dx = 3.0 * oneMinus * oneMinus * bezier.x1 +
                          6.0 * oneMinus * u * (bezier.x2 - bezier.x1) +
                          3.0 * u * u * (1.0 - bezier.x2);
        double next = dx > 1e-9 ? u - fx / dx : (low + high) * 0.5;
        if (next < low || next > high) next = (low + high) * 0.5;
        u = next;
    }
    return bezierCoordinate(u, bezier.y1, bezier.y2);
}

bool validatePropertyValue(PropertyType type, const nlohmann::json& value,
                           std::string* error)
{
    switch (type) {
        case PropertyType::Scalar:
            if (finiteNumber(value)) return true;
            break;
        case PropertyType::Vector2:
            if (numericVector(value, 2)) return true;
            break;
        case PropertyType::Vector3:
        case PropertyType::Position:
        case PropertyType::Scale:
            if (numericVector(value, 3)) return true;
            break;
        case PropertyType::Vector4:
        case PropertyType::Color:
            if (numericVector(value, 4)) return true;
            break;
        case PropertyType::Rotation: {
            double q[4]{};
            if (quaternionValues(value, q)) {
                const double norm = std::sqrt(q[0] * q[0] + q[1] * q[1] +
                                              q[2] * q[2] + q[3] * q[3]);
                if (norm > 1e-12) return true;
                setError(error, "rotation quaternion must be non-zero");
                return false;
            }
            break;
        }
        case PropertyType::Boolean:
            if (value.is_boolean()) return true;
            break;
        case PropertyType::Enum:
            if (value.is_number_integer() || value.is_number_unsigned() ||
                value.is_string())
                return true;
            break;
        case PropertyType::String:
            if (value.is_string()) return true;
            break;
    }
    setError(error, "invalid value for property type " +
                        std::string(typeNameInternal(type)));
    return false;
}

bool validatePropertyKeyframe(PropertyType type, const PropertyKeyframe& keyframe,
                              std::string* error)
{
    if (keyframe.id.empty()) {
        setError(error, "keyframe id must not be empty");
        return false;
    }
    if (!validatePropertyValue(type, keyframe.value, error)) return false;
    if (!propertyTypeSupportsInterpolation(type, keyframe.interpolation)) {
        setError(error, std::string("interpolation ") +
                            interpolationNameInternal(keyframe.interpolation) +
                            " not supported for property type " +
                            typeNameInternal(type));
        return false;
    }
    if (keyframe.interpolation == InterpolationMode::CubicBezier) {
        if (!validateBezier(keyframe.bezier, error)) return false;
    }
    if (keyframe.interpolation == InterpolationMode::CustomLua &&
        keyframe.custom_interpolator.empty()) {
        setError(error, "custom_lua interpolation requires custom_interpolator");
        return false;
    }
    return true;
}

nlohmann::json propertyKeyframeToJson(const PropertyKeyframe& keyframe)
{
    nlohmann::json out;
    out["id"] = keyframe.id;
    out["time_us"] = keyframe.time_us;
    out["value"] = keyframe.value;
    out["interpolation"] = interpolationNameInternal(keyframe.interpolation);
    if (keyframe.interpolation == InterpolationMode::CubicBezier) {
        out["bezier"] = {
            {"x1", keyframe.bezier.x1}, {"y1", keyframe.bezier.y1},
            {"x2", keyframe.bezier.x2}, {"y2", keyframe.bezier.y2},
        };
    }
    if (keyframe.interpolation == InterpolationMode::CustomLua)
        out["custom_interpolator"] = keyframe.custom_interpolator;
    return out;
}

bool propertyKeyframeFromJson(const nlohmann::json& json, PropertyKeyframe& out,
                              std::string* error)
{
    if (!json.is_object()) {
        setError(error, "keyframe must be an object");
        return false;
    }
    PropertyKeyframe result;
    result.id = json.value("id", std::string());
    if (!json.contains("time_us") || !json["time_us"].is_number_integer()) {
        setError(error, "keyframe time_us must be an integer");
        return false;
    }
    result.time_us = json["time_us"].get<std::int64_t>();
    if (!json.contains("value")) {
        setError(error, "keyframe value is required");
        return false;
    }
    result.value = json["value"];
    const std::string mode = json.value("interpolation", std::string("constant"));
    if (!parseInterpolationMode(mode, result.interpolation)) {
        setError(error, "unknown interpolation mode: " + mode);
        return false;
    }
    if (json.contains("bezier") && json["bezier"].is_object()) {
        const auto& bezier = json["bezier"];
        result.bezier.x1 = bezier.value("x1", 0.0);
        result.bezier.y1 = bezier.value("y1", 0.0);
        result.bezier.x2 = bezier.value("x2", 1.0);
        result.bezier.y2 = bezier.value("y2", 1.0);
    }
    result.custom_interpolator = json.value("custom_interpolator", std::string());
    out = result;
    return true;
}

bool PropertyTrack::validate(std::string* error) const
{
    if (property.empty()) {
        setError(error, "track property must not be empty");
        return false;
    }
    std::int64_t previousTime = 0;
    bool hasPrevious = false;
    for (const auto& keyframe : keyframes) {
        if (!validatePropertyKeyframe(type, keyframe, error)) return false;
        if (hasPrevious && keyframe.time_us <= previousTime) {
            setError(error, "keyframes must have strictly increasing time_us");
            return false;
        }
        previousTime = keyframe.time_us;
        hasPrevious = true;
    }
    for (std::size_t i = 0; i < keyframes.size(); ++i)
        for (std::size_t j = i + 1; j < keyframes.size(); ++j)
            if (keyframes[i].id == keyframes[j].id) {
                setError(error, "duplicate keyframe id: " + keyframes[i].id);
                return false;
            }
    return true;
}

nlohmann::json PropertyTrack::toJson() const
{
    nlohmann::json out;
    out["schema_version"] = 1;
    out["target_id"] = target_id;
    out["property"] = property;
    out["type"] = typeNameInternal(type);
    out["keyframes"] = nlohmann::json::array();
    for (const auto& keyframe : keyframes)
        out["keyframes"].push_back(propertyKeyframeToJson(keyframe));
    return out;
}

bool PropertyTrack::fromJson(const nlohmann::json& json, PropertyTrack& out,
                             std::string* error)
{
    if (!json.is_object()) {
        setError(error, "track must be an object");
        return false;
    }
    PropertyTrack result;
    result.target_id = json.value("target_id", std::string());
    result.property = json.value("property", std::string());
    const std::string typeName = json.value("type", std::string("scalar"));
    if (!parsePropertyType(typeName, result.type)) {
        setError(error, "unknown property type: " + typeName);
        return false;
    }
    if (json.contains("keyframes")) {
        if (!json["keyframes"].is_array()) {
            setError(error, "track keyframes must be an array");
            return false;
        }
        for (const auto& item : json["keyframes"]) {
            PropertyKeyframe keyframe;
            if (!propertyKeyframeFromJson(item, keyframe, error)) return false;
            result.keyframes.push_back(std::move(keyframe));
        }
    }
    if (!result.validate(error)) return false;
    out = std::move(result);
    return true;
}

std::string PropertyTrack::canonicalHash() const
{
    return MimitaWorldProject::sha256Hex(toJson().dump());
}

const PropertyKeyframe* PropertyTrack::findById(const std::string& id) const
{
    for (const auto& keyframe : keyframes)
        if (keyframe.id == id) return &keyframe;
    return nullptr;
}

const PropertyKeyframe* PropertyTrack::findByTime(std::int64_t time_us) const
{
    for (const auto& keyframe : keyframes)
        if (keyframe.time_us == time_us) return &keyframe;
    return nullptr;
}

bool evaluatePropertyTrack(const PropertyTrack& track, std::int64_t time_us,
                           nlohmann::json& outValue,
                           const CustomInterpolationFn* custom,
                           std::string* error)
{
    if (!track.validate(error)) return false;
    if (track.keyframes.empty()) {
        setError(error, "cannot evaluate an empty property track");
        return false;
    }
    for (const auto& keyframe : track.keyframes) {
        if (keyframe.time_us == time_us) {
            outValue = keyframe.value;
            return true;
        }
    }
    if (time_us < track.keyframes.front().time_us) {
        outValue = track.keyframes.front().value;
        return true;
    }
    if (time_us > track.keyframes.back().time_us) {
        outValue = track.keyframes.back().value;
        return true;
    }
    const PropertyKeyframe* left = &track.keyframes.front();
    const PropertyKeyframe* right = &track.keyframes.back();
    for (std::size_t i = 0; i + 1 < track.keyframes.size(); ++i) {
        if (track.keyframes[i].time_us <= time_us &&
            time_us < track.keyframes[i + 1].time_us) {
            left = &track.keyframes[i];
            right = &track.keyframes[i + 1];
            break;
        }
    }
    if (!validatePropertyKeyframe(track.type, *left, error)) return false;
    const double span =
        static_cast<double>(right->time_us - left->time_us);
    double t = span > 0.0
                   ? static_cast<double>(time_us - left->time_us) / span
                   : 0.0;
    t = std::clamp(t, 0.0, 1.0);
    const InterpolationMode mode = left->interpolation;
    if (!propertyTypeSupportsInterpolation(track.type, mode)) {
        setError(error, "interpolation mode not supported for track type");
        return false;
    }
    switch (mode) {
        case InterpolationMode::Constant:
            outValue = left->value;
            return true;
        case InterpolationMode::Linear:
            if (track.type == PropertyType::Rotation)
                outValue = nlerpQuaternion(left->value, right->value, t);
            else
                outValue = lerpValue(track.type, left->value, right->value, t);
            return true;
        case InterpolationMode::CubicBezier: {
            const double eased = evaluateBezier(left->bezier, t);
            if (track.type == PropertyType::Rotation)
                outValue = nlerpQuaternion(left->value, right->value, eased);
            else
                outValue = lerpValue(track.type, left->value, right->value, eased);
            return true;
        }
        case InterpolationMode::QuaternionNlerp:
            if (track.type != PropertyType::Rotation) {
                setError(error, "quaternion_nlerp requires a rotation property");
                return false;
            }
            outValue = nlerpQuaternion(left->value, right->value, t);
            return true;
        case InterpolationMode::QuaternionSlerp:
            if (track.type != PropertyType::Rotation) {
                setError(error, "quaternion_slerp requires a rotation property");
                return false;
            }
            outValue = slerpQuaternion(left->value, right->value, t);
            return true;
        case InterpolationMode::CustomLua: {
            if (!custom || !*custom) {
                setError(error, "custom_lua interpolator callback is not registered");
                return false;
            }
            if (left->custom_interpolator.empty()) {
                setError(error, "custom_lua keyframe has no interpolator id");
                return false;
            }
            nlohmann::json result =
                (*custom)(left->value, right->value, t, left->custom_interpolator);
            std::string valueError;
            if (!validatePropertyValue(track.type, result, &valueError)) {
                setError(error, "custom_lua interpolator returned invalid value: " +
                                    valueError);
                return false;
            }
            outValue = std::move(result);
            return true;
        }
    }
    setError(error, "unknown interpolation mode");
    return false;
}

bool insertPropertyKeyframe(PropertyTrack& track, const PropertyKeyframe& keyframe,
                            bool replaceSameTime, std::string* error)
{
    PropertyTrack candidate = track;
    if (!validatePropertyKeyframe(candidate.type, keyframe, error)) return false;
    if (candidate.findById(keyframe.id)) {
        setError(error, "duplicate keyframe id: " + keyframe.id);
        return false;
    }
    candidate.keyframes.push_back(keyframe);
    std::sort(candidate.keyframes.begin(), candidate.keyframes.end(),
              [](const PropertyKeyframe& a, const PropertyKeyframe& b) {
                  return a.time_us < b.time_us;
              });
    if (!replaceSameTime) {
        for (std::size_t i = 1; i < candidate.keyframes.size(); ++i) {
            if (candidate.keyframes[i].time_us ==
                candidate.keyframes[i - 1].time_us) {
                setError(error, "keyframe already exists at time_us=" +
                                    std::to_string(keyframe.time_us));
                return false;
            }
        }
    } else {
        std::vector<PropertyKeyframe> filtered;
        for (const auto& item : candidate.keyframes) {
            if (item.time_us == keyframe.time_us && item.id != keyframe.id)
                continue;
            filtered.push_back(item);
        }
        candidate.keyframes = std::move(filtered);
    }
    if (!candidate.validate(error)) return false;
    track = std::move(candidate);
    return true;
}

bool updatePropertyKeyframe(PropertyTrack& track, const std::string& id,
                            const PropertyKeyframe& updated,
                            std::string* error)
{
    PropertyTrack candidate = track;
    bool found = false;
    for (auto& item : candidate.keyframes) {
        if (item.id != id) continue;
        PropertyKeyframe replacement = updated;
        if (replacement.id.empty()) replacement.id = id;
        if (replacement.id != id) {
            setError(error, "update cannot change keyframe id");
            return false;
        }
        item = replacement;
        found = true;
        break;
    }
    if (!found) {
        setError(error, "keyframe not found: " + id);
        return false;
    }
    std::sort(candidate.keyframes.begin(), candidate.keyframes.end(),
              [](const PropertyKeyframe& a, const PropertyKeyframe& b) {
                  return a.time_us < b.time_us;
              });
    if (!candidate.validate(error)) return false;
    track = std::move(candidate);
    return true;
}

bool deletePropertyKeyframe(PropertyTrack& track, const std::string& id,
                            std::string* error)
{
    PropertyTrack candidate = track;
    const auto before = candidate.keyframes.size();
    candidate.keyframes.erase(
        std::remove_if(candidate.keyframes.begin(), candidate.keyframes.end(),
                       [&](const PropertyKeyframe& item) {
                           return item.id == id;
                       }),
        candidate.keyframes.end());
    if (candidate.keyframes.size() == before) {
        setError(error, "keyframe not found: " + id);
        return false;
    }
    if (!candidate.validate(error)) return false;
    track = std::move(candidate);
    return true;
}

bool movePropertyKeyframe(PropertyTrack& track, const std::string& id,
                          std::int64_t newTimeUs, std::string* error)
{
    PropertyTrack candidate = track;
    const PropertyKeyframe* existing = candidate.findById(id);
    if (!existing) {
        setError(error, "keyframe not found: " + id);
        return false;
    }
    if (existing->time_us == newTimeUs) return true;
    for (const auto& item : candidate.keyframes) {
        if (item.id != id && item.time_us == newTimeUs) {
            setError(error, "keyframe already exists at target time");
            return false;
        }
    }
    for (auto& item : candidate.keyframes) {
        if (item.id == id) {
            item.time_us = newTimeUs;
            break;
        }
    }
    std::sort(candidate.keyframes.begin(), candidate.keyframes.end(),
              [](const PropertyKeyframe& a, const PropertyKeyframe& b) {
                  return a.time_us < b.time_us;
              });
    if (!candidate.validate(error)) return false;
    track = std::move(candidate);
    return true;
}

bool copyPropertyKeyframe(const PropertyTrack& track, const std::string& id,
                          nlohmann::json& outClipboard,
                          std::string* error)
{
    const PropertyKeyframe* keyframe = track.findById(id);
    if (!keyframe) {
        setError(error, "keyframe not found: " + id);
        return false;
    }
    outClipboard = {
        {"schema_version", 1},
        {"source_target_id", track.target_id},
        {"source_property", track.property},
        {"type", typeNameInternal(track.type)},
        {"keyframe", propertyKeyframeToJson(*keyframe)},
    };
    return true;
}

bool pastePropertyKeyframe(PropertyTrack& track, const nlohmann::json& clipboard,
                           std::int64_t timeOffsetUs, bool replaceSameTime,
                           std::string* error)
{
    if (!clipboard.is_object() || !clipboard.contains("keyframe") ||
        !clipboard.contains("type")) {
        setError(error, "invalid keyframe clipboard payload");
        return false;
    }
    if (clipboard.value("type", std::string()) != typeNameInternal(track.type)) {
        setError(error, "clipboard property type does not match target track");
        return false;
    }
    PropertyKeyframe keyframe;
    if (!propertyKeyframeFromJson(clipboard["keyframe"], keyframe, error))
        return false;
    keyframe.time_us += timeOffsetUs;
    if (track.findById(keyframe.id)) {
        const std::string base = keyframe.id + "_paste";
        std::string candidate = base;
        int suffix = 2;
        while (track.findById(candidate))
            candidate = base + "_" + std::to_string(suffix++);
        keyframe.id = candidate;
    }
    return insertPropertyKeyframe(track, keyframe, replaceSameTime, error);
}

} // namespace MimitaCreative
