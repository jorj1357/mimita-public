// 2026-12-21
#include "motion/motion-policy.h"
#include <nlohmann/json.hpp>
#include "physics/movement/movement-config-types.h"

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cctype>
#include <chrono>
#include <mutex>
#include <thread>
#include <unordered_map>

#include "debug/structured-log.h"

namespace LuauMotionPolicy {

namespace {

using json = nlohmann::json;

struct Slot
{
    mutable std::mutex mutex;
    PolicyPtr policy;
    std::string signature;
    std::string canonicalJson;
    std::uint64_t revision = 0;
    bool dirty = false;
};

Slot gServerSlot;
Slot gClientSlot;
std::mutex gThreadMutex;
std::thread::id gServerThread;
std::thread::id gClientThread;
bool gHasServerThread = false;
bool gHasClientThread = false;
std::atomic<std::uint64_t> gNextRevision{1};

struct SampleGate
{
    std::uint64_t lastTick = 0;
    bool emitted = false;
};
std::mutex gSampleMutex;
std::unordered_map<std::string, SampleGate> gSampleGates;

std::string lower(std::string value)
{
    for (char& c : value)
        c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return value;
}

bool finite(float value) { return std::isfinite(value); }

bool readNumber(const json& object, const char* key, float& out,
                float minValue, float maxValue, bool required,
                const std::string& section, std::string& error)
{
    if (!object.contains(key))
    {
        if (required)
        {
            error = section + "." + key + " is required";
            return false;
        }
        return true;
    }
    if (!object[key].is_number())
    {
        error = section + "." + key + " must be a number";
        return false;
    }
    const float value = object[key].get<float>();
    if (!finite(value) || value < minValue || value > maxValue)
    {
        error = section + "." + key + " out of range [" +
                std::to_string(minValue) + ", " + std::to_string(maxValue) + "]";
        return false;
    }
    out = value;
    return true;
}

bool readBool(const json& object, const char* key, bool& out,
              const std::string& section, std::string& error)
{
    if (!object.contains(key))
        return true;
    if (!object[key].is_boolean())
    {
        error = section + "." + key + " must be a boolean";
        return false;
    }
    out = object[key].get<bool>();
    return true;
}

bool readString(const json& object, const char* key, std::string& out,
                const std::string& section, std::string& error)
{
    if (!object.contains(key))
        return true;
    if (!object[key].is_string())
    {
        error = section + "." + key + " must be a string";
        return false;
    }
    out = object[key].get<std::string>();
    return true;
}

bool validClipName(const std::string& name)
{
    if (name.empty() || name.size() > 128)
        return false;
    for (unsigned char c : name)
    {
        if (!(std::isalnum(c) || c == '_' || c == '-' || c == '.' || c == ':'))
            return false;
    }
    return true;
}

bool validPartName(const std::string& name)
{
    return name == "head" || name == "torso" ||
           name == "leftArm" || name == "rightArm" ||
           name == "leftLeg" || name == "rightLeg";
}

int partIndex(const std::string& name)
{
    if (name == "head") return 0;
    if (name == "torso") return 1;
    if (name == "leftArm") return 2;
    if (name == "rightArm") return 3;
    if (name == "leftLeg") return 4;
    if (name == "rightLeg") return 5;
    return -1;
}

bool readVec3(const json& object, const char* key, glm::vec3& out,
              float minValue, float maxValue, bool required,
              const std::string& section, std::string& error)
{
    if (!object.contains(key))
    {
        if (required)
        {
            error = section + "." + key + " is required";
            return false;
        }
        return true;
    }
    const json& value = object[key];
    if (!value.is_array() || value.size() != 3)
    {
        error = section + "." + key + " must be an array of 3 numbers";
        return false;
    }
    for (int i = 0; i < 3; ++i)
    {
        if (!value[i].is_number())
        {
            error = section + "." + key + " must contain numbers";
            return false;
        }
        const float v = value[i].get<float>();
        if (!finite(v) || v < minValue || v > maxValue)
        {
            error = section + "." + key + " out of range [" +
                    std::to_string(minValue) + ", " +
                    std::to_string(maxValue) + "]";
            return false;
        }
        if (i == 0) out.x = v;
        else if (i == 1) out.y = v;
        else out.z = v;
    }
    return true;
}

bool parseMovement(const json& spec, MotionMovementPolicy& out,
                   std::string& error)
{
    out = MotionMovementPolicy{};
    if (!spec.is_object())
    {
        error = "movement must be an object";
        return false;
    }
    out.enabled = true;
    if (!readString(spec, "mode", out.mode, "movement", error)) return false;
    out.mode = lower(out.mode);
    if (out.mode != "mimita" && out.mode != "accel" &&
        out.mode != "source" && out.mode != "smash")
    {
        error = "movement.mode must be mimita, accel, source or smash";
        return false;
    }
    if (!readString(spec, "ground_direction_mode", out.groundDirectionMode, "movement", error)) return false;
    out.groundDirectionMode = lower(out.groundDirectionMode);
    if (out.groundDirectionMode != "source" && out.groundDirectionMode != "direct")
    {
        error = "movement.ground_direction_mode must be source or direct";
        return false;
    }
    if (out.groundDirectionMode == "direct" && out.mode != "source")
    {
        error = "movement.ground_direction_mode direct requires source mode";
        return false;
    }
    if (!readNumber(spec, "ground_speed", out.groundSpeed, 0.5f, 60.0f, true, "movement", error)) return false;
    if (!readNumber(spec, "ground_acceleration", out.groundAcceleration, 0.0f, 5000.0f, true, "movement", error)) return false;
    if (!readNumber(spec, "ground_deceleration", out.groundDeceleration, 0.0f, 5000.0f, false, "movement", error)) return false;
    if (!readNumber(spec, "friction", out.friction, 0.0f, 200.0f, true, "movement", error)) return false;
    if (!readNumber(spec, "stopspeed", out.stopspeed, 0.0f, 100.0f, false, "movement", error)) return false;
    out.airSpeed = out.groundSpeed;
    if (!readNumber(spec, "air_speed", out.airSpeed, 0.5f, 60.0f, false, "movement", error)) return false;
    if (!readNumber(spec, "air_acceleration", out.airAcceleration, 0.0f, 5000.0f, true, "movement", error)) return false;
    if (!readNumber(spec, "air_max_wishspeed", out.airMaxWishspeed, 0.0f, 100.0f, false, "movement", error)) return false;
    if (!readNumber(spec, "air_control", out.airControl, 0.0f, 1.0f, false, "movement", error)) return false;
    if (!readNumber(spec, "air_speed_gain_multiplier", out.airSpeedGainMultiplier, 0.0f, 20.0f, false, "movement", error)) return false;
    if (!readNumber(spec, "jump_velocity", out.jumpVelocity, 0.0f, 100.0f, true, "movement", error)) return false;
    if (!readNumber(spec, "gravity", out.gravity, -200.0f, 0.0f, true, "movement", error)) return false;
    if (!readNumber(spec, "max_fall_speed", out.maxFallSpeed, 1.0f, 500.0f, false, "movement", error)) return false;
    if (!readNumber(spec, "jump_buffer_time", out.jumpBufferTime, 0.0f, 1.0f, false, "movement", error)) return false;
    if (!readNumber(spec, "coyote_time", out.coyoteTime, 0.0f, 1.0f, false, "movement", error)) return false;
    if (!readNumber(spec, "crouch_speed", out.crouchSpeed, 0.0f, 60.0f, false, "movement", error)) return false;
    if (spec.contains("max_air_jumps"))
    {
        if (!spec["max_air_jumps"].is_number_integer())
        {
            error = "movement.max_air_jumps must be an integer";
            return false;
        }
        out.maxAirJumps = spec["max_air_jumps"].get<int>();
        if (out.maxAirJumps < 0 || out.maxAirJumps > 5)
        {
            error = "movement.max_air_jumps out of range [0, 5]";
            return false;
        }
    }
    if (!readBool(spec, "air_strafing", out.airStrafing, "movement", error)) return false;
    if (!readBool(spec, "auto_bhop", out.autoBhop, "movement", error)) return false;
    bool dash = out.dashEnabled, downDash = out.downDashEnabled, freeze = out.freezeEnabled;
    if (!readBool(spec, "dash", dash, "movement", error)) return false;
    if (!readBool(spec, "down_dash", downDash, "movement", error)) return false;
    if (!readBool(spec, "freeze", freeze, "movement", error)) return false;
    out.dashEnabled = dash;
    out.downDashEnabled = downDash;
    out.freezeEnabled = freeze;
    return true;
}

bool parseCamera(const json& spec, MotionCameraPolicy& out,
                 std::string& error)
{
    out = MotionCameraPolicy{};
    if (!spec.is_object())
    {
        error = "camera must be an object";
        return false;
    }
    out.enabled = true;
    if (!readNumber(spec, "base_fov", out.baseFov, 30.0f, 130.0f, true, "camera", error)) return false;
    if (!readNumber(spec, "aim_fov_scale", out.aimFovScale, 0.05f, 1.0f, false, "camera", error)) return false;
    if (!readNumber(spec, "aim_transition_seconds", out.aimTransitionSeconds, 0.0f, 2.0f, false, "camera", error)) return false;
    if (!readNumber(spec, "transition_seconds", out.transitionSeconds, 0.0f, 2.0f, false, "camera", error)) return false;
    if (!readString(spec, "aim_input", out.aimInput, "camera", error)) return false;
    if (!readString(spec, "easing", out.easing, "camera", error)) return false;
    out.aimInput = lower(out.aimInput);
    if (out.aimInput != "right_mouse" && out.aimInput != "none")
    {
        error = "camera.aim_input must be right_mouse or none";
        return false;
    }
    const std::string easing = lower(out.easing);
    if (easing != "linear" && easing != "ease_in" && easing != "ease_out" &&
        easing != "ease_in_out" && easing != "exponential" &&
        easing != "bounce")
    {
        error = "camera.easing is not a supported easing";
        return false;
    }
    out.easing = easing;
    return true;
}

bool parseProcedural(const json& spec, MotionProceduralPolicy& out,
                     std::string& error)
{
    out = MotionProceduralPolicy{};
    if (!spec.is_object())
    {
        error = "animation.procedural must be an object";
        return false;
    }
    out.enabled = true;
    if (!readBool(spec, "enabled", out.enabled, "animation.procedural", error))
        return false;
    if (spec.contains("mode"))
    {
        if (!readString(spec, "mode", out.mode, "animation.procedural", error))
            return false;
        out.mode = lower(out.mode);
        if (out.mode != "replace" && out.mode != "layer")
        {
            error = "animation.procedural.mode must be replace or layer";
            return false;
        }
    }
    if (spec.contains("parts"))
    {
        if (!spec["parts"].is_array() || spec["parts"].empty())
        {
            error = "animation.procedural.parts must be a non-empty array";
            return false;
        }
        for (const auto& part : spec["parts"])
        {
            if (!part.is_string())
            {
                error = "animation.procedural.parts entries must be strings";
                return false;
            }
            const int index = partIndex(part.get<std::string>());
            if (index < 0)
            {
                error = "animation.procedural.parts unknown part: " +
                        part.get<std::string>();
                return false;
            }
            out.layerParts[index] = true;
        }
    }
    if (out.mode == "layer")
    {
        bool any = false;
        for (bool on : out.layerParts) any = any || on;
        if (!any)
        {
            error = "animation.procedural.mode layer requires parts";
            return false;
        }
    }

    if (spec.contains("neutral"))
    {
        const json& neutral = spec["neutral"];
        if (!neutral.is_object())
        {
            error = "animation.procedural.neutral must be an object";
            return false;
        }
        if (neutral.size() > 6)
        {
            error = "animation.procedural.neutral has too many parts";
            return false;
        }
        for (auto it = neutral.begin(); it != neutral.end(); ++it)
        {
            const int index = partIndex(it.key());
            if (index < 0)
            {
                error = "animation.procedural.neutral unknown part: " + it.key();
                return false;
            }
            if (!it.value().is_object())
            {
                error = "animation.procedural.neutral." + it.key() +
                        " must be an object";
                return false;
            }
            MotionProceduralPartPose pose;
            pose.present = true;
            const std::string section =
                "animation.procedural.neutral." + it.key();
            if (!readVec3(it.value(), "rotation", pose.rotation, -180.0f,
                          180.0f, false, section, error)) return false;
            if (!readVec3(it.value(), "translation", pose.translation, -1.0f,
                          1.0f, false, section, error)) return false;
            if (!readVec3(it.value(), "scale", pose.scale, 0.25f, 2.5f,
                          false, section, error)) return false;
            out.neutral[index] = pose;
        }
    }

    if (spec.contains("look"))
    {
        const json& look = spec["look"];
        if (!look.is_object())
        {
            error = "animation.procedural.look must be an object";
            return false;
        }
        if (!readBool(look, "enabled", out.lookEnabled,
                      "animation.procedural.look", error)) return false;
        for (auto it = look.begin(); it != look.end(); ++it)
        {
            if (it.key() == "enabled") continue;
            const int index = partIndex(it.key());
            if (index < 0 || index > 3)
            {
                error = "animation.procedural.look supports torso, head, "
                        "leftArm and rightArm only";
                return false;
            }
            if (!it.value().is_object())
            {
                error = "animation.procedural.look." + it.key() +
                        " must be an object";
                return false;
            }
            MotionProceduralLookRule rule;
            rule.present = true;
            const std::string section = "animation.procedural.look." + it.key();
            if (!readNumber(it.value(), "pitch_weight", rule.pitchWeight,
                            -2.0f, 2.0f, false, section, error)) return false;
            if (!readNumber(it.value(), "yaw_weight", rule.yawWeight,
                            -2.0f, 2.0f, false, section, error)) return false;
            if (!readNumber(it.value(), "pitch_limit_deg", rule.pitchLimitDeg,
                            0.0f, 120.0f, false, section, error)) return false;
            if (!readNumber(it.value(), "yaw_limit_deg", rule.yawLimitDeg,
                            0.0f, 120.0f, false, section, error)) return false;
            if (!readNumber(it.value(), "smoothing_seconds",
                            rule.smoothingSeconds, 0.0f, 2.0f, false,
                            section, error)) return false;
            out.look[index] = rule;
        }
    }

    if (spec.contains("foot_ik"))
    {
        const json& foot = spec["foot_ik"];
        if (!foot.is_object())
        {
            error = "animation.procedural.foot_ik must be an object";
            return false;
        }
        out.footIk.enabled = true;
        const std::string section = "animation.procedural.foot_ik";
        if (!readBool(foot, "enabled", out.footIk.enabled, section, error))
            return false;
        if (!readNumber(foot, "step_distance_m", out.footIk.stepDistanceM,
                        0.10f, 1.50f, false, section, error)) return false;
        if (!readNumber(foot, "lift_height_m", out.footIk.liftHeightM,
                        0.0f, 0.60f, false, section, error)) return false;
        if (!readNumber(foot, "step_seconds", out.footIk.stepSeconds,
                        0.05f, 1.0f, false, section, error)) return false;
        if (!readNumber(foot, "max_reach_m", out.footIk.maxReachM,
                        0.20f, 1.50f, false, section, error)) return false;
        if (!readNumber(foot, "ground_offset_m", out.footIk.groundOffsetM,
                        -0.20f, 0.20f, false, section, error)) return false;
        if (!readNumber(foot, "max_step_height_m", out.footIk.maxStepHeightM,
                        0.05f, 0.80f, false, section, error)) return false;
        if (!readNumber(foot, "response_seconds", out.footIk.responseSeconds,
                        0.0f, 0.5f, false, section, error)) return false;
        if (!readNumber(foot, "max_hip_angle_deg", out.footIk.maxHipAngleDeg,
                        5.0f, 80.0f, false, section, error)) return false;
    }

    if (spec.contains("ragdoll"))
    {
        const json& ragdoll = spec["ragdoll"];
        if (!ragdoll.is_object())
        {
            error = "animation.procedural.ragdoll must be an object";
            return false;
        }
        out.ragdoll.enabled = true;
        const std::string section = "animation.procedural.ragdoll";
        if (!readBool(ragdoll, "enabled", out.ragdoll.enabled, section, error))
            return false;
        if (!readString(ragdoll, "mode", out.ragdoll.mode, section, error))
            return false;
        out.ragdoll.mode = lower(out.ragdoll.mode);
        if (out.ragdoll.mode != "hybrid")
        {
            error = "animation.procedural.ragdoll.mode must be hybrid";
            return false;
        }
    }
    return true;
}

bool parseAnimation(const json& spec, MotionAnimationPolicy& out,
                    std::string& error)
{
    out = MotionAnimationPolicy{};
    if (!spec.is_object())
    {
        error = "animation must be an object";
        return false;
    }
    out.enabled = true;
    if (!readNumber(spec, "default_blend_seconds", out.defaultBlendSeconds,
                    0.0f, 2.0f, false, "animation", error)) return false;
    if (spec.contains("states"))
    {
        if (!spec["states"].is_object())
        {
            error = "animation.states must be an object";
            return false;
        }
        static const std::vector<std::string> kStates = {
            "idle", "walk", "run", "strafe_left", "strafe_right",
            "crouch", "crouch_walk", "jump", "fall", "land", "dead"
        };
        if (spec["states"].size() > kStates.size())
        {
            error = "animation.states has too many entries";
            return false;
        }
        for (auto it = spec["states"].begin(); it != spec["states"].end(); ++it)
        {
            if (std::find(kStates.begin(), kStates.end(), it.key()) == kStates.end())
            {
                error = "animation.states unknown state: " + it.key();
                return false;
            }
            if (!it.value().is_object())
            {
                error = "animation.states." + it.key() + " must be an object";
                return false;
            }
            MotionAnimationStatePolicy state;
            state.present = true;
            if (!it.value().contains("clip") || !it.value()["clip"].is_string())
            {
                error = "animation.states." + it.key() + ".clip is required";
                return false;
            }
            state.clip = it.value()["clip"].get<std::string>();
            if (!validClipName(state.clip))
            {
                error = "animation.states." + it.key() + ".clip is invalid";
                return false;
            }
            const std::string section = "animation.states." + it.key();
            if (!readNumber(it.value(), "speed", state.speed, 0.05f, 8.0f, false, section, error)) return false;
            if (!readNumber(it.value(), "blend_seconds", state.blendSeconds, 0.0f, 2.0f, false, section, error)) return false;
            out.states[it.key()] = std::move(state);
        }
    }
    if (spec.contains("layers"))
    {
        if (!spec["layers"].is_array())
        {
            error = "animation.layers must be an array";
            return false;
        }
        if (spec["layers"].size() > 8)
        {
            error = "animation.layers exceeds 8 entries";
            return false;
        }
        for (size_t i = 0; i < spec["layers"].size(); ++i)
        {
            const json& item = spec["layers"][i];
            const std::string section = "animation.layers[" + std::to_string(i) + "]";
            if (!item.is_object())
            {
                error = section + " must be an object";
                return false;
            }
            MotionAnimationLayerPolicy layer;
            if (!item.contains("clip") || !item["clip"].is_string())
            {
                error = section + ".clip is required";
                return false;
            }
            layer.clip = item["clip"].get<std::string>();
            if (!validClipName(layer.clip))
            {
                error = section + ".clip is invalid";
                return false;
            }
            if (!item.contains("parts") || !item["parts"].is_array() ||
                item["parts"].empty() || item["parts"].size() > 6)
            {
                error = section + ".parts must be a non-empty part array";
                return false;
            }
            for (const json& part : item["parts"])
            {
                if (!part.is_string() || !validPartName(part.get<std::string>()))
                {
                    error = section + ".parts contains an invalid rig part";
                    return false;
                }
                layer.parts.push_back(part.get<std::string>());
            }
            if (!readNumber(item, "weight", layer.weight, 0.0f, 1.0f, false, section, error)) return false;
            if (!readNumber(item, "blend_seconds", layer.blendSeconds, 0.0f, 2.0f, false, section, error)) return false;
            if (!readNumber(item, "phase_offset_ticks", layer.phaseOffsetTicks, -120.0f, 120.0f, false, section, error)) return false;
            if (!readNumber(item, "speed", layer.speed, 0.05f, 8.0f, false, section, error)) return false;
            if (!readString(item, "space", layer.space, section, error)) return false;
            layer.space = lower(layer.space);
            if (layer.space != "actor")
            {
                error = section + ".space must be actor";
                return false;
            }
            out.layers.push_back(std::move(layer));
        }
    }
    if (spec.contains("procedural"))
    {
        if (!parseProcedural(spec["procedural"], out.procedural, error))
            return false;
    }
    if (out.states.empty() && out.layers.empty() && !out.procedural.enabled)
    {
        error = "animation has no states, layers or procedural section";
        return false;
    }
    return true;
}

bool parseSpec(const json& spec, MotionPolicy& out, std::string& error)
{
    if (!spec.is_object())
    {
        error = "policy must be a table";
        return false;
    }
    for (auto it = spec.begin(); it != spec.end(); ++it)
    {
        const std::string& key = it.key();
        if (key != "movement" && key != "camera" && key != "animation")
        {
            error = "unknown policy section: " + key;
            return false;
        }
    }
    out = MotionPolicy{};
    out.active = true;
    bool any = false;
    if (spec.contains("movement"))
    {
        any = true;
        if (!parseMovement(spec["movement"], out.movement, error)) return false;
    }
    if (spec.contains("camera"))
    {
        any = true;
        if (!parseCamera(spec["camera"], out.camera, error)) return false;
    }
    if (spec.contains("animation"))
    {
        any = true;
        if (!parseAnimation(spec["animation"], out.animation, error)) return false;
    }
    if (!any)
    {
        error = "policy has no sections";
        return false;
    }
    return true;
}

json policyToPayload(const MotionPolicy& policy)
{
    json payload{{"kind", "motion_policy"},
                 {"schema", 1},
                 {"active", policy.active},
                 {"revision", policy.revision},
                 {"script_id", policy.scriptId},
                 {"source_hash", policy.sourceHash},
                 {"activation_tick", policy.activationTick}};
    if (!policy.active)
        return payload;
    if (policy.movement.enabled)
    {
        const auto& m = policy.movement;
        payload["movement"] = {
            {"mode", m.mode},
            {"ground_direction_mode", m.groundDirectionMode},
            {"ground_speed", m.groundSpeed},
            {"air_speed", m.airSpeed},
            {"ground_acceleration", m.groundAcceleration},
            {"ground_deceleration", m.groundDeceleration},
            {"friction", m.friction},
            {"stopspeed", m.stopspeed},
            {"air_acceleration", m.airAcceleration},
            {"air_max_wishspeed", m.airMaxWishspeed},
            {"air_control", m.airControl},
            {"air_speed_gain_multiplier", m.airSpeedGainMultiplier},
            {"jump_velocity", m.jumpVelocity},
            {"gravity", m.gravity},
            {"max_fall_speed", m.maxFallSpeed},
            {"jump_buffer_time", m.jumpBufferTime},
            {"coyote_time", m.coyoteTime},
            {"max_air_jumps", m.maxAirJumps},
            {"crouch_speed", m.crouchSpeed},
            {"air_strafing", m.airStrafing},
            {"auto_bhop", m.autoBhop},
            {"dash", m.dashEnabled},
            {"down_dash", m.downDashEnabled},
            {"freeze", m.freezeEnabled}};
    }
    if (policy.camera.enabled)
    {
        const auto& c = policy.camera;
        payload["camera"] = {
            {"base_fov", c.baseFov},
            {"aim_fov_scale", c.aimFovScale},
            {"aim_transition_seconds", c.aimTransitionSeconds},
            {"transition_seconds", c.transitionSeconds},
            {"aim_input", c.aimInput},
            {"easing", c.easing}};
    }
    if (policy.animation.enabled)
    {
        const auto& a = policy.animation;
        json states = json::object();
        for (const auto& entry : a.states)
        {
            if (!entry.second.present) continue;
            states[entry.first] = {
                {"clip", entry.second.clip},
                {"speed", entry.second.speed},
                {"blend_seconds", entry.second.blendSeconds}};
        }
        json layers = json::array();
        for (const auto& layer : a.layers)
        {
            layers.push_back({
                {"clip", layer.clip},
                {"parts", layer.parts},
                {"weight", layer.weight},
                {"blend_seconds", layer.blendSeconds},
                {"phase_offset_ticks", layer.phaseOffsetTicks},
                {"speed", layer.speed},
                {"space", layer.space}});
        }
        payload["animation"] = {
            {"default_blend_seconds", a.defaultBlendSeconds},
            {"states", states},
            {"layers", layers}};
        if (a.procedural.enabled)
        {
            static const char* kPartNames[6] = {
                "head", "torso", "leftArm", "rightArm", "leftLeg", "rightLeg"};
            json neutral = json::object();
            for (int i = 0; i < 6; ++i)
            {
                const auto& p = a.procedural.neutral[i];
                if (!p.present) continue;
                neutral[kPartNames[i]] = {
                    {"rotation", {p.rotation.x, p.rotation.y, p.rotation.z}},
                    {"translation",
                     {p.translation.x, p.translation.y, p.translation.z}},
                    {"scale", {p.scale.x, p.scale.y, p.scale.z}}};
            }
            json look = json::object();
            look["enabled"] = a.procedural.lookEnabled;
            for (int i = 0; i < 4; ++i)
            {
                const auto& r = a.procedural.look[i];
                if (!r.present) continue;
                look[kPartNames[i]] = {
                    {"pitch_weight", r.pitchWeight},
                    {"yaw_weight", r.yawWeight},
                    {"pitch_limit_deg", r.pitchLimitDeg},
                    {"yaw_limit_deg", r.yawLimitDeg},
                    {"smoothing_seconds", r.smoothingSeconds}};
            }
            const auto& f = a.procedural.footIk;
            const auto& r = a.procedural.ragdoll;
            json layerParts = json::array();
            for (int i = 0; i < 6; ++i)
                if (a.procedural.layerParts[i])
                    layerParts.push_back(kPartNames[i]);
            payload["animation"]["procedural"] = {
                {"enabled", a.procedural.enabled},
                {"mode", a.procedural.mode},
                {"parts", layerParts},
                {"neutral", neutral},
                {"look", look},
                {"foot_ik", {
                    {"enabled", f.enabled},
                    {"step_distance_m", f.stepDistanceM},
                    {"lift_height_m", f.liftHeightM},
                    {"step_seconds", f.stepSeconds},
                    {"max_reach_m", f.maxReachM},
                    {"ground_offset_m", f.groundOffsetM},
                    {"max_step_height_m", f.maxStepHeightM},
                    {"response_seconds", f.responseSeconds},
                    {"max_hip_angle_deg", f.maxHipAngleDeg}}},
                {"ragdoll", {
                    {"enabled", r.enabled},
                    {"mode", r.mode}}}};
        }
    }
    return payload;
}

Slot* slotForCurrentThread()
{
    const std::thread::id current = std::this_thread::get_id();
    {
        std::lock_guard<std::mutex> lock(gThreadMutex);
        if (gHasClientThread && current == gClientThread)
            return &gClientSlot;
        if (gHasServerThread && current == gServerThread)
            return &gServerSlot;
        if (gHasClientThread && !gHasServerThread)
            return &gClientSlot;
    }
    return &gServerSlot;
}

std::uint64_t nowMs()
{
    return static_cast<std::uint64_t>(
        std::chrono::duration_cast<std::chrono::milliseconds>(
            std::chrono::steady_clock::now().time_since_epoch()).count());
}

void emit(const char* name, const std::string& world, const char* reason,
          std::uint64_t tick, const json& fields)
{
    StructuredLogger::instance().writeEvent(
        StructuredCategory::World, StructuredLevel::Important,
        name, world, reason, static_cast<std::uint32_t>(tick), fields,
        __FILE__, __LINE__, __FUNCTION__);
}

void emitActivated(const MotionPolicy& policy, const char* source,
                   std::uint64_t tick)
{
    json fields{
        {"revision", policy.revision},
        {"script_id", policy.scriptId},
        {"source_hash", policy.sourceHash},
        {"source", source},
        {"tick", tick},
        {"activation_tick", policy.activationTick},
        {"movement_enabled", policy.movement.enabled},
        {"movement_mode", policy.movement.mode},
        {"ground_direction_mode", policy.movement.groundDirectionMode},
        {"ground_speed", policy.movement.groundSpeed},
        {"crouch_speed", policy.movement.crouchSpeed},
        {"air_strafing", policy.movement.airStrafing},
        {"camera_enabled", policy.camera.enabled},
        {"camera_base_fov", policy.camera.baseFov},
        {"camera_aim_fov_scale", policy.camera.aimFovScale},
        {"camera_transition_seconds", policy.camera.transitionSeconds},
        {"animation_enabled", policy.animation.enabled},
        {"animation_state_count", policy.animation.states.size()},
        {"animation_layer_count", policy.animation.layers.size()},
        {"animation_procedural_enabled", policy.animation.procedural.enabled},
        {"animation_procedural_mode", policy.animation.procedural.mode},
        {"animation_procedural_look_enabled",
         policy.animation.procedural.enabled &&
             policy.animation.procedural.lookEnabled},
        {"animation_procedural_foot_ik_enabled",
         policy.animation.procedural.enabled &&
             policy.animation.procedural.footIk.enabled},
        {"animation_procedural_ragdoll_enabled",
         policy.animation.procedural.enabled &&
             policy.animation.procedural.ragdoll.enabled}};
    emit("motion.policy.activated", policy.scriptId, "activated", tick, fields);
    if (policy.animation.enabled)
    {
        int neutralParts = 0;
        for (const auto& part : policy.animation.procedural.neutral)
            if (part.present) ++neutralParts;
        emit("anim.script.activated", policy.scriptId, "activated", tick,
             json{{"revision", policy.revision},
                  {"script_id", policy.scriptId},
                  {"source_hash", policy.sourceHash},
                  {"tick", tick},
                  {"previous_hash", ""},
                  {"states", policy.animation.states.size()},
                  {"layers", policy.animation.layers.size()},
                  {"procedural_enabled",
                   policy.animation.procedural.enabled},
                  {"procedural_mode",
                   policy.animation.procedural.mode},
                  {"procedural_neutral_parts", neutralParts},
                  {"procedural_look_enabled",
                   policy.animation.procedural.lookEnabled},
                  {"procedural_foot_ik_enabled",
                   policy.animation.procedural.footIk.enabled},
                  {"procedural_ragdoll_enabled",
                   policy.animation.procedural.ragdoll.enabled}});
    }
}

} // namespace

void bindServerThread()
{
    std::lock_guard<std::mutex> lock(gThreadMutex);
    gServerThread = std::this_thread::get_id();
    gHasServerThread = true;
}

void bindClientThread()
{
    std::lock_guard<std::mutex> lock(gThreadMutex);
    gClientThread = std::this_thread::get_id();
    gHasClientThread = true;
}

bool currentThreadIsServer()
{
    const std::thread::id current = std::this_thread::get_id();
    std::lock_guard<std::mutex> lock(gThreadMutex);
    if (gHasServerThread && current == gServerThread)
        return true;
    if (gHasClientThread && current == gClientThread)
        return false;
    return !(gHasClientThread && !gHasServerThread);
}

bool setFromJson(const std::string& scriptId, const std::string& sourceHash,
                 std::uint64_t tick, const json& spec,
                 std::uint64_t& outRevision, std::string& outError)
{
    outRevision = 0;
    outError.clear();
    MotionPolicy parsed;
    if (!parseSpec(spec, parsed, outError))
        return false;
    const std::string signature = spec.dump();
    std::lock_guard<std::mutex> lock(gServerSlot.mutex);
    if (gServerSlot.policy && gServerSlot.policy->active &&
        gServerSlot.signature == signature &&
        gServerSlot.policy->scriptId == scriptId &&
        gServerSlot.policy->sourceHash == sourceHash)
    {
        outRevision = gServerSlot.revision;
        return true;
    }
    parsed.scriptId = scriptId;
    parsed.sourceHash = sourceHash;
    parsed.revision = gNextRevision.fetch_add(1, std::memory_order_relaxed);
    parsed.acceptedTick = tick;
    parsed.activationTick = tick + 1;
    parsed.canonicalJson = policyToPayload(parsed).dump();
    auto ptr = std::make_shared<MotionPolicy>(std::move(parsed));
    gServerSlot.policy = ptr;
    gServerSlot.signature = signature;
    gServerSlot.canonicalJson = ptr->canonicalJson;
    gServerSlot.revision = ptr->revision;
    gServerSlot.dirty = true;
    outRevision = ptr->revision;
    emitActivated(*ptr, "server_lua", tick);
    return true;
}

void reject(const std::string& scriptId, const std::string& sourceHash,
            std::uint64_t tick, const std::string& reason, std::uint64_t line)
{
    std::uint64_t retainedRevision = 0;
    std::string retainedHash;
    {
        std::lock_guard<std::mutex> lock(gServerSlot.mutex);
        retainedRevision = gServerSlot.revision;
        if (gServerSlot.policy && gServerSlot.policy->active)
            retainedHash = gServerSlot.policy->sourceHash;
    }
    json fields{{"script_id", scriptId},
                {"source_hash", sourceHash},
                {"phase", "validate"},
                {"reason", reason},
                {"tick", tick},
                {"retained_revision", retainedRevision},
                {"retained_hash", retainedHash},
                {"error", reason}};
    if (line > 0)
        fields["line"] = line;
    emit("motion.policy.rejected", scriptId, reason.c_str(), tick, fields);
    if (reason.find("animation") != std::string::npos)
    {
        emit("anim.script.rejected", scriptId, reason.c_str(), tick,
             json{{"script_id", scriptId},
                  {"source_hash", sourceHash},
                  {"phase", "validate"},
                  {"reason", reason},
                  {"retained_hash", retainedHash},
                  {"tick", tick}});
    }
}

bool clear(const char* reason, std::uint64_t tick)
{
    std::uint64_t previousRevision = 0;
    std::string previousHash;
    MotionPolicy cleared;
    {
        std::lock_guard<std::mutex> lock(gServerSlot.mutex);
        if (!gServerSlot.policy || !gServerSlot.policy->active)
            return false;
        previousRevision = gServerSlot.policy->revision;
        previousHash = gServerSlot.policy->sourceHash;
        cleared.active = false;
        cleared.revision = gNextRevision.fetch_add(1, std::memory_order_relaxed);
        cleared.scriptId = gServerSlot.policy->scriptId;
        cleared.sourceHash = gServerSlot.policy->sourceHash;
        cleared.activationTick = tick;
        cleared.canonicalJson = policyToPayload(cleared).dump();
        auto ptr = std::make_shared<MotionPolicy>(cleared);
        gServerSlot.policy = ptr;
        gServerSlot.signature.clear();
        gServerSlot.canonicalJson = ptr->canonicalJson;
        gServerSlot.revision = ptr->revision;
        gServerSlot.dirty = true;
    }
    emit("motion.policy.cleared", "motion", reason ? reason : "cleared", tick,
         json{{"revision", cleared.revision},
              {"previous_revision", previousRevision},
              {"previous_hash", previousHash},
              {"reason", reason ? reason : "cleared"},
              {"tick", tick}});
    emit("anim.script.cleared", "motion", reason ? reason : "cleared", tick,
         json{{"revision", cleared.revision},
              {"previous_hash", previousHash},
              {"reason", reason ? reason : "cleared"},
              {"tick", tick}});
    return true;
}

PolicyPtr active()
{
    Slot* slot = slotForCurrentThread();
    std::lock_guard<std::mutex> lock(slot->mutex);
    return slot->policy;
}

std::uint64_t activeRevision()
{
    Slot* slot = slotForCurrentThread();
    std::lock_guard<std::mutex> lock(slot->mutex);
    return slot->revision;
}

bool proceduralActive()
{
    PolicyPtr policy = active();
    return policy && policy->active && policy->animation.enabled &&
           policy->animation.procedural.enabled;
}

bool proceduralRagdollActive()
{
    PolicyPtr policy = active();
    return policy && policy->active && policy->animation.enabled &&
           policy->animation.procedural.enabled &&
           policy->animation.procedural.ragdoll.enabled;
}

void applyMovementOverlay(MovementConfig& config)
{
    PolicyPtr policy = active();
    if (!policy || !policy->active || !policy->movement.enabled)
        return;
    const MotionMovementPolicy& m = policy->movement;
    if (m.mode == "source")
        config.walkMode = MovementWalkMode::Source;
    else if (m.mode == "accel")
        config.walkMode = MovementWalkMode::Accel;
    else if (m.mode == "smash")
        config.walkMode = MovementWalkMode::Compose;
    else
        config.walkMode = MovementWalkMode::Override;
    config.directGroundDirection = m.groundDirectionMode == "direct";
    config.groundSpeed = m.groundSpeed;
    config.airSpeed = m.airSpeed;
    config.groundAcceleration = m.groundAcceleration;
    config.groundDeceleration = m.groundDeceleration;
    config.sourceMaxSpeed = m.mode == "source" ? m.groundSpeed : 0.0f;
    if (m.mode == "source")
        config.sourceFriction = m.friction;
    else
        config.groundFrictionAmount = m.friction;
    config.stopspeed = m.stopspeed;
    config.airAcceleration = m.airAcceleration;
    config.airMaxWishspeed = m.airMaxWishspeed;
    config.airControl = m.airControl;
    config.airSpeedGainMultiplier = m.airSpeedGainMultiplier;
    config.airControlEnabled = m.airStrafing;
    config.jumpVerticalSpeed = m.jumpVelocity;
    config.gravityZ = m.gravity;
    config.maximumFallSpeed = m.maxFallSpeed;
    config.jumpBufferSeconds = m.jumpBufferTime;
    config.coyoteSeconds = m.coyoteTime;
    config.maximumAirJumps = m.maxAirJumps;
    config.dashEnabled = m.dashEnabled;
    config.downDashEnabled = m.downDashEnabled;
    config.freezeEnabled = m.freezeEnabled;
    config.autoBhopEnabled = m.autoBhop;
    config.bunnyHopEnabled = m.autoBhop;
    config.sprintEnabled = false;
    config.speedLimitEnabled = false;
    config.diagonalInputNormalization = true;
}

float crouchSpeedOverride()
{
    PolicyPtr policy = active();
    if (!policy || !policy->active || !policy->movement.enabled)
        return 0.0f;
    return policy->movement.crouchSpeed;
}

bool snapshotJson(std::string& jsonOut, std::uint64_t& revisionOut)
{
    std::lock_guard<std::mutex> lock(gServerSlot.mutex);
    if (gServerSlot.canonicalJson.empty())
        return false;
    jsonOut = gServerSlot.canonicalJson;
    revisionOut = gServerSlot.revision;
    return true;
}

bool takeChanged(std::string& jsonOut, std::uint64_t& revisionOut)
{
    std::lock_guard<std::mutex> lock(gServerSlot.mutex);
    if (!gServerSlot.dirty || gServerSlot.canonicalJson.empty())
        return false;
    gServerSlot.dirty = false;
    jsonOut = gServerSlot.canonicalJson;
    revisionOut = gServerSlot.revision;
    return true;
}

bool applyReplicatedJson(const json& payload, std::uint64_t transportRevision,
                         std::uint64_t clientTick)
{
    bindClientThread();
    if (!payload.is_object() || payload.value("kind", std::string()) != "motion_policy")
    {
        emit("motion.policy.rejected", "client", "invalid_replicated_snapshot",
             clientTick,
             json{{"reason", "invalid_replicated_snapshot"},
                  {"transport_revision", transportRevision}});
        return false;
    }
    const bool activeValue = payload.value("active", false);
    if (!activeValue)
    {
        std::lock_guard<std::mutex> lock(gClientSlot.mutex);
        if (!gClientSlot.policy || !gClientSlot.policy->active)
            return true;
        gClientSlot.policy.reset();
        gClientSlot.signature.clear();
        gClientSlot.canonicalJson.clear();
        gClientSlot.revision = payload.value("revision", transportRevision);
        emit("motion.policy.client_cleared", "client", "replicated_clear",
             clientTick,
             json{{"revision", gClientSlot.revision},
                  {"transport_revision", transportRevision},
                  {"tick", clientTick}});
        return true;
    }
    json spec = json::object();
    for (const char* key : {"movement", "camera", "animation"})
        if (payload.contains(key)) spec[key] = payload[key];
    MotionPolicy parsed;
    std::string error;
    if (!parseSpec(spec, parsed, error))
    {
        emit("motion.policy.rejected", "client", error.c_str(), clientTick,
             json{{"reason", error},
                  {"phase", "replicated_validate"},
                  {"transport_revision", transportRevision},
                  {"tick", clientTick}});
        return false;
    }
    parsed.revision = payload.value("revision", transportRevision);
    parsed.scriptId = payload.value("script_id", std::string());
    parsed.sourceHash = payload.value("source_hash", std::string());
    parsed.activationTick = payload.value("activation_tick", clientTick);
    parsed.acceptedTick = clientTick;
    parsed.canonicalJson = policyToPayload(parsed).dump();
    std::lock_guard<std::mutex> lock(gClientSlot.mutex);
    if (gClientSlot.policy && gClientSlot.policy->active &&
        gClientSlot.canonicalJson == parsed.canonicalJson)
        return true;
    auto ptr = std::make_shared<MotionPolicy>(std::move(parsed));
    gClientSlot.policy = ptr;
    gClientSlot.signature = payload.dump();
    gClientSlot.canonicalJson = ptr->canonicalJson;
    gClientSlot.revision = ptr->revision;
    gClientSlot.dirty = false;
    emitActivated(*ptr, "replicated", clientTick);
    return true;
}

void clearClient(const char* reason)
{
    bindClientThread();
    std::lock_guard<std::mutex> lock(gClientSlot.mutex);
    if (!gClientSlot.policy || !gClientSlot.policy->active)
        return;
    const std::uint64_t previous = gClientSlot.revision;
    gClientSlot.policy.reset();
    gClientSlot.signature.clear();
    gClientSlot.canonicalJson.clear();
    emit("motion.policy.client_cleared", "client", reason ? reason : "clear",
         nowMs(), json{{"previous_revision", previous},
                       {"reason", reason ? reason : "clear"}});
}

void maybeEmitMovementSample(const std::string& actor, bool isNpc, bool clientSide,
                             std::uint64_t tick, bool grounded,
                             float inputX, float inputY,
                             const glm::vec3& velocity, const glm::vec3& position)
{
    PolicyPtr policy = active();
    if (!policy || !policy->active || !policy->movement.enabled)
        return;
    const std::string key = std::string(clientSide ? "c|" : "s|") +
                            (isNpc ? "npc|" : "player|") + actor;
    {
        std::lock_guard<std::mutex> lock(gSampleMutex);
        if (gSampleGates.size() > 512)
            gSampleGates.clear();
        SampleGate& gate = gSampleGates[key];
        if (gate.emitted && tick >= gate.lastTick && tick - gate.lastTick < 30)
            return;
        gate.emitted = true;
        gate.lastTick = tick;
    }
    const float speed = std::sqrt(velocity.x * velocity.x + velocity.y * velocity.y);
    emit("motion.movement.sample", actor, isNpc ? "npc" : "player", tick,
         json{{"actor", actor},
              {"actor_kind", isNpc ? "npc" : "player"},
              {"side", clientSide ? "client" : "server"},
              {"tick", tick},
              {"policy_revision", policy->revision},
              {"grounded", grounded},
              {"input_x", inputX},
              {"input_y", inputY},
              {"velocity", {velocity.x, velocity.y, velocity.z}},
              {"horizontal_speed_mps", speed},
              {"position", {position.x, position.y, position.z}}});
}

} // namespace LuauMotionPolicy
