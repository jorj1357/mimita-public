// C01 creative kernel console command and runtime demo surface.
#include "creative/creative-commands.h"

#include <algorithm>
#include <cctype>
#include <cstdint>
#include <exception>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

#include <nlohmann/json.hpp>

#include "creative/creative-audio-core.h"
#include "creative/creative-audio.h"
#include "creative/creative-kernel.h"
#include "creative/creative-service.h"
#include "debug/structured-log.h"
#include "devtools/terminal.h"

namespace MimitaCreative {

namespace {

using json = nlohmann::json;
namespace fs = std::filesystem;

void log(const std::string& message)
{
    Terminal::instance().addLog(message);
}

void logResult(const OperationResult& result)
{
    std::ostringstream line;
    line << "[CREATIVE] " << (result.accepted ? "accepted" : "rejected");
    if (!result.operation_id.empty())
        line << " op=" << result.operation_id;
    if (!result.project_id.empty())
        line << " project=" << result.project_id;
    if (!result.branch_id.empty())
        line << " branch=" << result.branch_id;
    if (result.accepted) {
        line << " revision=" << result.revision
             << " seq=" << result.server_seq
             << " hash=" << result.content_hash
             << " tick=" << result.tick;
    } else {
        if (!result.stage.empty()) line << " stage=" << result.stage;
        if (!result.reason_code.empty()) line << " code=" << result.reason_code;
        if (!result.reason.empty()) line << " reason=" << result.reason;
    }
    log(line.str());
}

bool parseJsonOrString(const std::string& text, json& out)
{
    if (text.empty()) {
        out = "";
        return true;
    }
    try {
        out = json::parse(text);
        return true;
    } catch (...) {
        out = text;
        return false;
    }
}

bool parseUnsigned(const std::string& text, std::uint64_t& out)
{
    if (text.empty()) return false;
    try {
        std::size_t consumed = 0;
        const unsigned long long value = std::stoull(text, &consumed, 10);
        if (consumed != text.size()) return false;
        out = static_cast<std::uint64_t>(value);
        return true;
    } catch (...) {
        return false;
    }
}

std::string joinArgs(const std::vector<std::string>& args, std::size_t start)
{
    std::string out;
    for (std::size_t i = start; i < args.size(); ++i) {
        if (i > start) out.push_back(' ');
        out += args[i];
    }
    return out;
}

void emitQuery(const std::string& projectId, const std::string& branch,
               const ProjectQuery& query)
{
    int historyCount = 0;
    if (query.found) {
        const json parsed = json::parse(query.info_json, nullptr, false);
        if (parsed.is_object()) historyCount = parsed.value("history_count", 0);
    }
    StructuredLogger::instance().writeEvent(
        StructuredCategory::General, StructuredLevel::Important,
        "creative.project.queried", projectId, "creative kernel query", 0,
        {{"project_id", projectId},
         {"branch_id", branch},
         {"found", query.found},
         {"revision", query.revision},
         {"content_hash", query.content_hash},
         {"kind", query.kind},
         {"history_count", historyCount}},
        __FILE__, __LINE__, __func__);
}

void handleSubmit(const std::vector<std::string>& args)
{
    if (args.size() < 6) {
        log("[CREATIVE] submit <project_id> <operation_type> <operation_id> <author> <base_revision|current> [key=value ...]");
        return;
    }
    OperationRequest request;
    request.schema_version = "2";
    request.project_id = args[1];
    request.operation_type = args[2];
    request.operation_id = args[3];
    request.author = args[4];
    request.interface_name = "console";
    request.client_id = "console";
    request.session_id = "console";
    request.branch_id = "main";
    if (args[5] == "current" || args[5] == "auto" || args[5] == "-") {
        const ProjectQuery query = CreativeKernel::instance().queryProject(
            request.project_id, request.branch_id);
        request.base_revision = query.found ? query.revision : 0;
    } else if (!parseUnsigned(args[5], request.base_revision)) {
        log("[CREATIVE] base_revision must be an unsigned integer or 'current'");
        return;
    }
    json argsJson = json::object();
    bool haveArgsJson = false;
    std::vector<std::pair<std::string, std::string>> tokens;
    for (std::size_t i = 6; i < args.size(); ++i) {
        const std::size_t eq = args[i].find('=');
        if (eq == std::string::npos) {
            log("[CREATIVE] argument must be key=value: " + args[i]);
            return;
        }
        tokens.emplace_back(args[i].substr(0, eq), args[i].substr(eq + 1));
    }
    for (const auto& token : tokens) {
        const std::string& key = token.first;
        const std::string& value = token.second;
        if (key == "args") {
            json parsed;
            parseJsonOrString(value, parsed);
            if (parsed.is_object()) {
                argsJson = parsed;
                haveArgsJson = true;
            }
        } else if (key == "branch" || key == "branch_id") {
            request.branch_id = value;
        } else if (key == "client" || key == "client_id") {
            request.client_id = value;
        } else if (key == "session" || key == "session_id") {
            request.session_id = value;
        } else if (key == "interface") {
            request.interface_name = value;
        } else if (key == "target" || key == "object" || key == "target_object_id") {
            request.target_object_id = value;
        } else if (key == "property" || key == "target_property") {
            request.target_property = value;
        } else if (key == "base" || key == "base_revision") {
            std::uint64_t parsed = 0;
            if (parseUnsigned(value, parsed)) request.base_revision = parsed;
        } else if (key == "client_tick") {
            std::uint64_t parsed = 0;
            if (parseUnsigned(value, parsed)) request.client_tick = parsed;
        } else if (key == "requested_at_utc") {
            request.requested_at_utc = value;
        }
    }
    (void)haveArgsJson;
    for (const auto& token : tokens) {
        const std::string& key = token.first;
        if (key == "args" || key == "branch" || key == "branch_id" ||
            key == "client" || key == "client_id" || key == "session" ||
            key == "session_id" || key == "interface" || key == "target" ||
            key == "object" || key == "target_object_id" || key == "property" ||
            key == "target_property" || key == "base" || key == "base_revision" ||
            key == "client_tick" || key == "requested_at_utc")
            continue;
        json parsed;
        parseJsonOrString(token.second, parsed);
        argsJson[key] = parsed;
    }
    request.args_json = argsJson.dump();
    logResult(CreativeKernel::instance().submit(request));
}

void handleCreate(const std::vector<std::string>& args)
{
    if (args.size() < 3) {
        log("[CREATIVE] create <project_id> <kind: world|video|test> [owner] [name]");
        return;
    }
    const std::string owner = args.size() >= 4 ? args[3] : "local";
    const std::string name = args.size() >= 5 ? joinArgs(args, 4) : args[1];
    logResult(CreativeKernel::instance().createProject(
        args[1], args[2], owner, name, "console", "console", "console"));
}

void handleQuery(const std::vector<std::string>& args)
{
    if (args.size() < 2) {
        log("[CREATIVE] query/hash <project_id> [branch]");
        return;
    }
    const std::string branch = args.size() >= 3 ? args[2] : "main";
    const ProjectQuery query = CreativeKernel::instance().queryProject(
        args[1], branch, false);
    emitQuery(args[1], branch, query);
    if (!query.found) {
        log("[CREATIVE] not found: " + args[1] + " (" + query.error + ")");
        return;
    }
    log("[CREATIVE] project=" + query.project_id + " kind=" + query.kind +
        " branch=" + query.branch_id + " revision=" + std::to_string(query.revision) +
        " hash=" + query.content_hash);
}

bool parseI64Token(const std::string& text, std::int64_t& out)
{
    if (text.empty()) return false;
    try {
        std::size_t consumed = 0;
        const long long value = std::stoll(text, &consumed, 10);
        if (consumed != text.size()) return false;
        out = static_cast<std::int64_t>(value);
        return true;
    } catch (...) {
        return false;
    }
}

void submitC04Op(const std::string& project, const std::string& type,
                 const std::string& opId, const std::string& author,
                 const std::string& target, const std::string& property,
                 const json& opArgs)
{
    std::vector<std::string> submitArgs = {
        "submit", project, type, opId, author, "current"};
    if (!target.empty()) submitArgs.push_back("target=" + target);
    if (!property.empty()) submitArgs.push_back("property=" + property);
    submitArgs.push_back("args=" + opArgs.dump());
    handleSubmit(submitArgs);
}

void handleTimelineCreateCmd(const std::vector<std::string>& args)
{
    if (args.size() < 5) {
        log("[CREATIVE] timeline-create <project> <op-id> <author> <timeline-id>");
        return;
    }
    submitC04Op(args[1], "timeline.create", args[2], args[3], "", "",
                json{{"timeline_id", args[4]}});
}

void handleTrackAddCmd(const std::vector<std::string>& args)
{
    if (args.size() < 6) {
        log("[CREATIVE] track-add <project> <op-id> <author> <timeline-id> <track-id> [kind]");
        return;
    }
    json opArgs = {{"timeline_id", args[4]}, {"track_id", args[5]}};
    if (args.size() >= 7) opArgs["kind"] = args[6];
    submitC04Op(args[1], "timeline.track", args[2], args[3], "", "", opArgs);
}

void handleClipCmd(const std::vector<std::string>& args, const std::string& action)
{
    if (action == "add") {
        if (args.size() < 11) {
            log("[CREATIVE] clip-add <project> <op-id> <author> <timeline> <track> <clip> <source_start_us> <source_end_us> <timeline_start_us> <timeline_end_us>");
            return;
        }
        std::int64_t ss = 0, se = 0, ts = 0, te = 0;
        if (!parseI64Token(args[7], ss) || !parseI64Token(args[8], se) ||
            !parseI64Token(args[9], ts) || !parseI64Token(args[10], te)) {
            log("[CREATIVE] clip times must be integers"); return;
        }
        submitC04Op(args[1], "timeline.clip", args[2], args[3], "", "",
            json{{"timeline_id", args[4]}, {"track_id", args[5]},
                 {"clip_id", args[6]}, {"action", "add"},
                 {"source_start_us", ss}, {"source_end_us", se},
                 {"timeline_start_us", ts}, {"timeline_end_us", te}});
        return;
    }
    if (action == "move") {
        if (args.size() < 7) {
            log("[CREATIVE] clip-move <project> <op-id> <author> <timeline> <clip> <new_timeline_start_us>");
            return;
        }
        std::int64_t start = 0;
        if (!parseI64Token(args[6], start)) {
            log("[CREATIVE] clip move time must be an integer"); return;
        }
        submitC04Op(args[1], "timeline.clip", args[2], args[3], "", "",
            json{{"timeline_id", args[4]}, {"clip_id", args[5]},
                 {"action", "move"}, {"new_timeline_start_us", start}});
        return;
    }
    if (args.size() < 6) {
        log("[CREATIVE] clip-delete <project> <op-id> <author> <timeline> <clip> [none|close_gap]");
        return;
    }
    json opArgs = {{"timeline_id", args[4]}, {"clip_id", args[5]},
                   {"action", "delete"}};
    if (args.size() >= 7) opArgs["ripple"] = args[6];
    submitC04Op(args[1], "timeline.clip", args[2], args[3], "", "", opArgs);
}

void handleMarkerCmd(const std::vector<std::string>& args, const std::string& action)
{
    if (args.size() < 6) {
        log("[CREATIVE] marker-<create|move|delete> <project> <op-id> <author> <timeline> <marker-id> [time_us] [label]");
        return;
    }
    json opArgs = {{"timeline_id", args[4]}, {"marker_id", args[5]},
                   {"action", action}};
    if (action == "create" || action == "move") {
        if (args.size() < 7) {
            log("[CREATIVE] marker-" + action + " requires time_us");
            return;
        }
        std::int64_t timeUs = 0;
        if (!parseI64Token(args[6], timeUs)) {
            log("[CREATIVE] marker time_us must be an integer"); return;
        }
        opArgs["time_us"] = timeUs;
        if (action == "create" && args.size() >= 8)
            opArgs["label"] = joinArgs(args, 7);
    }
    submitC04Op(args[1], "timeline.marker", args[2], args[3], "", "", opArgs);
}

void handleRemapCmd(const std::vector<std::string>& args)
{
    if (args.size() < 7) {
        log("[CREATIVE] remap <project> <op-id> <author> <timeline> <clip> <segments=JSON|delete>");
        return;
    }
    json opArgs = {{"timeline_id", args[4]}, {"clip_id", args[5]}};
    const std::string& token = args[6];
    if (token == "delete" || token == "action=delete") {
        opArgs["action"] = "delete";
    } else if (token.rfind("segments=", 0) == 0) {
        json parsed;
        try {
            parsed = json::parse(token.substr(9));
        } catch (const std::exception& error) {
            log(std::string("[CREATIVE] invalid segments JSON: ") + error.what());
            return;
        }
        opArgs["action"] = "set";
        opArgs["segments"] = parsed;
    } else {
        log("[CREATIVE] remap requires segments=<JSON> or delete");
        return;
    }
    submitC04Op(args[1], "timeline.remap", args[2], args[3], "", "", opArgs);
}

void handlePropertyDefineCmd(const std::vector<std::string>& args)
{
    if (args.size() < 7) {
        log("[CREATIVE] property-define <project> <op-id> <author> <target> <property> <type>");
        return;
    }
    submitC04Op(args[1], "property.define", args[2], args[3], args[4], args[5],
                json{{"type", args[6]}});
}

void handleKeyframeCmd(const std::vector<std::string>& args)
{
    if (args.size() < 7) {
        log("[CREATIVE] keyframe <project> <op-id> <author> <target> <property> <insert|update|delete|move> [key=value ...]");
        return;
    }
    json opArgs = {{"action", args[6]}};
    for (std::size_t i = 7; i < args.size(); ++i) {
        const std::size_t eq = args[i].find('=');
        if (eq == std::string::npos) {
            log("[CREATIVE] keyframe argument must be key=value: " + args[i]);
            return;
        }
        const std::string key = args[i].substr(0, eq);
        json parsed;
        parseJsonOrString(args[i].substr(eq + 1), parsed);
        opArgs[key] = parsed;
    }
    submitC04Op(args[1], "property.keyframe", args[2], args[3], args[4], args[5],
                opArgs);
}

void handleEvaluateCmd(const std::vector<std::string>& args)
{
    if (args.size() < 5) {
        log("[CREATIVE] evaluate <project> <target> <property> <time_us> [branch]");
        return;
    }
    std::int64_t timeUs = 0;
    if (!parseI64Token(args[4], timeUs)) {
        log("[CREATIVE] evaluate time_us must be an integer"); return;
    }
    const std::string branch = args.size() >= 6 ? args[5] : "main";
    const PropertyEvaluation evaluation = evaluateProperty(
        args[1], args[2], args[3], timeUs, branch);
    if (!evaluation.ok) {
        log("[CREATIVE] evaluate failed: " + evaluation.error);
        return;
    }
    log("[CREATIVE] evaluate project=" + args[1] + " target=" + args[2] +
        " property=" + args[3] + " time_us=" + std::to_string(timeUs) +
        " type=" + evaluation.type + " value=" + evaluation.value_json +
        " hash=" + evaluation.content_hash);
}

void handleSeekCmd(const std::vector<std::string>& args)
{
    if (args.size() < 5) {
        log("[CREATIVE] seek <project> <timeline> <timeline_us> <track> [fps] [branch]");
        return;
    }
    std::int64_t timelineUs = 0;
    if (!parseI64Token(args[3], timelineUs)) {
        log("[CREATIVE] seek timeline_us must be an integer"); return;
    }
    const std::string fps = args.size() >= 6 ? args[5] : "24";
    const std::string branch = args.size() >= 7 ? args[6] : "main";
    const TimelineSeekResult seek = seekTimeline(
        args[1], args[2], timelineUs, args[4], fps, branch);
    if (!seek.ok) {
        log("[CREATIVE] seek failed: " + seek.error);
        return;
    }
    log("[CREATIVE] seek project=" + args[1] + " timeline=" + args[2] +
        " clip=" + seek.clip_id + " timeline_us=" + std::to_string(timelineUs) +
        " timeline_time=" + seek.timeline_time + " source_time=" + seek.source_time +
        " source_us=" + std::to_string(seek.source_us) +
        " output_frame=" + std::to_string(seek.output_frame) +
        " remap=" + std::string(seek.has_remap ? "true" : "false"));
}

bool parseKeyValueTokens(const std::vector<std::string>& args, std::size_t start,
                         json& opArgs)
{
    opArgs = json::object();
    for (std::size_t i = start; i < args.size(); ++i) {
        const std::size_t eq = args[i].find('=');
        if (eq == std::string::npos) {
            log("[CREATIVE] argument must be key=value: " + args[i]);
            return false;
        }
        const std::string key = args[i].substr(0, eq);
        json parsed;
        parseJsonOrString(args[i].substr(eq + 1), parsed);
        opArgs[key] = parsed;
    }
    return true;
}

void handleAudioCmd(const std::vector<std::string>& args)
{
    if (args.size() < 2) {
        log("[CREATIVE] audio <import|clip-add|clip-update|clip-trim|clip-move|clip-split|clip-delete|annotation|annotation-delete|waveform|mix|seek|play|transport-seek|stop|export> ...");
        return;
    }
    const std::string& sub = args[1];
    if (sub == "import") {
        if (args.size() < 7) {
            log("[CREATIVE] audio import <project> <op-id> <author> <asset-id> <path>");
            return;
        }
        submitC04Op(args[2], "audio.import", args[3], args[4], "", "",
                    json{{"asset_id", args[5]}, {"path", args[6]}});
        return;
    }
    if (sub == "clip-add" || sub == "clip-update" || sub == "clip-trim" ||
        sub == "clip-move" || sub == "clip-split" || sub == "clip-delete") {
        if (args.size() < 7) {
            log("[CREATIVE] audio " + sub + " <project> <op-id> <author> <timeline-id> <clip-id> [...]");
            return;
        }
        const std::string& project = args[2];
        const std::string& opId = args[3];
        const std::string& author = args[4];
        const std::string& timelineId = args[5];
        const std::string& clipId = args[6];
        json opArgs = {{"timeline_id", timelineId}, {"clip_id", clipId}};
        if (sub == "clip-add") {
            if (args.size() < 8) {
                log("[CREATIVE] audio clip-add requires asset-id");
                return;
            }
            opArgs["action"] = "add";
            opArgs["asset_id"] = args[7];
            json extra;
            if (!parseKeyValueTokens(args, 8, extra)) return;
            for (auto it = extra.begin(); it != extra.end(); ++it)
                opArgs[it.key()] = it.value();
        } else if (sub == "clip-update") {
            opArgs["action"] = "update";
            json extra;
            if (!parseKeyValueTokens(args, 7, extra)) return;
            for (auto it = extra.begin(); it != extra.end(); ++it)
                opArgs[it.key()] = it.value();
        } else if (sub == "clip-trim") {
            opArgs["action"] = "trim";
            json extra;
            if (!parseKeyValueTokens(args, 7, extra)) return;
            for (auto it = extra.begin(); it != extra.end(); ++it)
                opArgs[it.key()] = it.value();
        } else if (sub == "clip-move") {
            opArgs["action"] = "move";
            json extra;
            if (!parseKeyValueTokens(args, 7, extra)) return;
            for (auto it = extra.begin(); it != extra.end(); ++it)
                opArgs[it.key()] = it.value();
        } else if (sub == "clip-split") {
            opArgs["action"] = "split";
            json extra;
            if (!parseKeyValueTokens(args, 7, extra)) return;
            for (auto it = extra.begin(); it != extra.end(); ++it)
                opArgs[it.key()] = it.value();
        } else {
            opArgs["action"] = "delete";
        }
        submitC04Op(project, "audio.clip", opId, author, "", "", opArgs);
        return;
    }
    if (sub == "annotation" || sub == "annotation-delete") {
        if (args.size() < 7) {
            log("[CREATIVE] audio annotation <project> <op-id> <author> <annotation-id> <asset-id> [key=value...]");
            return;
        }
        const std::string& project = args[2];
        const std::string& opId = args[3];
        const std::string& author = args[4];
        json opArgs = {{"annotation_id", args[5]}};
        if (sub == "annotation-delete") {
            opArgs["action"] = "delete";
        } else {
            opArgs["action"] = "set";
            opArgs["asset_id"] = args[6];
            json extra;
            if (!parseKeyValueTokens(args, 7, extra)) return;
            for (auto it = extra.begin(); it != extra.end(); ++it)
                opArgs[it.key()] = it.value();
        }
        submitC04Op(project, "audio.annotation", opId, author, "", "", opArgs);
        return;
    }
    if (sub == "waveform") {
        if (args.size() < 4) {
            log("[CREATIVE] audio waveform <project> <asset-id> [buckets]");
            return;
        }
        std::uint32_t buckets = 256;
        if (args.size() >= 5) {
            std::int64_t parsed = 0;
            if (!parseI64Token(args[4], parsed) || parsed <= 0) {
                log("[CREATIVE] buckets must be positive integer");
                return;
            }
            buckets = static_cast<std::uint32_t>(parsed);
        }
        const AudioWaveformResult result = generateWaveformForAsset(
            args[2], args[3], buckets);
        if (!result.ok) {
            log("[CREATIVE] audio waveform failed: " + result.error);
            return;
        }
        log("[CREATIVE] audio waveform asset=" + args[3] +
            " buckets=" + std::to_string(buckets) +
            " peaks_hash=" + result.waveform.value("peaks_hash", std::string()) +
            " peak=" + std::to_string(result.waveform.value("peak", 0.0)) +
            " rms=" + std::to_string(result.waveform.value("rms", 0.0)));
        return;
    }
    if (sub == "mix") {
        if (args.size() < 3) {
            log("[CREATIVE] audio mix <project> [timeline-id] [start_us] [end_us]");
            return;
        }
        const std::string timelineId = args.size() >= 4 ? args[3] : "";
        std::int64_t startUs = 0, endUs = 0;
        if (args.size() >= 5 && !parseI64Token(args[4], startUs)) {
            log("[CREATIVE] mix start_us must be integer"); return;
        }
        if (args.size() >= 6 && !parseI64Token(args[5], endUs)) {
            log("[CREATIVE] mix end_us must be integer"); return;
        }
        const AudioMixRuntimeResult result = mixProjectAudio(
            args[2], timelineId, startUs, endUs);
        if (!result.ok) {
            log("[CREATIVE] audio mix failed: " + result.error);
            return;
        }
        log("[CREATIVE] audio mix frames=" +
            std::to_string(result.stats.value("output_frames", std::uint64_t(0))) +
            " peak=" + std::to_string(result.stats.value("peak", 0.0)) +
            " rms=" + std::to_string(result.stats.value("rms", 0.0)) +
            " mix_hash=" + result.stats.value("mix_hash", std::string()));
        return;
    }
    if (sub == "seek" || sub == "play" || sub == "transport-seek") {
        if (args.size() < 5) {
            log("[CREATIVE] audio " + sub + " <project> <clip-id> <timeline_us> [fps]");
            return;
        }
        std::int64_t timelineUs = 0;
        if (!parseI64Token(args[4], timelineUs)) {
            log("[CREATIVE] timeline_us must be integer"); return;
        }
        if (sub == "seek") {
            const std::string fps = args.size() >= 6 ? args[5] : "24";
            const AudioSyncResult result = audioProjectSync(
                args[2], args[3], timelineUs, fps);
            if (!result.ok) {
                log("[CREATIVE] audio sync failed: " + result.error);
                return;
            }
            log("[CREATIVE] audio sync sample=" +
                std::to_string(result.fields.value("audio_sample_index", std::int64_t(0))) +
                " frame=" +
                std::to_string(result.fields.value("video_frame_index", std::int64_t(0))) +
                " source_sample=" +
                std::to_string(result.fields.value("source_sample_index", std::int64_t(0))) +
                " fps=" + result.fields.value("fps", std::string()));
            return;
        }
        const AudioTransportResult result = sub == "play"
            ? audioTransportPlay(args[2], args[3], timelineUs)
            : audioTransportSeek(args[2], args[3], timelineUs);
        if (!result.ok) {
            log("[CREATIVE] audio transport failed: " + result.error);
            return;
        }
        log("[CREATIVE] audio transport " + sub + " source_us=" +
            std::to_string(result.fields.value("source_us", std::int64_t(0))) +
            " gain=" + std::to_string(result.fields.value("gain", 0.0)) +
            " playing=" + (result.fields.value("playing", false) ? "true" : "false"));
        return;
    }
    if (sub == "stop") {
        audioTransportStop();
        log("[CREATIVE] audio transport stopped");
        return;
    }
    if (sub == "export") {
        if (args.size() < 5) {
            log("[CREATIVE] audio export <project> <timeline-id> <wav-path>");
            return;
        }
        const AudioExportResult result = exportProjectAudio(
            args[2], args[3], args[4]);
        if (!result.ok) {
            log("[CREATIVE] audio export failed: " + result.error);
            return;
        }
        log("[CREATIVE] audio export path=" + result.path +
            " sha256=" + result.sha256 +
            " frames=" + std::to_string(result.frames) +
            " full_decode=" + std::string(result.full_decode ? "true" : "false"));
        return;
    }
    log("[CREATIVE] unknown audio subcommand: " + sub);
}

} // anonymous namespace

void registerCreativeCommands()
{
    Terminal::instance().registerCommand({
        "creative",
        "Generalized creative operation kernel (projects, history, undo, persistence)",
        "creative <status|create <id> <kind> [owner] [name]|open <id> [branch]|list|"
        "query|hash <id> [branch]|state <id> [branch]|history <id> [branch]|"
        "submit <id> <type> <op-id> <author> <base|current> [key=value ...]|"
        "undo <id> <author> [branch] [target]|redo <id> <author> [branch] [target]|"
        "fork <source> <new-id> <author> [source-branch] [target-branch] [base]|"
        "grant <id> <principal> <capability>|view <id> <session> <key> <value>|"
        "migrate <id> <schema>|verify-parity <a> <b>|selftest|root [path]|"
        "cleanup <id>|inject-torn <id> [branch]|"
        "timeline-create <project> <op-id> <author> <timeline>|"
        "track-add <project> <op-id> <author> <timeline> <track> [kind]|"
        "clip-add|clip-move|clip-delete ...|"
        "marker-create|marker-move|marker-delete ...|"
        "remap <project> <op-id> <author> <timeline> <clip> <segments=JSON|delete>|"
        "property-define <project> <op-id> <author> <target> <property> <type>|"
        "keyframe <project> <op-id> <author> <target> <property> <action> [key=value ...]|"
        "evaluate <project> <target> <property> <time_us> [branch]|"
        "seek <project> <timeline> <timeline_us> <track> [fps] [branch]|"
        "audio <import|clip-add|clip-update|clip-trim|clip-move|clip-delete|"
        "annotation|annotation-delete|waveform|mix|seek|play|transport-seek|"
        "stop|export> ...>",
        [](const std::vector<std::string>& args) {
            auto& kernel = CreativeKernel::instance();
            if (args.empty() || args[0] == "status") {
                log(std::string("[CREATIVE] version=") + versionString() +
                    " root=" + kernel.root() + " projects=" +
                    std::to_string(kernel.listProjects().size()));
                return;
            }
            const std::string& command = args[0];
            if (command == "create") {
                handleCreate(args);
                return;
            }
            if (command == "open") {
                if (args.size() < 2) {
                    log("[CREATIVE] open <project_id> [branch]");
                    return;
                }
                const std::string branch = args.size() >= 3 ? args[2] : "main";
                logResult(kernel.openProject(args[1], branch, "console", "console", "console"));
                return;
            }
            if (command == "list") {
                const auto projects = kernel.listProjects();
                std::string joined;
                for (const auto& id : projects) {
                    if (!joined.empty()) joined += ", ";
                    joined += id;
                }
                log("[CREATIVE] projects=" + std::to_string(projects.size()) +
                    " [" + joined + "]");
                return;
            }
            if (command == "query" || command == "hash") {
                handleQuery(args);
                return;
            }
            if (command == "state") {
                if (args.size() < 2) {
                    log("[CREATIVE] state <project_id> [branch]");
                    return;
                }
                const std::string branch = args.size() >= 3 ? args[2] : "main";
                const ProjectQuery query = kernel.queryProject(args[1], branch, false);
                emitQuery(args[1], branch, query);
                log("[CREATIVE] state=" + (query.found ? query.state_json : query.error));
                return;
            }
            if (command == "history") {
                if (args.size() < 2) {
                    log("[CREATIVE] history <project_id> [branch]");
                    return;
                }
                const std::string branch = args.size() >= 3 ? args[2] : "main";
                const ProjectQuery query = kernel.queryProject(args[1], branch, true);
                emitQuery(args[1], branch, query);
                log("[CREATIVE] history=" + (query.found ? query.history_json : query.error));
                return;
            }
            if (command == "submit") {
                handleSubmit(args);
                return;
            }
            if (command == "undo" || command == "redo") {
                if (args.size() < 3) {
                    log("[CREATIVE] " + command + " <project_id> <author> [branch] [target]");
                    return;
                }
                const std::string branch = args.size() >= 4 ? args[3] : "main";
                const std::string target = args.size() >= 5 ? args[4] : "";
                if (command == "undo")
                    logResult(kernel.undo(args[1], args[2], branch, target));
                else
                    logResult(kernel.redo(args[1], args[2], branch, target));
                return;
            }
            if (command == "fork") {
                if (args.size() < 4) {
                    log("[CREATIVE] fork <source> <new-id> <author> [source-branch] [target-branch] [base]");
                    return;
                }
                const std::string sourceBranch = args.size() >= 5 ? args[4] : "main";
                const std::string targetBranch = args.size() >= 6 ? args[5] : "main";
                std::uint64_t base = 0;
                if (args.size() >= 7) parseUnsigned(args[6], base);
                logResult(kernel.forkProject(args[1], args[2], args[3],
                                             sourceBranch, targetBranch,
                                             "console", "console", base));
                return;
            }
            if (command == "grant") {
                if (args.size() < 4) {
                    log("[CREATIVE] grant <project_id> <principal> <capability>");
                    return;
                }
                std::string error;
                if (kernel.grantCapability(args[1], args[2], args[3], error))
                    log("[CREATIVE] granted " + args[3] + " to " + args[2]);
                else
                    log("[CREATIVE] grant rejected: " + error);
                return;
            }
            if (command == "view") {
                if (args.size() < 5) {
                    log("[CREATIVE] view <project_id> <session> <key> <value>");
                    return;
                }
                json value;
                parseJsonOrString(joinArgs(args, 4), value);
                const bool ok = kernel.setView(args[1], args[2], args[3], value.dump());
                log(std::string("[CREATIVE] view ") + (ok ? "set" : "rejected") +
                    " project=" + args[1] + " session=" + args[2] +
                    " key=" + args[3]);
                return;
            }
            if (command == "migrate") {
                if (args.size() < 3) {
                    log("[CREATIVE] migrate <project_id> <schema_version>");
                    return;
                }
                std::uint64_t target = 0;
                if (!parseUnsigned(args[2], target)) {
                    log("[CREATIVE] schema_version must be an unsigned integer");
                    return;
                }
                logResult(kernel.migrateProject(args[1], static_cast<int>(target),
                                                "console", 0));
                return;
            }
            if (command == "verify-parity") {
                if (args.size() < 3) {
                    log("[CREATIVE] verify-parity <project_a> <project_b>");
                    return;
                }
                const ProjectQuery a = kernel.queryProject(args[1]);
                const ProjectQuery b = kernel.queryProject(args[2]);
                const bool equal = a.found && b.found &&
                    a.content_hash == b.content_hash && a.revision == b.revision;
                StructuredLogger::instance().writeEvent(
                    StructuredCategory::General, StructuredLevel::Important,
                    "creative.parity.verified", args[1].empty() ? "creative-parity" : args[1],
                    "cross-interface canonical parity check", 0,
                    {{"project_a", args[1]}, {"project_b", args[2]},
                     {"hash_a", a.content_hash}, {"hash_b", b.content_hash},
                     {"revision_a", a.revision}, {"revision_b", b.revision},
                     {"equal", equal}}, __FILE__, __LINE__, __func__);
                log(std::string("[CREATIVE] parity=") + (equal ? "equal" : "mismatch") +
                    " hash_a=" + a.content_hash + " hash_b=" + b.content_hash +
                    " rev_a=" + std::to_string(a.revision) +
                    " rev_b=" + std::to_string(b.revision));
                return;
            }
            if (command == "selftest") {
                const auto result = kernel.runSelfTest();
                log(std::string("[CREATIVE] selftest ") +
                    (result.passed ? "PASS" : "FAIL") + " " + result.report);
                return;
            }
            if (command == "root") {
                if (args.size() >= 2) {
                    kernel.setRoot(args[1]);
                }
                log("[CREATIVE] root=" + kernel.root());
                return;
            }
            if (command == "inject-torn") {
                if (args.size() < 2) {
                    log("[CREATIVE] inject-torn <project_id> [branch]");
                    return;
                }
                const std::string branch = args.size() >= 3 ? args[2] : "main";
                const fs::path journal = fs::path(kernel.root()) / args[1] /
                    "branches" / branch / "journal.jsonl";
                std::error_code ec;
                fs::create_directories(journal.parent_path(), ec);
                std::ofstream out(journal, std::ios::binary | std::ios::app);
                out << "{\"schema_version\":2,\"revision\":999999,\"history_entry\":{\"operation_id\":\"torn-interrupted-write";
                out.flush();
                out.close();
                StructuredLogger::instance().writeEvent(
                    StructuredCategory::General, StructuredLevel::Important,
                    "creative.test.torn_write_injected", args[1],
                    "append simulated interrupted journal line", 0,
                    {{"project_id", args[1]}, {"branch_id", branch},
                     {"journal_path", journal.string()}}, __FILE__, __LINE__, __func__);
                kernel.clearCache();
                log("[CREATIVE] injected torn journal tail for " + args[1]);
                return;
            }
            if (command == "cleanup") {
                if (args.size() < 2) {
                    log("[CREATIVE] cleanup <project_id>");
                    return;
                }
                std::error_code ec;
                const std::string creativeDir = (fs::path(kernel.root()) / args[1]).string();
                const std::string videoDir = (fs::path("replays") / "video-projects" / args[1]).string();
                fs::remove_all(creativeDir, ec);
                fs::remove_all(videoDir, ec);
                kernel.clearCache();
                StructuredLogger::instance().writeEvent(
                    StructuredCategory::General, StructuredLevel::Important,
                    "creative.test.cleanup", args[1],
                    "remove local creative test project directory", 0,
                    {{"project_id", args[1]}, {"creative_dir", creativeDir},
                     {"video_dir", videoDir}}, __FILE__, __LINE__, __func__);
                log("[CREATIVE] cleaned " + args[1]);
                return;
            }
            if (command == "timeline-create") { handleTimelineCreateCmd(args); return; }
            if (command == "track-add") { handleTrackAddCmd(args); return; }
            if (command == "clip-add") { handleClipCmd(args, "add"); return; }
            if (command == "clip-move") { handleClipCmd(args, "move"); return; }
            if (command == "clip-delete") { handleClipCmd(args, "delete"); return; }
            if (command == "marker-create") { handleMarkerCmd(args, "create"); return; }
            if (command == "marker-move") { handleMarkerCmd(args, "move"); return; }
            if (command == "marker-delete") { handleMarkerCmd(args, "delete"); return; }
            if (command == "remap") { handleRemapCmd(args); return; }
            if (command == "property-define") { handlePropertyDefineCmd(args); return; }
            if (command == "keyframe") { handleKeyframeCmd(args); return; }
            if (command == "evaluate") { handleEvaluateCmd(args); return; }
            if (command == "seek") { handleSeekCmd(args); return; }
            if (command == "audio") { handleAudioCmd(args); return; }
            log("[CREATIVE] unknown command: " + command);
        }});
    registerCreativeCapabilities();
}

} // namespace MimitaCreative
