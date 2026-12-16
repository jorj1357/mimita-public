// C04 shared creative service: read-only evaluation/seek helpers plus C02
// native capability registration. Mutations all reuse CreativeKernel::submit.
#include "creative/creative-service.h"

#include <algorithm>
#include <cmath>
#include <exception>
#include <iostream>
#include <limits>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

#include "creative/creative-audio.h"
#include "creative/creative-kernel.h"
#include "creative/creative-time.h"
#include "creative/creative-timeline.h"
#include "debug/structured-log.h"
#include "luau/capability-registry.h"

namespace MimitaCreative {

namespace {

using json = nlohmann::json;

void emitEvent(const char* event, const std::string& correlation,
               const json& fields)
{
    StructuredLogger::instance().writeEvent(
        StructuredCategory::General, StructuredLevel::Important, event,
        correlation, "creative service", 0, fields, __FILE__, __LINE__, __func__);
}

bool parseRationalStateValue(const json& value, Rational& out)
{
    if (value.is_string()) return parseRational(value.get<std::string>(), out);
    if (value.is_object() && value.contains("num") && value.contains("den") &&
        value["num"].is_number_integer() && value["den"].is_number_integer()) {
        try {
            out = Rational(value["num"].get<std::int64_t>(),
                           value["den"].get<std::int64_t>());
        } catch (...) {
            return false;
        }
        return true;
    }
    if (value.is_number_integer()) {
        out = Rational(value.get<std::int64_t>(), 1);
        return true;
    }
    if (value.is_number_unsigned()) {
        const auto number = value.get<std::uint64_t>();
        if (number > static_cast<std::uint64_t>(std::numeric_limits<std::int64_t>::max()))
            return false;
        out = Rational(static_cast<std::int64_t>(number), 1);
        return true;
    }
    return false;
}

void addValueFields(json& fields, const json& value)
{
    fields["value"] = value;
    fields["value_json"] = value.dump();
    if (value.is_number()) {
        fields["numeric_value"] = value.get<double>();
    } else if (value.is_array()) {
        fields["component_count"] = value.size();
        for (std::size_t i = 0; i < value.size() && i < 4; ++i) {
            if (value[i].is_number()) {
                fields["value_" + std::to_string(i)] = value[i].get<double>();
            }
        }
    }
}

std::string interpolationAt(const PropertyTrack& track, std::int64_t timeUs)
{
    if (track.keyframes.empty()) return "";
    const PropertyKeyframe* chosen = &track.keyframes.front();
    for (const auto& keyframe : track.keyframes) {
        if (keyframe.time_us == timeUs) return interpolationModeName(keyframe.interpolation);
        if (keyframe.time_us <= timeUs) chosen = &keyframe;
    }
    return interpolationModeName(chosen->interpolation);
}

std::string selectedCustomId(const PropertyTrack& track, std::int64_t timeUs)
{
    if (track.keyframes.empty()) return "";
    const PropertyKeyframe* chosen = &track.keyframes.front();
    for (const auto& keyframe : track.keyframes) {
        if (keyframe.time_us <= timeUs) chosen = &keyframe;
        if (keyframe.time_us == timeUs) break;
    }
    return chosen->custom_interpolator;
}

bool buildRemapFromTimelineJson(const json& timelineJson,
                                const std::string& clipId, TimeRemap& remap,
                                bool& found, std::string& error)
{
    found = false;
    if (!timelineJson.is_object() || !timelineJson.contains("remaps") ||
        !timelineJson["remaps"].is_object())
        return true;
    const json& remaps = timelineJson["remaps"];
    if (!remaps.contains(clipId)) return true;
    const json& entry = remaps[clipId];
    if (!entry.is_object() || !entry.contains("segments") ||
        !entry["segments"].is_array()) {
        error = "stored remap for clip is invalid";
        return false;
    }
    found = true;
    for (const auto& segment : entry["segments"]) {
        if (!segment.is_object()) {
            error = "stored remap segment is not an object";
            return false;
        }
        Rational timelineStart, timelineEnd, sourceStart;
        Rational speedStart(1, 1), speedEnd(1, 1);
        if (!segment.contains("timeline_start") ||
            !parseRationalStateValue(segment["timeline_start"], timelineStart) ||
            !segment.contains("timeline_end") ||
            !parseRationalStateValue(segment["timeline_end"], timelineEnd) ||
            !segment.contains("source_start") ||
            !parseRationalStateValue(segment["source_start"], sourceStart)) {
            error = "stored remap segment is missing rational fields";
            return false;
        }
        if (segment.contains("speed_start") &&
            !parseRationalStateValue(segment["speed_start"], speedStart)) {
            error = "stored remap speed_start is invalid";
            return false;
        }
        if (segment.contains("speed_end") &&
            !parseRationalStateValue(segment["speed_end"], speedEnd)) {
            error = "stored remap speed_end is invalid";
            return false;
        }
        const bool freeze = segment.value("freeze", false);
        if (!remap.addSegment(timelineStart, timelineEnd, sourceStart,
                              speedStart, speedEnd, freeze, &error))
            return false;
    }
    return remap.validate(&error);
}

CapabilityRegistry::ArgumentInfo argInfo(const std::string& name,
                                         const std::string& type,
                                         bool required,
                                         const std::string& description)
{
    CapabilityRegistry::ArgumentInfo info;
    info.name = name;
    info.type = type;
    info.required = required;
    info.description = description;
    return info;
}

void registerOneCapability(const std::string& name,
                           const std::string& description,
                           const std::string& returnType,
                           const std::vector<CapabilityRegistry::ArgumentInfo>& args,
                           const std::string& sideEffects,
                           const std::string& reversibility,
                           bool persistentState,
                           const std::vector<std::string>& emittedEvents,
                           const std::string& example,
                           CapabilityRegistry::NativeCallHandler handler = {})
{
    CapabilityRegistry::Capability existing;
    if (CapabilityRegistry::find(name, &existing)) return;
    CapabilityRegistry::Capability capability;
    capability.name = name;
    capability.namespaceName = "creative";
    capability.kind = "native";
    capability.sourceLocation = "src/creative/creative-service.cpp";
    capability.owner = "src/creative/creative-service.cpp -> C01 CreativeKernel";
    capability.description = description;
    capability.args = args;
    capability.returnType = returnType;
    capability.permission = name;
    capability.sideEffects = sideEffects;
    capability.reversibility = reversibility;
    capability.persistentState = persistentState;
    capability.emittedEvents = emittedEvents;
    capability.example = example;
    capability.contexts = {"console", "lua"};
    capability.contextLabel = "console+lua";
    capability.remoteSafe = false;
    capability.authority = "C01 operation kernel or C04 read-only evaluation service";
    capability.failure = "returns false/rejected with reason_code where defined";
    capability.category = "creative";
    CapabilityRegistry::registerNativeCapability(capability, std::move(handler));
}

bool parseJsonObjectArg(const std::vector<std::string>& args, json& out,
                        std::string& error)
{
    std::string text;
    for (const auto& part : args) {
        if (!text.empty()) text.push_back(' ');
        text += part;
    }
    if (text.empty()) {
        error = "expected one JSON object argument";
        return false;
    }
    try {
        out = json::parse(text);
    } catch (const std::exception& parseError) {
        error = std::string("invalid JSON argument: ") + parseError.what();
        return false;
    }
    if (!out.is_object()) {
        error = "argument must be a JSON object";
        return false;
    }
    return true;
}

bool invokeCreativeOperationCapability(const std::string& operationType,
                                       const std::vector<std::string>& rawArgs,
                                       std::string& error)
{
    json options;
    if (!parseJsonObjectArg(rawArgs, options, error)) return false;
    OperationRequest request;
    request.operation_type = operationType;
    request.project_id = options.value("project_id", std::string());
    request.operation_id = options.value("operation_id", std::string());
    request.author = options.value("author", std::string("local"));
    request.branch_id = options.value("branch_id", std::string("main"));
    request.interface_name = "console";
    request.client_id = "console";
    request.session_id = "console";
    request.target_object_id = options.value("target_object_id",
        options.value("target_id", std::string()));
    request.target_property = options.value("target_property",
        options.value("property", std::string()));
    if (options.contains("base_revision")) {
        if (options["base_revision"].is_number_integer() ||
            options["base_revision"].is_number_unsigned()) {
            request.base_revision = options["base_revision"].get<std::uint64_t>();
        }
    } else {
        const ProjectQuery query = CreativeKernel::instance().queryProject(
            request.project_id, request.branch_id);
        request.base_revision = query.found ? query.revision : 0;
    }
    if (options.contains("args") && options["args"].is_object()) {
        request.args_json = options["args"].dump();
    } else if (options.contains("args") && options["args"].is_string()) {
        request.args_json = options["args"].get<std::string>();
    } else {
        json opArgs = json::object();
        for (auto it = options.begin(); it != options.end(); ++it) {
            const std::string& key = it.key();
            if (key == "project_id" || key == "operation_id" || key == "author" ||
                key == "branch_id" || key == "base_revision" ||
                key == "target_object_id" || key == "target_id" ||
                key == "target_property" || key == "property")
                continue;
            opArgs[key] = it.value();
        }
        request.args_json = opArgs.dump();
    }
    const OperationResult result = CreativeKernel::instance().submit(request);
    if (!result.accepted) {
        error = result.reason_code + ": " + result.reason;
        return false;
    }
    return true;
}

} // namespace

PropertyEvaluation evaluateProperty(const std::string& projectId,
                                    const std::string& targetId,
                                    const std::string& property,
                                    std::int64_t timeUs,
                                    const std::string& branchId,
                                    const CustomInterpolationFn* custom)
{
    PropertyEvaluation out;
    out.target_id = targetId;
    out.property = property;
    out.time_us = timeUs;
    const ProjectQuery query = CreativeKernel::instance().queryProject(
        projectId, branchId.empty() ? "main" : branchId);
    if (!query.found) {
        out.error = query.error.empty() ? "project-not-found" : query.error;
        emitEvent("creative.keyframe.evaluation_failed", projectId,
                  {{"project_id", projectId},
                   {"target_id", targetId},
                   {"property", property},
                   {"time_us", timeUs},
                   {"reason", out.error}});
        return out;
    }
    out.revision = query.revision;
    out.content_hash = query.content_hash;
    bool stateOk = true;
    json state;
    try {
        state = json::parse(query.state_json);
    } catch (const std::exception& error) {
        stateOk = false;
        out.error = std::string("invalid project state: ") + error.what();
    }
    if (stateOk) {
        const auto propsIt = state.find("properties");
        if (propsIt == state.end() || !propsIt->is_object() ||
            !propsIt->contains(propertyTrackKey(targetId, property))) {
            out.error = "property-track-missing";
        }
    }
    PropertyTrack track;
    if (out.error.empty()) {
        std::string parseError;
        if (!PropertyTrack::fromJson(
                state["properties"][propertyTrackKey(targetId, property)],
                track, &parseError)) {
            out.error = "stored property track invalid: " + parseError;
        }
    }
    if (out.error.empty()) {
        CustomInterpolationFn builtin =
            [](const json& from, const json& to, double t,
               const std::string& id) {
                json value;
                std::string error;
                if (!applyValidatedCustomInterpolator(id, from, to, t, value, &error))
                    throw std::runtime_error(error);
                return value;
            };
        const CustomInterpolationFn* callback = custom ? custom : &builtin;
        json value;
        std::string evalError;
        try {
            if (evaluatePropertyTrack(track, timeUs, value, callback, &evalError)) {
                out.ok = true;
                out.value_json = value.dump();
                out.type = propertyTypeName(track.type);
                out.interpolation = interpolationAt(track, timeUs);
                json fields = {
                    {"project_id", projectId},
                    {"branch_id", branchId.empty() ? "main" : branchId},
                    {"object_id", targetId},
                    {"target_id", targetId},
                    {"property", property},
                    {"time_us", timeUs},
                    {"type", out.type},
                    {"interpolation", out.interpolation},
                    {"revision", query.revision},
                    {"content_hash", query.content_hash}};
                addValueFields(fields, value);
                const std::string customId = selectedCustomId(track, timeUs);
                if (!customId.empty()) fields["custom_interpolator"] = customId;
                emitEvent("creative.keyframe.evaluated", projectId, fields);
                return out;
            }
            out.error = evalError.empty() ? "evaluation failed" : evalError;
        } catch (const std::exception& error) {
            out.error = error.what();
        }
    }
    emitEvent("creative.keyframe.evaluation_failed", projectId,
              {{"project_id", projectId},
               {"branch_id", branchId.empty() ? "main" : branchId},
               {"object_id", targetId},
               {"target_id", targetId},
               {"property", property},
               {"time_us", timeUs},
               {"revision", query.revision},
               {"reason", out.error}});
    return out;
}

TimelineSeekResult seekTimeline(const std::string& projectId,
                                const std::string& timelineId,
                                std::int64_t timelineUs,
                                const std::string& trackId,
                                const std::string& fpsText,
                                const std::string& branchId)
{
    TimelineSeekResult out;
    out.project_id = projectId;
    out.timeline_id = timelineId;
    out.track_id = trackId;
    out.timeline_us = timelineUs;
    const ProjectQuery query = CreativeKernel::instance().queryProject(
        projectId, branchId.empty() ? "main" : branchId);
    if (!query.found) {
        out.error = query.error.empty() ? "project-not-found" : query.error;
        return out;
    }
    out.revision = query.revision;
    out.content_hash = query.content_hash;
    json state;
    try {
        state = json::parse(query.state_json);
    } catch (const std::exception& error) {
        out.error = std::string("invalid project state: ") + error.what();
        return out;
    }
    if (!state.contains("timelines") || !state["timelines"].is_object() ||
        !state["timelines"].contains(timelineId)) {
        out.error = "timeline-missing";
        return out;
    }
    const json& timelineJson = state["timelines"][timelineId];
    TimelineDocument document;
    std::string parseError;
    if (!TimelineDocument::fromJson(timelineJson, document, &parseError)) {
        out.error = "stored timeline invalid: " + parseError;
        return out;
    }
    const TimelineClip* clip = nullptr;
    const TimelineClip* fallbackEnd = nullptr;
    for (const auto& track : document.tracks) {
        if (!trackId.empty() && track.id != trackId) continue;
        for (const auto& candidate : track.clips) {
            if (timelineUs >= candidate.timeline_start_us &&
                timelineUs < candidate.timeline_end_us) {
                clip = &candidate;
                break;
            }
            if (timelineUs == candidate.timeline_end_us)
                fallbackEnd = &candidate;
        }
        if (clip) break;
    }
    if (!clip) clip = fallbackEnd;
    if (!clip) {
        out.error = "no clip covers timeline position";
        return out;
    }
    out.track_id = clip->track_id;
    out.clip_id = clip->id;
    Rational fps(24, 1);
    if (!fpsText.empty() && !parseRational(fpsText, fps)) {
        out.error = "invalid fps rational";
        return out;
    }
    if (fps.num <= 0) {
        out.error = "fps must be positive";
        return out;
    }
    const Rational timelineSeconds(timelineUs, 1000000);
    Rational sourceSeconds;
    TimeRemap remap;
    bool hasRemap = false;
    std::string remapError;
    if (!buildRemapFromTimelineJson(timelineJson, clip->id, remap, hasRemap,
                                    remapError)) {
        out.error = remapError;
        return out;
    }
    if (hasRemap) {
        bool isGap = false;
        if (!remap.sourceAtTimeline(timelineSeconds, sourceSeconds, &isGap)) {
            out.error = "timeline position is outside remap segments";
            return out;
        }
    } else {
        const Rational sourceStart(clip->source_start_us, 1000000);
        const Rational timelineStart(clip->timeline_start_us, 1000000);
        const Rational timelineEnd(clip->timeline_end_us, 1000000);
        const Rational sourceEnd(clip->source_end_us, 1000000);
        const Rational timelineSpan = timelineEnd - timelineStart;
        if (timelineSpan.num <= 0) {
            out.error = "clip timeline span invalid";
            return out;
        }
        const Rational rate = (sourceEnd - sourceStart) / timelineSpan;
        sourceSeconds = sourceStart + (timelineSeconds - timelineStart) * rate;
    }
    out.has_remap = hasRemap;
    out.source_time = sourceSeconds.toString();
    out.timeline_time = timelineSeconds.toString();
    out.fps = fps.toString();
    out.source_us = floorInt(sourceSeconds * Rational(1000000, 1));
    out.output_frame = timelineToFrameFloor(timelineSeconds, fps);
    out.ok = true;
    emitEvent("creative.timeline.seek_completed", projectId,
              {{"project_id", projectId},
               {"branch_id", branchId.empty() ? "main" : branchId},
               {"timeline_id", timelineId},
               {"track_id", out.track_id},
               {"clip_id", out.clip_id},
               {"timeline_us", timelineUs},
               {"timeline_time", out.timeline_time},
               {"timeline_seconds", timelineSeconds.toDouble()},
               {"source_time", out.source_time},
               {"source_seconds", sourceSeconds.toDouble()},
               {"source_us", out.source_us},
               {"output_frame", out.output_frame},
               {"fps", out.fps},
               {"has_remap", hasRemap},
               {"revision", query.revision},
               {"content_hash", query.content_hash}});
    return out;
}

void registerCreativeCapabilities()
{
    static bool registered = false;
    if (registered) return;
    registered = true;

    using CapabilityRegistry::NativeCallHandler;
    const std::vector<std::string> submitEvents = {
        "creative.operation.requested", "creative.operation.validated",
        "creative.operation.authorized", "creative.operation.accepted",
        "creative.operation.applied", "creative.operation.persisted"};
    const std::vector<std::string> readEvents = {
        "creative.keyframe.evaluated", "creative.keyframe.evaluation_failed"};
    const std::vector<std::string> seekEvents = {"creative.timeline.seek_completed"};
    const std::vector<CapabilityRegistry::ArgumentInfo> optionsArg = {
        argInfo("options", "table|json", true, "operation/query options")};
    const auto opHandler = [](const std::string& type) -> NativeCallHandler {
        return [type](const std::vector<std::string>& args, std::string& error) {
            return invokeCreativeOperationCapability(type, args, error);
        };
    };
    registerOneCapability("creative.create_project",
        "Create a generalized creative project in the C01 kernel.",
        "operation_result", optionsArg, "creates project directory and journal",
        "nontransactional", true, {"creative.project.created", "creative.project.saved"},
        "creative.create_project({project_id='p',kind='test',owner='local'})");
    registerOneCapability("creative.open_project",
        "Open/reload a creative project branch from durable snapshots/journals.",
        "operation_result", optionsArg, "reads project and may restore journal tail",
        "read-only", false, {"creative.project.opened", "creative.project.restored"},
        "creative.open_project({project_id='p'})");
    registerOneCapability("creative.submit",
        "Submit one generalized creative operation through the single C01 pipeline.",
        "operation_result", optionsArg, "applies durable mutation and persists journal/snapshot",
        "reversible by undo", true, submitEvents,
        "creative.submit({project_id='p',operation_type='property.keyframe',operation_id='op1',author='local',args={...}})",
        [](const std::vector<std::string>& args, std::string& error) {
            json options;
            if (!parseJsonObjectArg(args, options, error)) return false;
            OperationRequest request;
            request.operation_type = options.value("operation_type", std::string());
            request.project_id = options.value("project_id", std::string());
            request.operation_id = options.value("operation_id", std::string());
            request.author = options.value("author", std::string("local"));
            request.branch_id = options.value("branch_id", std::string("main"));
            request.client_id = options.value("client_id", std::string("console"));
            request.session_id = options.value("session_id", std::string("console"));
            request.interface_name = "console";
            request.target_object_id = options.value("target_object_id", std::string());
            request.target_property = options.value("target_property", std::string());
            if (options.contains("base_revision") &&
                (options["base_revision"].is_number_integer() ||
                 options["base_revision"].is_number_unsigned())) {
                request.base_revision = options["base_revision"].get<std::uint64_t>();
            } else {
                const ProjectQuery query = CreativeKernel::instance().queryProject(
                    request.project_id, request.branch_id);
                request.base_revision = query.found ? query.revision : 0;
            }
            if (options.contains("args")) {
                request.args_json = options["args"].is_string()
                    ? options["args"].get<std::string>() : options["args"].dump();
            } else {
                request.args_json = "{}";
            }
            const OperationResult result = CreativeKernel::instance().submit(request);
            if (!result.accepted) {
                error = result.reason_code + ": " + result.reason;
                return false;
            }
            return true;
        });
    registerOneCapability("creative.hash",
        "Read the canonical content hash of a creative project branch.",
        "string", optionsArg, "read-only project query", "read-only", false,
        {"creative.project.queried"}, "creative.hash('p')");
    registerOneCapability("creative.revision",
        "Read the current revision of a creative project branch.",
        "integer", optionsArg, "read-only project query", "read-only", false,
        {"creative.project.queried"}, "creative.revision('p')");
    registerOneCapability("creative.info",
        "Read project metadata/history counts/undo stacks.",
        "table", optionsArg, "read-only project query", "read-only", false,
        {"creative.project.queried"}, "creative.info('p')");
    registerOneCapability("creative.state",
        "Read canonical project state JSON.",
        "json_string", optionsArg, "read-only project query", "read-only", false,
        {"creative.project.queried"}, "creative.state('p')");
    registerOneCapability("creative.history",
        "Read project operation history JSON.",
        "json_string", optionsArg, "read-only project query", "read-only", false,
        {"creative.project.queried"}, "creative.history('p')");
    registerOneCapability("creative.undo",
        "Undo the latest author-scoped operation.",
        "operation_result", optionsArg, "restores before-touched state and persists",
        "reversible by redo", true, {"creative.operation.undone"},
        "creative.undo('p','local')");
    registerOneCapability("creative.redo",
        "Redo an author-scoped undone operation.",
        "operation_result", optionsArg, "reapplies after-touched state and persists",
        "reversible by undo", true, {"creative.operation.redone"},
        "creative.redo('p','local')");
    registerOneCapability("creative.fork",
        "Fork a project branch into an independent project.",
        "operation_result", optionsArg, "creates independent project branch",
        "nontransactional", true, {"creative.project.forked"},
        "creative.fork({source_project_id='p',new_project_id='q'})");
    registerOneCapability("creative.set_view",
        "Set ephemeral view state (excluded from canonical hash).",
        "boolean", optionsArg, "updates local view state only", "reversible", false,
        {"creative.view.updated"}, "creative.set_view('p','client1','camera',{yaw=45})");
    registerOneCapability("creative.migrate",
        "Migrate project snapshots between supported schema versions.",
        "operation_result", optionsArg, "migrates persisted project schema",
        "nontransactional", true, {"creative.project.migrated"},
        "creative.migrate('p',2)");
    registerOneCapability("creative.list",
        "List creative project ids on this host.", "array<string>", {},
        "read-only project query", "read-only", false, {"creative.project.queried"},
        "creative.list()");

    registerOneCapability("creative.property_define",
        "Define a generalized typed property track for a target.",
        "operation_result", optionsArg, "creates durable property track in C01 state",
        "reversible by undo", true, {"creative.property.defined"}, "creative.property_define({...})",
        opHandler("property.define"));
    registerOneCapability("creative.property_keyframe",
        "Insert/update/move/delete a generalized keyframe with interpolation mode.",
        "operation_result", optionsArg, "mutates durable property track and emits keyframe event",
        "reversible by undo", true,
        {"creative.keyframe.created", "creative.keyframe.updated", "creative.keyframe.deleted"},
        "creative.property_keyframe({project_id='p',operation_id='op',author='local',target_id='camera',property='fov',args={action='insert',time_us=0,value=70,interpolation='linear'}})",
        opHandler("property.keyframe"));
    registerOneCapability("creative.timeline_create",
        "Create a generalized timeline document.",
        "operation_result", optionsArg, "creates durable timeline in C01 state",
        "reversible by undo", true, {"creative.timeline.created"},
        "creative.timeline_create({...})", opHandler("timeline.create"));
    registerOneCapability("creative.timeline_track",
        "Add a track to a generalized timeline.",
        "operation_result", optionsArg, "adds durable track to timeline",
        "reversible by undo", true, {"creative.timeline.track.added"},
        "creative.timeline_track({...})", opHandler("timeline.track"));
    registerOneCapability("creative.timeline_clip",
        "Add/move/trim/delete a timeline clip (optional ripple close-gap).",
        "operation_result", optionsArg, "mutates durable timeline clips",
        "reversible by undo", true,
        {"creative.timeline.clip.added", "creative.timeline.clip.moved", "creative.timeline.clip.trimmed", "creative.timeline.clip.removed"},
        "creative.timeline_clip({...})", opHandler("timeline.clip"));
    registerOneCapability("creative.timeline_marker",
        "Create/move/delete a timeline marker.",
        "operation_result", optionsArg, "mutates durable timeline markers",
        "reversible by undo", true,
        {"creative.timeline.marker.created", "creative.timeline.marker.updated", "creative.timeline.marker.deleted"},
        "creative.timeline_marker({...})", opHandler("timeline.marker"));
    registerOneCapability("creative.timeline_remap",
        "Set/delete a rational speed-ramp/freeze/reverse/catch-up remap on a clip.",
        "operation_result", optionsArg, "stores durable rational time remap",
        "reversible by undo", true, {"creative.timeline.remap.updated"},
        "creative.timeline_remap({...})", opHandler("timeline.remap"));
    registerOneCapability("creative.evaluate_property",
        "Evaluate a generalized property track at time_us (validated custom interpolation).",
        "evaluation_result",
        {argInfo("project_id", "string", true, "project id"),
         argInfo("target_id", "string", true, "property target id"),
         argInfo("property", "string", true, "property name"),
         argInfo("time_us", "integer", true, "evaluation time in microseconds"),
         argInfo("branch_id", "string", false, "branch id (default main)")},
        "read-only evaluation; emits creative.keyframe.evaluated",
        "read-only", false, readEvents,
        "creative.evaluate_property('p','camera','transform.position',1000000)",
        [](const std::vector<std::string>& args, std::string& error) {
            if (args.size() < 4) {
                error = "usage: creative.evaluate_property <project> <target> <property> <time_us> [branch]";
                return false;
            }
            std::int64_t timeUs = 0;
            try { timeUs = std::stoll(args[3]); } catch (...) {
                error = "time_us must be an integer"; return false;
            }
            const std::string branch = args.size() >= 5 ? args[4] : "main";
            const PropertyEvaluation evaluation = evaluateProperty(
                args[0], args[1], args[2], timeUs, branch);
            if (!evaluation.ok) { error = evaluation.error; return false; }
            return true;
        });
    registerOneCapability("creative.timeline_seek",
        "Seek a timeline to timeline_us and map to exact rational source time/frame.",
        "seek_result",
        {argInfo("project_id", "string", true, "project id"),
         argInfo("timeline_id", "string", true, "timeline id"),
         argInfo("timeline_us", "integer", true, "timeline position in microseconds"),
         argInfo("track_id", "string", false, "track id"),
         argInfo("fps", "rational_string", false, "output fps (default 24)"),
         argInfo("branch_id", "string", false, "branch id (default main)")},
        "read-only seek; emits creative.timeline.seek_completed",
        "read-only", false, seekEvents,
        "creative.timeline_seek('p','tl1',4500000,'video','24')",
        [](const std::vector<std::string>& args, std::string& error) {
            if (args.size() < 3) {
                error = "usage: creative.timeline_seek <project> <timeline> <timeline_us> [track] [fps] [branch]";
                return false;
            }
            std::int64_t timelineUs = 0;
            try { timelineUs = std::stoll(args[2]); } catch (...) {
                error = "timeline_us must be an integer"; return false;
            }
            const std::string track = args.size() >= 4 ? args[3] : "";
            const std::string fps = args.size() >= 5 ? args[4] : "24";
            const std::string branch = args.size() >= 6 ? args[5] : "main";
            const TimelineSeekResult seek = seekTimeline(
                args[0], args[1], timelineUs, track, fps, branch);
            if (!seek.ok) { error = seek.error; return false; }
            return true;
        });
    registerOneCapability("creative.audio_import",
        "Import and decode a WAV audio asset through the C01 operation pipeline.",
        "operation_result", optionsArg, "stores decoded WAV metadata/waveform in project audio state",
        "reversible by undo", true, {"audio_editor.media.imported", "audio_editor.media.import.failed"},
        "creative.audio_import({project_id='p',operation_id='a1',author='local',asset_id='tone',path='docs/evidence/creative-c08/tone.wav'})",
        opHandler("audio.import"));
    registerOneCapability("creative.audio_clip",
        "Add/update/trim/move/split/delete a timeline audio clip with volume/fade settings.",
        "operation_result", optionsArg, "mutates durable audio clip and C04 timeline clip",
        "reversible by undo", true,
        {"creative.audio.clip.added", "creative.audio.clip.updated", "creative.audio.clip.trimmed",
         "creative.audio.clip.moved", "creative.audio.clip.split", "creative.audio.clip.deleted"},
        "creative.audio_clip({project_id='p',operation_id='c1',author='local',timeline_id='tl1',clip_id='clip1',asset_id='tone',action='add',timeline_start_us=0})",
        opHandler("audio.clip"));
    registerOneCapability("creative.audio_annotation",
        "Set/delete versioned reusable BPM/beat/lyric song annotations.",
        "operation_result", optionsArg, "stores durable song annotation with content hash",
        "reversible by undo", true,
        {"creative.audio.annotation.updated", "creative.audio.annotation.deleted",
         "audio_editor.tempo.updated", "audio_editor.annotation.reused", "audio_editor.tempo.rejected"},
        "creative.audio_annotation({project_id='p',operation_id='n1',author='local',annotation_id='a1',asset_id='tone',bpm='120',lyrics={...}})",
        opHandler("audio.annotation"));
    registerOneCapability("creative.audio_waveform",
        "Generate deterministic waveform peaks for an imported audio asset.",
        "waveform_result",
        {argInfo("project_id", "string", true, "project id"),
         argInfo("asset_id", "string", true, "audio asset id"),
         argInfo("buckets", "integer", false, "bucket count (default 256)")},
        "read-only decode/waveform; emits audio_editor.waveform.generated",
        "read-only", false, {"audio_editor.waveform.generated"},
        "creative.audio_waveform('p','tone',256)",
        [](const std::vector<std::string>& args, std::string& error) {
            if (args.size() < 2) { error = "usage: creative.audio_waveform <project> <asset_id> [buckets]"; return false; }
            std::uint32_t buckets = 256;
            if (args.size() >= 3) { try { buckets = static_cast<std::uint32_t>(std::stoul(args[2])); } catch (...) { error = "buckets must be integer"; return false; } }
            const AudioWaveformResult r = generateWaveformForAsset(args[0], args[1], buckets);
            if (!r.ok) { error = r.error; return false; }
            return true;
        });
    registerOneCapability("creative.audio_mix",
        "Mix timeline audio clips with volume/fade/keyframed volume automation and measure stats.",
        "mix_result",
        {argInfo("project_id", "string", true, "project id"),
         argInfo("timeline_id", "string", false, "timeline filter"),
         argInfo("start_us", "integer", false, "range start"),
         argInfo("end_us", "integer", false, "range end")},
        "read-only PCM mix; emits audio_editor.mix.completed/failed",
        "read-only", false, {"audio_editor.mix.completed", "audio_editor.mix.failed"},
        "creative.audio_mix('p','tl1')",
        [](const std::vector<std::string>& args, std::string& error) {
            if (args.empty()) { error = "usage: creative.audio_mix <project> [timeline] [start_us] [end_us]"; return false; }
            std::int64_t startUs = 0, endUs = 0;
            try { if (args.size() >= 3) startUs = std::stoll(args[2]); if (args.size() >= 4) endUs = std::stoll(args[3]); } catch (...) { error = "range must be integer"; return false; }
            const AudioMixRuntimeResult r = mixProjectAudio(args[0], args.size() >= 2 ? args[1] : "", startUs, endUs);
            if (!r.ok) { error = r.error; return false; }
            return true;
        });
    registerOneCapability("creative.audio_seek",
        "Map timeline_us to exact audio sample and video frame for A/V sync.",
        "sync_result",
        {argInfo("project_id", "string", true, "project id"), argInfo("clip_id", "string", true, "audio clip id"),
         argInfo("timeline_us", "integer", true, "timeline position"), argInfo("fps", "rational_string", false, "output fps (default 24)")},
        "read-only sync mapping; emits audio_editor.sync.verified",
        "read-only", false, {"audio_editor.sync.verified"},
        "creative.audio_seek('p','clip1',4500000,'24')",
        [](const std::vector<std::string>& args, std::string& error) {
            if (args.size() < 3) { error = "usage: creative.audio_seek <project> <clip_id> <timeline_us> [fps]"; return false; }
            std::int64_t timelineUs = 0; try { timelineUs = std::stoll(args[2]); } catch (...) { error = "timeline_us must be integer"; return false; }
            const AudioSyncResult r = audioProjectSync(args[0], args[1], timelineUs, args.size() >= 4 ? args[3] : "24");
            if (!r.ok) { error = r.error; return false; }
            return true;
        });
    registerOneCapability("creative.audio_play",
        "Start miniaudio preview playback of an audio clip at timeline_us.",
        "transport_result",
        {argInfo("project_id", "string", true, "project id"), argInfo("clip_id", "string", true, "audio clip id"),
         argInfo("timeline_us", "integer", true, "timeline position")},
        "starts local playback; emits audio_editor.transport.started/failed",
        "reversible by audio_stop", false, {"audio_editor.transport.started", "audio_editor.transport.failed"},
        "creative.audio_play('p','clip1',500000)",
        [](const std::vector<std::string>& args, std::string& error) {
            if (args.size() < 3) { error = "usage: creative.audio_play <project> <clip_id> <timeline_us>"; return false; }
            std::int64_t timelineUs = 0; try { timelineUs = std::stoll(args[2]); } catch (...) { error = "timeline_us must be integer"; return false; }
            const AudioTransportResult r = audioTransportPlay(args[0], args[1], timelineUs);
            if (!r.ok) { error = r.error; return false; }
            return true;
        });
    registerOneCapability("creative.audio_transport_seek",
        "Seek active miniaudio preview playback to a clip timeline position.",
        "transport_result",
        {argInfo("project_id", "string", true, "project id"), argInfo("clip_id", "string", true, "audio clip id"),
         argInfo("timeline_us", "integer", true, "timeline position")},
        "seeks local playback; emits audio_editor.transport.seeked/failed",
        "reversible by audio_stop", false, {"audio_editor.transport.seeked", "audio_editor.transport.failed"},
        "creative.audio_transport_seek('p','clip1',1000000)",
        [](const std::vector<std::string>& args, std::string& error) {
            if (args.size() < 3) { error = "usage: creative.audio_transport_seek <project> <clip_id> <timeline_us>"; return false; }
            std::int64_t timelineUs = 0; try { timelineUs = std::stoll(args[2]); } catch (...) { error = "timeline_us must be integer"; return false; }
            const AudioTransportResult r = audioTransportSeek(args[0], args[1], timelineUs);
            if (!r.ok) { error = r.error; return false; }
            return true;
        });
    registerOneCapability("creative.audio_stop",
        "Stop active C08 miniaudio preview playback.",
        "transport_result", {}, "stops local preview; emits audio_editor.transport.stopped",
        "reversible by audio_play", false, {"audio_editor.transport.stopped"}, "creative.audio_stop()",
        [](const std::vector<std::string>&, std::string&) {
            const AudioTransportResult r = audioTransportStop();
            return r.ok;
        });
    registerOneCapability("creative.audio_export",
        "Export mixed timeline audio to WAV PCM16 and fully decode-validate it.",
        "export_result",
        {argInfo("project_id", "string", true, "project id"), argInfo("timeline_id", "string", true, "timeline id"),
         argInfo("path", "string", true, "output WAV path")},
        "writes WAV file; emits audio_editor.export.started/validated/invalid/failed",
        "reversible by removing output file", true,
        {"audio_editor.export.started", "audio_editor.export.validated", "audio_editor.export.invalid", "audio_editor.export.failed"},
        "creative.audio_export('p','tl1','renders/mix.wav')",
        [](const std::vector<std::string>& args, std::string& error) {
            if (args.size() < 3) { error = "usage: creative.audio_export <project> <timeline_id> <path>"; return false; }
            const AudioExportResult r = exportProjectAudio(args[0], args[1], args[2]);
            if (!r.ok) { error = r.error; return false; }
            return true;
        });
}

} // namespace MimitaCreative
