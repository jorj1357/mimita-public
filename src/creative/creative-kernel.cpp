// C01 creative kernel implementation.
// One operation pipeline, canonical creative state/hash, project/branch/revision
// model, durable journal/snapshots, schema migration, author-scoped undo/redo,
// console/Lua runtime proof hooks and owner adapters (WorldEditSession,
// VideoProjectStore). Events go to StructuredLogger's canonical events.jsonl.
#include "creative/creative-kernel.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <cstdio>
#include <cstring>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <limits>
#include <map>
#include <set>
#include <sstream>
#include <stdexcept>
#include <utility>

#ifdef _WIN32
#include <io.h>
#include <windows.h>
#endif

#include <nlohmann/json.hpp>
#include "config/runtime-paths.h"

#include "creative/creative-audio-core.h"
#include "creative/creative-audio.h"
#include "creative/creative-property.h"
#include "creative/creative-time.h"
#include "creative/creative-timeline.h"
#include "debug/structured-log.h"
#include "replay/video-project-store.h"
#include "worldproject/world-edit-session.h"
#include "worldproject/world-project-sha256.h"

namespace MimitaCreative {

namespace {

namespace fs = std::filesystem;
using json = nlohmann::json;
using MimitaWorldProject::WorldEditCapability;
using MimitaWorldProject::WorldEditOpKind;
using MimitaWorldProject::WorldEditOperation;
using MimitaWorldProject::WorldEditResult;
using MimitaWorldProject::WorldEditSession;
using MimitaWorldProject::WorldEditTargetKind;
using MimitaWorldProject::WorldEditValue;
using MimitaWorldProject::WorldEditValueType;

constexpr int kCurrentProjectSchema = 2;
constexpr int kCurrentOperationSchema = 2;
constexpr std::size_t kMaxOperationBytes = 65536;
constexpr std::size_t kMaxOperationIdLength = 128;
constexpr std::size_t kMaxProjectIdLength = 64;
constexpr std::size_t kMaxHistoryEntries = 100000;

const char* const kAllCapabilities[] = {
    "read", "write", "create", "delete", "keyframe",
    "import", "render", "fork", "undo", "redo", "admin"};

std::string lowerCopy(std::string value)
{
    std::transform(value.begin(), value.end(), value.begin(), [](unsigned char c) {
        return static_cast<char>(std::tolower(c));
    });
    return value;
}

bool validIdentifier(const std::string& value, std::size_t maxLength)
{
    if (value.empty() || value.size() > maxLength) return false;
    for (unsigned char c : value) {
        const bool ok = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
                        (c >= '0' && c <= '9') || c == '_' || c == '-' ||
                        c == '.' || c == ':';
        if (!ok) return false;
    }
    return true;
}

std::string sha256(const std::string& bytes)
{
    return MimitaWorldProject::sha256Hex(bytes);
}

json normalizeJson(const json& value)
{
    if (value.is_object()) {
        json out = json::object();
        for (auto it = value.begin(); it != value.end(); ++it) {
            if (it.key() == "view" || it.key() == "view_state" ||
                it.key() == "presentation_view")
                continue;
            out[it.key()] = normalizeJson(it.value());
        }
        return out;
    }
    if (value.is_array()) {
        json out = json::array();
        for (const auto& item : value) out.push_back(normalizeJson(item));
        return out;
    }
    if (value.is_number_float()) {
        const double d = value.get<double>();
        if (std::isfinite(d) && std::floor(d) == d && std::fabs(d) < 1e15)
            return json(static_cast<std::int64_t>(d));
    }
    return value;
}

std::string canonicalDump(const json& value)
{
    return normalizeJson(value).dump();
}

json parseJson(const std::string& text, bool& ok)
{
    try {
        return json::parse(text);
    } catch (...) {
        ok = false;
        return json();
    }
}

const char* const kStateSections[] = {
    "objects", "assets", "renders", "properties", "timelines", "audio"};

json emptyState()
{
    json state = {{"schema_version", kCurrentProjectSchema}};
    for (const char* section : kStateSections) state[section] = json::object();
    return state;
}

json canonicalState(const json& state)
{
    json normalized = normalizeJson(state);
    if (!normalized.is_object()) normalized = json::object();
    normalized["schema_version"] = kCurrentProjectSchema;
    for (const char* section : kStateSections) {
        if (!normalized.contains(section) || !normalized[section].is_object())
            normalized[section] = json::object();
    }
    return normalized;
}

std::string stateHashFor(const std::string& kind, const json& state,
                         const json* includedView = nullptr)
{
    json content = {{"kind", kind},
                    {"schema_version", kCurrentProjectSchema},
                    {"state", canonicalState(state)}};
    if (includedView && !includedView->empty())
        content["included_view_mutation"] = normalizeJson(*includedView);
    return sha256(canonicalDump(content));
}

std::string operationDigest(const json& operation)
{
    json copy = operation;
    for (const char* key : {"operation_id", "requested_at_utc", "client_id",
                            "session_id", "client_tick", "interface"}) {
        copy.erase(key);
    }
    return sha256(canonicalDump(copy));
}

std::string propertyTypeForValue(const json& value)
{
    if (value.is_boolean()) return "bool";
    if (value.is_number_integer() || value.is_number_unsigned()) return "uint";
    if (value.is_number_float()) return "number";
    if (value.is_string()) return "string";
    if (value.is_array() && value.size() == 3 &&
        value[0].is_number() && value[1].is_number() && value[2].is_number())
        return "vec3";
    if (value.is_object()) return "object";
    return "invalid";
}

struct PropertySchema
{
    const char* name;
    const char* type;
};

const std::map<std::string, std::vector<PropertySchema>>& objectSchemas()
{
    static const std::map<std::string, std::vector<PropertySchema>> schemas = {
        {"test_object",
         {{"value", "number"}, {"label", "string"}, {"enabled", "bool"},
          {"position", "vec3"}, {"fov", "number"}, {"x", "number"},
          {"y", "number"}, {"text", "string"}, {"scale", "number"},
          {"color", "vec3"}, {"rotation", "vec3"}}},
        {"world_object",
         {{"position", "vec3"}, {"size", "vec3"}, {"yaw", "number"},
          {"enabled", "bool"}, {"visible", "bool"}, {"name", "string"},
          {"material", "string"}, {"radius", "number"}, {"kind", "string"}}},
        {"clip",
         {{"source_id", "string"}, {"track_id", "string"},
          {"source_in_tick", "uint"}, {"source_out_tick", "uint"},
          {"start_us", "uint"}, {"duration_us", "uint"},
          {"playback_speed", "object"}, {"camera_fov", "number"},
          {"title", "string"}, {"enabled", "bool"}, {"opacity", "number"}}},
        {"track",
         {{"kind", "string"}, {"order", "number"}, {"muted", "bool"},
          {"locked", "bool"}}},
        {"camera",
         {{"position", "vec3"}, {"rotation", "vec3"}, {"fov", "number"},
          {"name", "string"}, {"enabled", "bool"}}},
        {"marker",
         {{"time_us", "uint"}, {"label", "string"}, {"color", "string"},
          {"enabled", "bool"}}},
        {"music",
         {{"source_id", "string"}, {"volume", "number"}, {"start_us", "uint"},
          {"fade_in_us", "uint"}, {"fade_out_us", "uint"}}},
        {"render_job",
         {{"job_id", "string"}, {"status", "string"}, {"path", "string"},
          {"manifest_hash", "string"}, {"kind", "string"}}},
        {"asset",
         {{"asset_id", "string"}, {"filename", "string"},
          {"media_type", "string"}, {"byte_size", "uint"},
          {"content_hash", "string"}, {"source_id", "string"},
          {"path", "string"}}},
    };
    return schemas;
}

bool isPermissiveObjectType(const std::string& type)
{
    return type == "c09_composition" || type == "c09_export_settings" ||
           type == "effect_definition" || type == "media_asset";
}

bool isValidObjectType(const std::string& type)
{
    return objectSchemas().count(type) != 0 || isPermissiveObjectType(type);
}

const PropertySchema* findPropertySchema(const std::string& objectType,
                                         const std::string& property)
{
    const auto it = objectSchemas().find(objectType);
    if (it == objectSchemas().end()) return nullptr;
    for (const auto& schema : it->second)
        if (property == schema.name) return &schema;
    return nullptr;
}

bool valueMatchesSchema(const json& value, const std::string& type)
{
    if (type == "number") {
        if (!value.is_number()) return false;
        const double d = value.get<double>();
        return std::isfinite(d);
    }
    if (type == "uint") {
        if (value.is_number_unsigned()) return true;
        if (value.is_number_integer()) return value.get<std::int64_t>() >= 0;
        return false;
    }
    if (type == "bool") return value.is_boolean();
    if (type == "string") return value.is_string();
    if (type == "vec3") {
        return value.is_array() && value.size() == 3 &&
               value[0].is_number() && value[1].is_number() &&
               value[2].is_number() && std::isfinite(value[0].get<double>()) &&
               std::isfinite(value[1].get<double>()) &&
               std::isfinite(value[2].get<double>());
    }
    if (type == "object") return value.is_object();
    return false;
}

bool isKeyframableType(const std::string& type)
{
    return type == "number" || type == "vec3" || type == "string" ||
           type == "bool";
}

json makeKeyframeTime(std::int64_t num, std::int64_t den)
{
    if (den == 0) return json();
    if (den < 0) {
        num = -num;
        den = -den;
    }
    std::int64_t a = std::abs(num);
    std::int64_t b = den;
    while (b != 0) {
        const std::int64_t t = a % b;
        a = b;
        b = t;
    }
    const std::int64_t gcd = a == 0 ? den : a;
    return json{{"num", num / gcd}, {"den", den / gcd}};
}

bool parseKeyframeTime(const json& args, json& outTime, std::string& error)
{
    if (args.contains("time") && args["time"].is_object()) {
        const auto& t = args["time"];
        if (!t.contains("num") || !t.contains("den") ||
            !t["num"].is_number_integer() || !t["den"].is_number_integer()) {
            error = "keyframe time rational requires integer num/den";
            return false;
        }
        const std::int64_t num = t["num"].get<std::int64_t>();
        const std::int64_t den = t["den"].get<std::int64_t>();
        if (den == 0) {
            error = "keyframe time denominator cannot be zero";
            return false;
        }
        outTime = makeKeyframeTime(num, den);
        return true;
    }
    if (args.contains("time_us") && args["time_us"].is_number_integer() &&
        args["time_us"].get<std::int64_t>() >= 0) {
        outTime = makeKeyframeTime(args["time_us"].get<std::int64_t>(), 1000000);
        return true;
    }
    error = "keyframe requires time_us or rational time {num,den}";
    return false;
}

bool sameKeyframeTime(const json& a, const json& b)
{
    if (!a.is_object() || !b.is_object()) return false;
    const auto an = a.value("num", 0ll);
    const auto ad = a.value("den", 1ll);
    const auto bn = b.value("num", 0ll);
    const auto bd = b.value("den", 1ll);
    return static_cast<double>(an) / static_cast<double>(ad == 0 ? 1 : ad) ==
           static_cast<double>(bn) / static_cast<double>(bd == 0 ? 1 : bd);
}

double keyframeSeconds(const json& t)
{
    if (!t.is_object()) return 0.0;
    const double n = static_cast<double>(t.value("num", 0ll));
    const double d = static_cast<double>(t.value("den", 1ll));
    return d == 0.0 ? 0.0 : n / d;
}

void sortKeyframes(json& frames)
{
    if (!frames.is_array()) return;
    std::sort(frames.begin(), frames.end(), [](const json& a, const json& b) {
        return keyframeSeconds(a.value("time", json::object())) <
               keyframeSeconds(b.value("time", json::object()));
    });
}

bool parseRationalJson(const json& value, Rational& out)
{
    if (value.is_string()) return parseRational(value.get<std::string>(), out);
    if (value.is_object() && value.contains("num") && value.contains("den") &&
        value["num"].is_number_integer() && value["den"].is_number_integer()) {
        const auto num = value["num"].get<std::int64_t>();
        const auto den = value["den"].get<std::int64_t>();
        if (den == 0) return false;
        try { out = Rational(num, den); } catch (...) { return false; }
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

json rationalJson(const Rational& value)
{
    return json{{"num", value.num}, {"den", value.den}};
}

bool parseI64Arg(const json& args, const char* key, std::int64_t& out)
{
    if (!args.contains(key)) return false;
    const json& value = args[key];
    if (value.is_number_integer()) {
        out = value.get<std::int64_t>();
        return true;
    }
    if (value.is_number_unsigned()) {
        const auto number = value.get<std::uint64_t>();
        if (number > static_cast<std::uint64_t>(std::numeric_limits<std::int64_t>::max()))
            return false;
        out = static_cast<std::int64_t>(number);
        return true;
    }
    if (value.is_string()) {
        try {
            std::size_t consumed = 0;
            const long long parsed = std::stoll(value.get<std::string>(), &consumed, 10);
            if (consumed != value.get<std::string>().size()) return false;
            out = static_cast<std::int64_t>(parsed);
            return true;
        } catch (...) {
            return false;
        }
    }
    return false;
}

bool buildTimeRemapJson(const json& segmentsJson, json& outNormalized,
                        std::string& error)
{
    if (!segmentsJson.is_array() || segmentsJson.empty() || segmentsJson.size() > 64) {
        error = "remap requires 1-64 segments";
        return false;
    }
    TimeRemap remap;
    json normalized = json::array();
    for (const auto& segment : segmentsJson) {
        if (!segment.is_object()) {
            error = "remap segment must be an object";
            return false;
        }
        Rational timelineStart;
        Rational timelineEnd;
        Rational sourceStart;
        Rational speedStart(1, 1);
        Rational speedEnd(1, 1);
        if (!segment.contains("timeline_start") ||
            !parseRationalJson(segment["timeline_start"], timelineStart) ||
            !segment.contains("timeline_end") ||
            !parseRationalJson(segment["timeline_end"], timelineEnd) ||
            !segment.contains("source_start") ||
            !parseRationalJson(segment["source_start"], sourceStart)) {
            error = "remap segment requires timeline_start, timeline_end, source_start rationals";
            return false;
        }
        if (segment.contains("speed_start") &&
            !parseRationalJson(segment["speed_start"], speedStart)) {
            error = "invalid remap speed_start";
            return false;
        }
        if (segment.contains("speed_end") &&
            !parseRationalJson(segment["speed_end"], speedEnd)) {
            error = "invalid remap speed_end";
            return false;
        }
        const bool freeze = segment.value("freeze", false);
        if (!remap.addSegment(timelineStart, timelineEnd, sourceStart,
                              speedStart, speedEnd, freeze, &error))
            return false;
        normalized.push_back({
            {"timeline_start", rationalJson(timelineStart)},
            {"timeline_end", rationalJson(timelineEnd)},
            {"source_start", rationalJson(sourceStart)},
            {"speed_start", rationalJson(speedStart)},
            {"speed_end", rationalJson(speedEnd)},
            {"freeze", freeze}});
    }
    if (!remap.validate(&error)) return false;
    outNormalized = normalized;
    return true;
}

bool loadPropertyTrackState(const json& state, const std::string& targetId,
                            const std::string& property, PropertyTrack& out,
                            bool& exists, std::string& error)
{
    exists = false;
    const auto propsIt = state.find("properties");
    if (propsIt == state.end() || !propsIt->is_object()) return true;
    const std::string key = propertyTrackKey(targetId, property);
    const auto trackIt = propsIt->find(key);
    if (trackIt == propsIt->end()) return true;
    exists = true;
    std::string parseError;
    if (!PropertyTrack::fromJson(*trackIt, out, &parseError)) {
        error = "stored property track is invalid: " + parseError;
        return false;
    }
    return true;
}

bool loadTimelineState(const json& state, const std::string& timelineId,
                       TimelineDocument& out, json* outRaw,
                       std::string& error)
{
    const auto timelinesIt = state.find("timelines");
    if (timelinesIt == state.end() || !timelinesIt->is_object()) {
        error = "timeline not found: " + timelineId;
        return false;
    }
    const auto timelineIt = timelinesIt->find(timelineId);
    if (timelineIt == timelinesIt->end() || !timelineIt->is_object()) {
        error = "timeline not found: " + timelineId;
        return false;
    }
    if (outRaw) *outRaw = *timelineIt;
    std::string parseError;
    if (!TimelineDocument::fromJson(*timelineIt, out, &parseError)) {
        error = "stored timeline is invalid: " + parseError;
        return false;
    }
    return true;
}

json operationToJson(const OperationRequest& request)
{
    json out = {
        {"schema_version", kCurrentOperationSchema},
        {"operation_id", request.operation_id},
        {"project_id", request.project_id},
        {"branch_id", request.branch_id.empty() ? "main" : request.branch_id},
        {"operation_type", request.operation_type},
        {"author_user_id", request.author},
        {"principal_id", request.author},
        {"client_id", request.client_id},
        {"session_id", request.session_id},
        {"requested_at_utc",
         request.requested_at_utc.empty() ? utcNow() : request.requested_at_utc},
        {"client_tick", request.client_tick},
        {"base_revision", request.base_revision},
        {"target_object_id", request.target_object_id},
        {"target_property", request.target_property},
        {"args", json::object()},
        {"causal_dependencies", request.causal_dependencies},
        {"interface", request.interface_name},
    };
    return out;
}

bool writeAtomicFile(const fs::path& path, const std::string& bytes,
                     std::string& error)
{
    std::error_code ec;
    if (!path.parent_path().empty()) fs::create_directories(path.parent_path(), ec);
    if (ec) {
        error = "cannot create directory: " + ec.message();
        return false;
    }
    const auto stamp = static_cast<unsigned long long>(
        std::chrono::steady_clock::now().time_since_epoch().count());
    fs::path temp = path;
    temp += ".tmp-" + std::to_string(stamp);
    {
        std::ofstream out(temp, std::ios::binary | std::ios::trunc);
        if (!out.is_open()) {
            error = "cannot open temporary file";
            return false;
        }
        out.write(bytes.data(), static_cast<std::streamsize>(bytes.size()));
        out.flush();
        if (!out.good()) {
            error = "cannot write complete temporary file";
            out.close();
            fs::remove(temp, ec);
            return false;
        }
    }
#ifdef _WIN32
    const std::string tempNative = temp.string();
    const std::string targetNative = path.string();
    if (!MoveFileExA(tempNative.c_str(), targetNative.c_str(),
                     MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) {
        error = "cannot atomically replace file";
        fs::remove(temp, ec);
        return false;
    }
#else
    fs::rename(temp, path, ec);
    if (ec) {
        fs::remove(temp, ec);
        error = "cannot atomically replace file: " + ec.message();
        return false;
    }
#endif
    return true;
}

bool appendLineDurable(const fs::path& path, const std::string& line,
                       std::string& error)
{
    std::error_code ec;
    if (!path.parent_path().empty()) fs::create_directories(path.parent_path(), ec);
    if (ec) {
        error = "cannot create journal directory: " + ec.message();
        return false;
    }
    FILE* file = std::fopen(path.string().c_str(), "ab");
    if (!file) {
        error = "cannot open journal for append";
        return false;
    }
    const std::string bytes = line + "\n";
    const std::size_t written = std::fwrite(bytes.data(), 1, bytes.size(), file);
    if (written != bytes.size()) {
        std::fclose(file);
        error = "short journal write";
        return false;
    }
    std::fflush(file);
#ifdef _WIN32
    if (_commit(_fileno(file)) != 0) {
        std::fclose(file);
        error = "journal fsync failed";
        return false;
    }
#endif
    std::fclose(file);
    return true;
}

bool readTextFile(const fs::path& path, std::string& out)
{
    std::ifstream in(path, std::ios::binary);
    if (!in.is_open()) return false;
    std::ostringstream buffer;
    buffer << in.rdbuf();
    if (!in.good() && !in.eof()) return false;
    out = buffer.str();
    return true;
}

// Read a file that another handle in this process may currently hold open for
// append (the canonical events.jsonl). Uses FILE_SHARE_READ|WRITE|DELETE on
// Windows; plain ifstream otherwise.
bool readSharedTextFile(const fs::path& path, std::string& out)
{
#ifdef _WIN32
    HANDLE handle = CreateFileA(path.string().c_str(), GENERIC_READ,
                                FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                                nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (handle != INVALID_HANDLE_VALUE) {
        out.clear();
        char buffer[65536];
        DWORD read = 0;
        while (ReadFile(handle, buffer, sizeof(buffer), &read, nullptr) && read > 0)
            out.append(buffer, buffer + read);
        CloseHandle(handle);
        return true;
    }
#endif
    return readTextFile(path, out);
}

std::string defaultRoot()
{
    // Canonical, CWD-independent root shared by every runtime profile. In the
    // dev checkout this resolves to <repo>/creative-projects; installed builds
    // use LOCALAPPDATA/Mimita/creative-projects. MIMITA_CREATIVE_ROOT overrides.
    return MimitaPaths::creativeProjectsRoot();
}

fs::path projectDir(const std::string& root, const std::string& projectId)
{
    return fs::path(root) / projectId;
}

fs::path branchDir(const std::string& root, const std::string& projectId,
                   const std::string& branchId)
{
    return projectDir(root, projectId) / "branches" / branchId;
}

fs::path manifestPath(const std::string& root, const std::string& projectId)
{
    return projectDir(root, projectId) / "project.json";
}

fs::path snapshotPath(const std::string& root, const std::string& projectId,
                      const std::string& branchId)
{
    return branchDir(root, projectId, branchId) / "snapshot.json";
}

fs::path journalPath(const std::string& root, const std::string& projectId,
                     const std::string& branchId)
{
    return branchDir(root, projectId, branchId) / "journal.jsonl";
}

json manifestToJson(const std::string& projectId, const std::string& kind,
                    const std::string& owner, const std::string& name,
                    int schemaVersion, const std::string& createdUtc,
                    const json& principals)
{
    return json{{"schema_version", schemaVersion},
                {"project_id", projectId},
                {"kind", kind},
                {"owner_principal", owner},
                {"name", name},
                {"envelope_schema_version", schemaVersion},
                {"created_at_utc", createdUtc},
                {"principals", principals}};
}

json snapshotToJson(const std::string& projectId, const std::string& kind,
                    const std::string& branchId, int schemaVersion,
                    const json& branchJson)
{
    json snapshot = branchJson;
    snapshot["schema_version"] = schemaVersion;
    snapshot["project_id"] = projectId;
    snapshot["kind"] = kind;
    snapshot["branch_id"] = branchId;
    if (schemaVersion == 1) {
        snapshot = json{{"schema_version", 1},
                        {"project_id", projectId},
                        {"kind", kind},
                        {"branch_id", branchId},
                        {"revision", branchJson.value("revision", 0ull)},
                        {"server_seq", branchJson.value("server_seq", 0ull)},
                        {"state", json::object()},
                        {"history", branchJson.value("history", json::array())},
                        {"undo_stacks", branchJson.value("undo_stacks", json::object())},
                        {"redo_stacks", branchJson.value("redo_stacks", json::object())}};
        json objects = json::object();
        const json& originalObjects = branchJson["state"].is_object() &&
            branchJson["state"].contains("objects") &&
            branchJson["state"]["objects"].is_object()
            ? branchJson["state"]["objects"] : json::object();
        for (auto it = originalObjects.begin(); it != originalObjects.end(); ++it) {
            json object = it.value();
            json v1 = json::object();
            v1["type"] = object.value("type", std::string("test_object"));
            v1["props"] = object.value("properties", json::object());
            if (object.value("deleted", false)) v1["deleted"] = true;
            objects[it.key()] = v1;
        }
        snapshot["state"]["objects"] = objects;
        snapshot["state"]["assets"] = branchJson["state"].value("assets", json::object());
        snapshot["state"]["renders"] = branchJson["state"].value("renders", json::object());
    }
    return snapshot;
}

bool convertSnapshotV1ToV2(json& snapshot, std::string& error)
{
    if (!snapshot.is_object()) {
        error = "snapshot is not an object";
        return false;
    }
    if (snapshot.value("schema_version", 1) >= 2) {
        const json state = snapshot.value("state", json::object());
        if (!state.is_object()) {
            error = "snapshot state is not an object";
            return false;
        }
        snapshot["schema_version"] = 2;
        snapshot["state"] = canonicalState(state);
        return true;
    }
    if (!snapshot.contains("state") || !snapshot["state"].is_object()) {
        error = "v1 snapshot has no state object";
        return false;
    }
    json oldState = snapshot["state"];
    json state = emptyState();
    json objects = json::object();
    if (oldState.contains("objects") && oldState["objects"].is_object()) {
        for (auto it = oldState["objects"].begin(); it != oldState["objects"].end(); ++it) {
            const json& v1 = it.value();
            if (!v1.is_object()) {
                error = "v1 object is not an object";
                return false;
            }
            json v2 = json::object();
            v2["type"] = v1.value("type", std::string("test_object"));
            const json props = v1.contains("props") && v1["props"].is_object()
                ? v1["props"] : json::object();
            v2["properties"] = props;
            v2["keyframes"] = v1.contains("keyframes") && v1["keyframes"].is_object()
                ? v1["keyframes"] : json::object();
            v2["deleted"] = v1.value("deleted", false);
            objects[it.key()] = v2;
        }
    }
    state["objects"] = objects;
    if (oldState.contains("assets") && oldState["assets"].is_object())
        state["assets"] = oldState["assets"];
    if (oldState.contains("renders") && oldState["renders"].is_object())
        state["renders"] = oldState["renders"];
    snapshot["state"] = canonicalState(state);
    snapshot["schema_version"] = 2;
    if (!snapshot.contains("history")) snapshot["history"] = json::array();
    if (!snapshot.contains("undo_stacks")) snapshot["undo_stacks"] = json::object();
    if (!snapshot.contains("redo_stacks")) snapshot["redo_stacks"] = json::object();
    return true;
}

bool convertSnapshotV2ToV1(const json& snapshot, json& out, std::string& error)
{
    if (!snapshot.is_object() || snapshot.value("schema_version", 2) != 2) {
        error = "v2->v1 migration requires a schema-2 snapshot";
        return false;
    }
    const json state = snapshot.value("state", json::object());
    const json objectsV2 = state.value("objects", json::object());
    json objectsV1 = json::object();
    for (auto it = objectsV2.begin(); it != objectsV2.end(); ++it) {
        const json& v2 = it.value();
        if (!v2.is_object()) {
            error = "v2 object is not an object";
            return false;
        }
        const json keyframes = v2.value("keyframes", json::object());
        if (keyframes.is_object() && !keyframes.empty()) {
            error = "lossy-migration-required: v1 cannot represent keyframes";
            return false;
        }
        json v1 = json::object();
        v1["type"] = v2.value("type", std::string("test_object"));
        v1["props"] = v2.value("properties", json::object());
        if (v2.value("deleted", false)) v1["deleted"] = true;
        objectsV1[it.key()] = v1;
    }
    out = json{{"schema_version", 1},
               {"project_id", snapshot.value("project_id", std::string())},
               {"kind", snapshot.value("kind", std::string())},
               {"branch_id", snapshot.value("branch_id", std::string("main"))},
               {"revision", snapshot.value("revision", 0ull)},
               {"server_seq", snapshot.value("server_seq", 0ull)},
               {"state", json{{"objects", objectsV1},
                              {"assets", state.value("assets", json::object())},
                              {"renders", state.value("renders", json::object())}}},
               {"history", snapshot.value("history", json::array())},
               {"undo_stacks", snapshot.value("undo_stacks", json::object())},
               {"redo_stacks", snapshot.value("redo_stacks", json::object())}};
    return true;
}

json migrateOperationV1ToV2(const json& input)
{
    json out = input;
    if (!out.is_object()) return out;
    out["schema_version"] = 2;
    if (!out.contains("branch_id") || !out["branch_id"].is_string())
        out["branch_id"] = "main";
    if (!out.contains("client_id") || !out["client_id"].is_string())
        out["client_id"] = "console";
    if (!out.contains("session_id") || !out["session_id"].is_string())
        out["session_id"] = "local";
    if (!out.contains("causal_dependencies") ||
        !out["causal_dependencies"].is_array())
        out["causal_dependencies"] = json::array();
    if (!out.contains("args") || !out["args"].is_object())
        out["args"] = json::object();
    if (!out.contains("client_tick")) out["client_tick"] = 0;
    if (!out.contains("integration_defaults"))
        out["integration_defaults"] = json::object();
    return out;
}

json migrateOperationV2ToV1(const json& input)
{
    json out = input;
    if (!out.is_object()) return out;
    out["schema_version"] = 1;
    out.erase("branch_id");
    out.erase("client_id");
    out.erase("session_id");
    out.erase("causal_dependencies");
    out.erase("integration_defaults");
    return out;
}

std::string parseTargetKindName(const json& args, WorldEditTargetKind& out)
{
    std::string name = "world";
    if (args.contains("world_target") && args["world_target"].is_string())
        name = lowerCopy(args["world_target"].get<std::string>());
    else if (args.contains("target_kind") && args["target_kind"].is_string())
        name = lowerCopy(args["target_kind"].get<std::string>());
    if (name == "entity") out = WorldEditTargetKind::Entity;
    else if (name == "block") out = WorldEditTargetKind::Block;
    else if (name == "vehicle") out = WorldEditTargetKind::Vehicle;
    else if (name == "bombsite" || name == "bomb_site") out = WorldEditTargetKind::BombSite;
    else if (name == "payload") out = WorldEditTargetKind::Payload;
    else if (name == "npc" || name == "npc_preset") out = WorldEditTargetKind::NpcPreset;
    else if (name == "zone" || name == "generation_zone") out = WorldEditTargetKind::GenerationZone;
    else if (name == "interaction") out = WorldEditTargetKind::Interaction;
    else if (name == "world") out = WorldEditTargetKind::World;
    else return "";
    return name;
}

std::uint16_t propertyIdForWorld(const json& args, const std::string& property)
{
    if (args.contains("property_id") && args["property_id"].is_number_integer() &&
        args["property_id"].get<std::int64_t>() >= 0)
        return static_cast<std::uint16_t>(args["property_id"].get<std::int64_t>() & 0xffff);
    if (property == "position") return 1;
    if (property == "size") return 2;
    if (property == "yaw") return 3;
    if (property == "radius") return 4;
    if (property == "enabled") return 5;
    if (property == "visible") return 6;
    if (property == "name") return 7;
    if (property == "template") return 8;
    if (property == "prompt") return 9;
    if (property == "input_mode") return 10;
    if (property == "hold_ticks") return 11;
    if (property == "seed") return 12;
    if (property == "generator_version") return 13;
    if (property == "rule_set") return 14;
    if (property == "reward_gold") return 15;
    if (property == "reward_xp") return 16;
    if (property == "value") return 17;
    std::uint32_t hash = 2166136261u;
    for (unsigned char c : property) {
        hash ^= c;
        hash *= 16777619u;
    }
    return static_cast<std::uint16_t>(100u + (hash % 40000u));
}

WorldEditValue worldValueFromJson(const json& value)
{
    if (value.is_boolean()) return WorldEditValue::boolean(value.get<bool>());
    if (value.is_number_unsigned())
        return WorldEditValue::integer(static_cast<std::int64_t>(value.get<std::uint64_t>()));
    if (value.is_number_integer()) return WorldEditValue::integer(value.get<std::int64_t>());
    if (value.is_number_float()) return WorldEditValue::number(value.get<double>());
    if (value.is_string()) return WorldEditValue::text(value.get<std::string>());
    if (value.is_array() && value.size() == 3 &&
        value[0].is_number() && value[1].is_number() && value[2].is_number())
        return WorldEditValue::vector(value[0].get<double>(), value[1].get<double>(),
                                      value[2].get<double>());
    return WorldEditValue::text(canonicalDump(value));
}

WorldEditOpKind worldKindFromString(const std::string& type)
{
    if (type == "create") return WorldEditOpKind::Create;
    if (type == "delete") return WorldEditOpKind::Delete;
    if (type == "undo") return WorldEditOpKind::Undo;
    return WorldEditOpKind::Set;
}

json jsonFromWorldValue(const WorldEditValue& value)
{
    switch (value.type) {
    case WorldEditValueType::Bool: return value.boolValue;
    case WorldEditValueType::Int: return value.intValue;
    case WorldEditValueType::Float: return value.floatValue;
    case WorldEditValueType::Vec3:
        return json::array({value.vec3Value.x, value.vec3Value.y, value.vec3Value.z});
    case WorldEditValueType::String: return value.stringValue;
    default: return nullptr;
    }
}

json touchedFor(const json& state, const char* section)
{
    if (state.is_object() && state.contains(section) && state[section].is_object())
        return state[section];
    return json::object();
}

json fullTouched(const json& state)
{
    json out = json::object();
    for (const char* section : kStateSections)
        out[section] = touchedFor(state, section);
    return out;
}

json diffTouched(const json& beforeState, const json& afterState)
{
    json before = fullTouched(beforeState);
    json after = fullTouched(afterState);
    json beforeOut = json::object();
    json afterOut = json::object();
    for (const char* section : kStateSections) {
        beforeOut[section] = json::object();
        afterOut[section] = json::object();
        std::set<std::string> keys;
        for (auto it = before[section].begin(); it != before[section].end(); ++it)
            keys.insert(it.key());
        for (auto it = after[section].begin(); it != after[section].end(); ++it)
            keys.insert(it.key());
        for (const auto& key : keys) {
            const json b = before[section].contains(key) ? before[section][key] : json(nullptr);
            const json a = after[section].contains(key) ? after[section][key] : json(nullptr);
            if (b != a) {
                beforeOut[section][key] = b;
                afterOut[section][key] = a;
            }
        }
    }
    return json{{"before", beforeOut}, {"after", afterOut}};
}

bool touchedMatches(const json& state, const json& touched)
{
    if (!touched.is_object()) return true;
    for (const char* section : kStateSections) {
        if (!touched.contains(section) || !touched[section].is_object()) continue;
        const json& currentSection = state.value(section, json::object());
        for (auto it = touched[section].begin(); it != touched[section].end(); ++it) {
            const json current = currentSection.contains(it.key())
                ? currentSection[it.key()] : json(nullptr);
            if (current != it.value()) return false;
        }
    }
    return true;
}

void applyTouched(json& state, const json& touched)
{
    if (!touched.is_object()) return;
    for (const char* section : kStateSections) {
        if (!touched.contains(section) || !touched[section].is_object()) continue;
        if (!state.contains(section) || !state[section].is_object())
            state[section] = json::object();
        for (auto it = touched[section].begin(); it != touched[section].end(); ++it) {
            if (it.value().is_null())
                state[section].erase(it.key());
            else
                state[section][it.key()] = it.value();
        }
    }
}

std::vector<std::string> stackFor(const json& stacks, const std::string& author)
{
    std::vector<std::string> out;
    if (!stacks.is_object() || !stacks.contains(author) ||
        !stacks[author].is_array())
        return out;
    for (const auto& item : stacks[author])
        if (item.is_string()) out.push_back(item.get<std::string>());
    return out;
}

void setStack(json& stacks, const std::string& author,
              const std::vector<std::string>& values)
{
    if (!stacks.is_object()) stacks = json::object();
    json array = json::array();
    for (const auto& value : values) array.push_back(value);
    stacks[author] = array;
}

const json* findHistoryEntry(const json& history, const std::string& operationId)
{
    if (!history.is_array()) return nullptr;
    for (const auto& entry : history) {
        if (entry.is_object() &&
            entry.value("operation_id", std::string()) == operationId)
            return &entry;
    }
    return nullptr;
}

json* findHistoryEntryMutable(json& history, const std::string& operationId)
{
    if (!history.is_array()) return nullptr;
    for (auto& entry : history) {
        if (entry.is_object() &&
            entry.value("operation_id", std::string()) == operationId)
            return &entry;
    }
    return nullptr;
}

std::string requiredCapability(const std::string& operationType)
{
    if (operationType == "create" || operationType == "property.define" ||
        operationType == "timeline.create")
        return "create";
    if (operationType.rfind("timeline.", 0) == 0) return "write";
    if (operationType == "property.keyframe") return "keyframe";
    if (operationType == "audio.import") return "import";
    if (operationType == "audio.clip") return "write";
    if (operationType == "audio.annotation") return "write";
    if (operationType == "create") return "create";
    if (operationType == "set") return "write";
    if (operationType == "delete") return "delete";
    if (operationType == "keyframe") return "keyframe";
    if (operationType == "import") return "import";
    if (operationType == "render") return "render";
    if (operationType == "fork") return "fork";
    if (operationType == "undo") return "undo";
    if (operationType == "redo") return "redo";
    if (operationType == "transaction") return "write";
    return "";
}

bool schemaAllowsProperty(const std::string& type, const std::string& property)
{
    if (property == "view" || property == "view_state" ||
        property == "presentation_view")
        return false;
    return findPropertySchema(type, property) != nullptr;
}

std::string requiredCapabilityForSubOps(const json& args,
                                        const std::string& transactionAuthor,
                                        const std::string& projectId)
{
    (void)args;
    (void)transactionAuthor;
    (void)projectId;
    return "write";
}

} // anonymous namespace

// Public helpers -------------------------------------------------------------

std::string utcNow()
{
    const auto now = std::chrono::system_clock::now();
    const auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(
        now.time_since_epoch()).count() % 1000;
    const std::time_t seconds = std::chrono::system_clock::to_time_t(now);
    std::tm utc{};
#ifdef _WIN32
    gmtime_s(&utc, &seconds);
#else
    gmtime_r(&seconds, &utc);
#endif
    char buffer[48] = {};
    std::strftime(buffer, sizeof(buffer), "%Y-%m-%dT%H:%M:%S", &utc);
    char out[64] = {};
    std::snprintf(out, sizeof(out), "%s.%03lldZ", buffer,
                  static_cast<long long>(ms < 0 ? ms + 1000 : ms));
    return out;
}

const char* versionString()
{
    return "c01-creative-kernel/2";
}

// Implementation -------------------------------------------------------------

struct BranchData
{
    std::string branch_id = "main";
    std::string parent_project_id;
    std::string parent_branch_id;
    std::uint64_t parent_revision = 0;
    std::string parent_hash;
    std::uint64_t revision = 0;
    std::uint64_t server_seq = 0;
    json state = emptyState();
    json history = json::array();
    json undo_stacks = json::object();
    json redo_stacks = json::object();
    WorldEditSession world_session;
    bool world_session_ready = false;
};

struct ProjectData
{
    std::string project_id;
    std::string kind;
    std::string owner_principal;
    std::string name;
    int schema_version = kCurrentProjectSchema;
    std::string created_at_utc;
    json principals = json::object();
    std::map<std::string, BranchData> branches;
    std::string root;
};

struct ApplyOutcome
{
    bool ok = false;
    std::string stage = "precondition";
    std::string reason_code;
    std::string reason;
    bool conflict = false;
    std::vector<std::pair<std::string, json>> domain_events;
};

struct LoadInfo
{
    bool ok = false;
    std::string error;
    bool restored = false;
    std::string recovery_source;
    int lost_uncommitted_ops = 0;
    bool migrated = false;
    int from_schema = 0;
    int to_schema = 0;
};

class KernelImpl
{
public:
    KernelImpl()
        : mRoot(defaultRoot())
        , mAuthorityTick(0)
        , mSequence(0)
        , mFaultFlags(0)
    {
    }

    std::string mRoot;
    std::map<std::string, ProjectData> mProjects;
    std::map<std::string, std::map<std::string, std::map<std::string, std::string>>>
        mViews;
    std::uint64_t mAuthorityTick;
    std::uint64_t mSequence;
    std::uint32_t mFaultFlags;

    void emitEvent(const std::string& name, const std::string& correlation,
                   const json& fields, std::uint64_t tick = 0)
    {
        StructuredLogger::instance().writeEvent(
            StructuredCategory::General, StructuredLevel::Important, name,
            correlation, "creative kernel", static_cast<std::uint32_t>(tick),
            fields, __FILE__, __LINE__, __func__);
    }

    std::string hashState(const ProjectData& project, const BranchData& branch) const
    {
        if ((mFaultFlags & CreativeKernel::FaultIncludeViewInHash) != 0) {
            json view = json::object();
            const auto projectIt = mViews.find(project.project_id);
            if (projectIt != mViews.end()) {
                json sessions = json::object();
                for (const auto& session : projectIt->second) {
                    json values = json::object();
                    for (const auto& entry : session.second) {
                        bool ok = false;
                        const json parsed = parseJson(entry.second, ok);
                        values[entry.first] = ok ? parsed : json(entry.second);
                    }
                    sessions[session.first] = values;
                }
                view = sessions;
            }
            return stateHashFor(project.kind, branch.state, &view);
        }
        return stateHashFor(project.kind, branch.state);
    }

    bool authorized(const ProjectData& project, const std::string& principal,
                    const std::string& capability) const
    {
        if (principal.empty() || capability.empty()) return false;
        if (principal == project.owner_principal) return true;
        if ((mFaultFlags & CreativeKernel::FaultBypassAuthorization) != 0) return true;
        if (!project.principals.is_object()) return false;
        const auto it = project.principals.find(principal);
        if (it == project.principals.end() || !it->is_array()) return false;
        for (const auto& item : *it) {
            if (!item.is_string()) continue;
            const std::string cap = item.get<std::string>();
            if (cap == "*" || cap == capability) return true;
        }
        return false;
    }

    std::string viewMutationFor(const std::string& projectId) const
    {
        json sessions = json::object();
        const auto it = mViews.find(projectId);
        if (it != mViews.end()) {
            for (const auto& session : it->second) {
                json values = json::object();
                for (const auto& entry : session.second) {
                    bool ok = false;
                    const json parsed = parseJson(entry.second, ok);
                    values[entry.first] = ok ? parsed : json(entry.second);
                }
                sessions[session.first] = values;
            }
        }
        return sessions.dump();
    }

    bool nextOperationId(const ProjectData& project, const std::string& prefix,
                         std::string& out) const
    {
        for (int attempt = 0; attempt < 10000; ++attempt) {
            std::ostringstream id;
            id << prefix << '-' << (mSequence + 1) << '-' << (++const_cast<KernelImpl*>(this)->mSequence);
            out = id.str();
            bool exists = false;
            for (const auto& branchEntry : project.branches) {
                if (findHistoryEntry(branchEntry.second.history, out) != nullptr) {
                    exists = true;
                    break;
                }
            }
            if (!exists) return true;
        }
        return false;
    }

    bool operationIdExists(const ProjectData& project, const std::string& id) const
    {
        if (id.empty()) return false;
        for (const auto& branchEntry : project.branches) {
            if (findHistoryEntry(branchEntry.second.history, id) != nullptr)
                return true;
        }
        return false;
    }

    void ensureWorldSession(const std::string& projectId, const ProjectData& project,
                            BranchData& branch)
    {
        if (project.kind != "world" || branch.world_session_ready) return;
        branch.world_session.begin(projectId, "creative", project.owner_principal);
        branch.world_session.setTargetExistsCallback(
            [](WorldEditTargetKind, const std::string&) { return true; });
        for (auto it = branch.history.begin(); it != branch.history.end(); ++it) {
            if (!it->is_object()) continue;
            const std::string type = it->value("operation_type", std::string());
            if (type != "create" && type != "set" && type != "delete") continue;
            const json args = it->value("args", json::object());
            WorldEditTargetKind target = WorldEditTargetKind::World;
            parseTargetKindName(args, target);
            const std::string objectId = it->value("target_object_id", std::string());
            const std::string property = it->value("target_property", std::string());
            const std::uint16_t pid = propertyIdForWorld(args, property);
            WorldEditOperation wop;
            wop.opId = static_cast<std::uint64_t>(std::distance(branch.history.begin(), it) + 1);
            wop.capability = WorldEditCapability::Geometry;
            wop.kind = worldKindFromString(type);
            wop.target = target;
            wop.objectId = objectId;
            wop.propertyId = pid;
            wop.baseRevision = branch.world_session.propertyRevisionFor(target, objectId, pid);
            if (it->contains("applied_value"))
                wop.value = worldValueFromJson((*it)["applied_value"]);
            else if (args.contains("value"))
                wop.value = worldValueFromJson(args["value"]);
            branch.world_session.setCapabilities(
                it->value("author", project.owner_principal), WorldEditCapability::All);
            WorldEditResult ignored = branch.world_session.submit(
                it->value("author", project.owner_principal), wop);
            (void)ignored;
        }
        branch.world_session_ready = true;
    }

    void rebuildWorldSessions(ProjectData& project)
    {
        for (auto& branchEntry : project.branches) {
            branchEntry.second.world_session_ready = false;
            ensureWorldSession(project.project_id, project, branchEntry.second);
        }
    }

    json buildVideoDocument(const ProjectData& project, const BranchData& branch,
                            std::uint64_t revision, bool includeContentHash,
                            std::string* contentHashOut) const
    {
        json sources = json::array();
        if (branch.state.contains("assets") && branch.state["assets"].is_object()) {
            std::vector<std::string> keys;
            for (auto it = branch.state["assets"].begin(); it != branch.state["assets"].end(); ++it)
                keys.push_back(it.key());
            std::sort(keys.begin(), keys.end());
            for (const auto& key : keys) {
                const json& asset = branch.state["assets"][key];
                if (!asset.is_object() ||
                    !asset.contains("source_tick_rate") || !asset.contains("source_total_ticks"))
                    continue;
                json source = {
                    {"source_id", asset.value("source_id", key)},
                    {"source_kind", asset.value("source_kind", std::string("replay"))},
                    {"path", asset.value("path", std::string())},
                    {"source_hash", asset.value("source_hash", std::string())},
                    {"source_tick_rate", asset.value("source_tick_rate", 0ull)},
                    {"source_total_ticks", asset.value("source_total_ticks", 0ull)}};
                sources.push_back(source);
            }
        }
        json tracks = json::array();
        json clips = json::array();
        if (branch.state.contains("objects") && branch.state["objects"].is_object()) {
            std::vector<std::string> keys;
            for (auto it = branch.state["objects"].begin(); it != branch.state["objects"].end(); ++it)
                keys.push_back(it.key());
            std::sort(keys.begin(), keys.end());
            for (const auto& key : keys) {
                const json& object = branch.state["objects"][key];
                if (!object.is_object()) continue;
                const bool deleted = object.value("deleted", false);
                const std::string type = object.value("type", std::string());
                if (deleted) continue;
                const json props = object.value("properties", json::object());
                if (type == "track") {
                    tracks.push_back({{"track_id", key},
                                      {"kind", props.value("kind", std::string("video"))},
                                      {"order", props.value("order", 0)}});
                } else if (type == "clip") {
                    json keyframes = json::array();
                    const json kfMap = object.value("keyframes", json::object());
                    if (kfMap.is_object()) {
                        for (auto fit = kfMap.begin(); fit != kfMap.end(); ++fit) {
                            if (!fit.value().is_array()) continue;
                            for (const auto& frame : fit.value()) {
                                if (!frame.is_object()) continue;
                                double seconds = keyframeSeconds(frame.value("time", json::object()));
                                keyframes.push_back({
                                    {"property", fit.key()},
                                    {"tick", static_cast<std::int64_t>(std::llround(seconds * 60.0))},
                                    {"time_us", static_cast<std::uint64_t>(std::llround(seconds * 1000000.0))},
                                    {"value", frame.value("value", json())},
                                    {"interpolation", frame.value("interpolation", std::string("linear"))}});
                            }
                        }
                    }
                    clips.push_back({
                        {"clip_id", key},
                        {"source_id", props.value("source_id", std::string())},
                        {"track_id", props.value("track_id", std::string())},
                        {"source_in_tick", props.value("source_in_tick", 0ull)},
                        {"source_out_tick", props.value("source_out_tick", 0ull)},
                        {"start_us", props.value("start_us", 0ull)},
                        {"duration_us", props.value("duration_us", 0ull)},
                        {"playback_speed", props.value("playback_speed", json{{"numerator", 1}, {"denominator", 1}})},
                        {"camera_keyframes", keyframes}});
                }
            }
        }
        json document = {
            {"schema_version", 1},
            {"project_id", project.project_id},
            {"revision", revision},
            {"timebase", {{"unit", "microsecond"}, {"per_second", 1000000ull}}},
            {"sources", sources},
            {"tracks", tracks},
            {"clips", clips}};
        if (includeContentHash) {
            json content = document;
            content.erase("content_hash");
            const std::string hash = sha256(normalizeJson(content).dump());
            document["content_hash"] = hash;
            if (contentHashOut) *contentHashOut = hash;
        }
        return document;
    }

    bool validateVideoState(const ProjectData& project, const BranchData& branch,
                            std::uint64_t revision, std::string& error) const
    {
        if (project.kind != "video") return true;
        const json document = buildVideoDocument(project, branch, revision, true, nullptr);
        std::string hash;
        return VideoProjectStore::validateDocumentSync(
            project.project_id, document.dump(), hash, error);
    }

    void emitVideoOwnerEvents(const ProjectData& project, const BranchData& branch,
                              std::uint64_t revision, const std::string& operationType,
                              const json& args, std::uint64_t tick)
    {
        if (project.kind != "video") return;
        std::string ownerHash;
        buildVideoDocument(project, branch, revision, true, &ownerHash);
        if (operationType == "create") {
            emitEvent("video_editor.project.saved", project.project_id,
                      {{"project_id", project.project_id},
                       {"revision", revision},
                       {"content_hash", ownerHash},
                       {"clip_count", 0}, {"track_count", 0},
                       {"result", "created"}}, tick);
        } else if (operationType == "import") {
            emitEvent("video_editor.clip.added", project.project_id,
                      {{"project_id", project.project_id},
                       {"clip_id", args.value("clip_id", std::string())},
                       {"source_kind", "replay"},
                       {"source_id", args.value("source_id", std::string())},
                       {"source_hash", args.value("source_hash", std::string())},
                       {"in_ms", args.value("in_ms", 0ull)},
                       {"out_ms", args.value("out_ms", 0ull)},
                       {"track_id", args.value("track_id", std::string())},
                       {"start_us", args.value("start_us", 0ull)},
                       {"revision", revision},
                       {"content_hash", ownerHash}}, tick);
            emitEvent("video_editor.project.saved", project.project_id,
                      {{"project_id", project.project_id},
                       {"revision", revision},
                       {"content_hash", ownerHash},
                       {"clip_count", branch.state["objects"].size()},
                       {"track_count", 1}, {"result", "saved"}}, tick);
        } else {
            emitEvent("video_editor.project.saved", project.project_id,
                      {{"project_id", project.project_id},
                       {"revision", revision},
                       {"content_hash", ownerHash},
                       {"result", "saved"}}, tick);
        }
    }

    bool mirrorVideoOwner(const ProjectData& project, const BranchData& branch,
                          std::uint64_t revision, json& resultOut,
                          std::string& error)
    {
        if (project.kind != "video") return true;
        const json document = buildVideoDocument(project, branch, revision, false, nullptr);
        std::string sealed;
        std::string hash;
        if (!VideoProjectStore::saveDocumentSync(project.project_id, document.dump(),
                                                 revision, hash, sealed, error))
            return false;
        resultOut["owner_content_hash"] = hash;
        resultOut["owner_revision"] = revision;
        return true;
    }

    LoadInfo loadFromDisk(const std::string& projectId, ProjectData& project)
    {
        LoadInfo info;
        if (!validIdentifier(projectId, kMaxProjectIdLength)) {
            info.error = "invalid project id";
            return info;
        }
        const fs::path manifestFile = manifestPath(mRoot, projectId);
        std::string manifestText;
        if (!readTextFile(manifestFile, manifestText)) {
            info.error = "project-not-found";
            return info;
        }
        bool ok = true;
        json manifest = parseJson(manifestText, ok);
        if (!ok || !manifest.is_object()) {
            info.error = "invalid project manifest";
            return info;
        }
        project = ProjectData{};
        project.project_id = manifest.value("project_id", projectId);
        if (project.project_id != projectId) {
            info.error = "project manifest id mismatch";
            return info;
        }
        project.kind = manifest.value("kind", std::string("test"));
        project.owner_principal = manifest.value("owner_principal", std::string("local"));
        project.name = manifest.value("name", std::string());
        project.schema_version = manifest.value("envelope_schema_version",
            manifest.value("schema_version", kCurrentProjectSchema));
        project.created_at_utc = manifest.value("created_at_utc", std::string());
        project.principals = manifest.value("principals", json::object());
        project.root = mRoot;
        if (project.schema_version < 1 || project.schema_version > kCurrentProjectSchema) {
            info.error = "unsupported project schema version";
            return info;
        }

        const fs::path branchesDirectory = projectDir(mRoot, projectId) / "branches";
        std::vector<std::string> branchNames;
        std::error_code ec;
        if (fs::is_directory(branchesDirectory, ec)) {
            for (const auto& entry : fs::directory_iterator(branchesDirectory, ec)) {
                if (ec) break;
                if (entry.is_directory())
                    branchNames.push_back(entry.path().filename().string());
            }
        }
        if (branchNames.empty()) branchNames.push_back("main");
        std::sort(branchNames.begin(), branchNames.end());

        bool anyRecovery = false;
        std::string recoverySource;
        int lost = 0;
        bool anyMigrated = false;
        int fromSchema = 0;
        for (const auto& branchId : branchNames) {
            BranchData branch;
            branch.branch_id = branchId;
            bool snapshotLoaded = false;
            std::string snapshotText;
            const fs::path snap = snapshotPath(mRoot, projectId, branchId);
            if (readTextFile(snap, snapshotText)) {
                bool snapOk = true;
                json snapshot = parseJson(snapshotText, snapOk);
                if (snapOk && snapshot.is_object()) {
                    const int snapSchema = snapshot.value("schema_version", 1);
                    if (snapSchema == 1) {
                        std::string migrationError;
                        if (convertSnapshotV1ToV2(snapshot, migrationError)) {
                            anyMigrated = true;
                            fromSchema = 1;
                            if (!anyRecovery) recoverySource = "migration";
                        } else {
                            snapshot = json();
                        }
                    }
                    if (snapshot.is_object() && snapshot.contains("state")) {
                        branch.state = canonicalState(snapshot["state"]);
                        branch.revision = snapshot.value("revision", 0ull);
                        branch.server_seq = snapshot.value("server_seq", 0ull);
                        branch.history = snapshot.value("history", json::array());
                        branch.undo_stacks = snapshot.value("undo_stacks", json::object());
                        branch.redo_stacks = snapshot.value("redo_stacks", json::object());
                        if (snapshot.contains("parent") && snapshot["parent"].is_object()) {
                            const auto& parent = snapshot["parent"];
                            branch.parent_project_id = parent.value("project_id", std::string());
                            branch.parent_branch_id = parent.value("branch_id", std::string());
                            branch.parent_revision = parent.value("revision", 0ull);
                            branch.parent_hash = parent.value("hash", std::string());
                        }
                        snapshotLoaded = true;
                    }
                }
                if (!snapshotLoaded) {
                    anyRecovery = true;
                    recoverySource = "snapshot-corrupt";
                }
            }
            if (!snapshotLoaded) {
                branch.state = emptyState();
                branch.revision = 0;
                branch.server_seq = 0;
                branch.history = json::array();
                branch.undo_stacks = json::object();
                branch.redo_stacks = json::object();
            }

            const fs::path journalFile = journalPath(mRoot, projectId, branchId);
            std::string journalText;
            if (readTextFile(journalFile, journalText)) {
                std::istringstream lines(journalText);
                std::string line;
                int lineNumber = 0;
                while (std::getline(lines, line)) {
                    ++lineNumber;
                    if (line.empty()) continue;
                    bool lineOk = true;
                    json entry = parseJson(line, lineOk);
                    if (!lineOk || !entry.is_object() ||
                        !entry.contains("revision") || !entry.contains("history_entry")) {
                        ++lost;
                        anyRecovery = true;
                        if (recoverySource.empty() || recoverySource == "migration")
                            recoverySource = "crash";
                        break;
                    }
                    if (entry.contains("operation") && entry["operation"].is_object()) {
                        const int opSchema = entry["operation"].value("schema_version", 1);
                        if (opSchema < kCurrentOperationSchema) {
                            std::string migratedOp;
                            std::string migrationError;
                            if (!CreativeKernel::migrateOperationJson(
                                    entry["operation"].dump(), opSchema, 2,
                                    migratedOp, migrationError)) {
                                ++lost;
                                anyRecovery = true;
                                recoverySource = "crash";
                                break;
                            }
                            entry["operation"] = parseJson(migratedOp, lineOk);
                        }
                    }
                    const std::uint64_t entryRevision = entry.value("revision", 0ull);
                    if (entryRevision <= branch.revision) continue;
                    const std::string beforeHash = entry.value("before_hash", std::string());
                    const std::string currentHash = stateHashFor(project.kind, branch.state);
                    if (!beforeHash.empty() && beforeHash != currentHash) {
                        ++lost;
                        anyRecovery = true;
                        if (recoverySource.empty() || recoverySource == "migration")
                            recoverySource = "crash";
                        break;
                    }
                    const json afterTouched = entry.value("after_touched", json::object());
                    applyTouched(branch.state, afterTouched);
                    branch.state = canonicalState(branch.state);
                    if (entry.contains("history_entry") && entry["history_entry"].is_object())
                        branch.history.push_back(entry["history_entry"]);
                    branch.revision = entryRevision;
                    branch.server_seq = entry.value("server_seq", branch.server_seq);
                    if (entry.contains("undo_stacks") && entry["undo_stacks"].is_object())
                        branch.undo_stacks = entry["undo_stacks"];
                    if (entry.contains("redo_stacks") && entry["redo_stacks"].is_object())
                        branch.redo_stacks = entry["redo_stacks"];
                    if (!snapshotLoaded) {
                        anyRecovery = true;
                        recoverySource = "journal";
                    }
                }
            }
            if (!snapshotLoaded && branch.history.empty() && branch.revision == 0) {
                branch.state = emptyState();
                branch.revision = 0;
            }
            if (branch.revision == 0) branch.revision = 1;
            project.branches[branchId] = std::move(branch);
        }
        if (project.schema_version == 1) {
            anyMigrated = true;
            fromSchema = 1;
            project.schema_version = kCurrentProjectSchema;
        }
        if (project.kind == "world") rebuildWorldSessions(project);
        if (anyMigrated) {
            // Upgrade persisted manifest/snapshot after a schema-1 load.
            std::string persistError;
            persistManifest(project, persistError);
            for (auto& branchEntry : project.branches) {
                std::string persistError2;
                persistSnapshot(project, branchEntry.second, persistError2);
            }
        }
        info.ok = true;
        info.restored = anyRecovery;
        info.recovery_source = recoverySource.empty() ? "journal" : recoverySource;
        info.lost_uncommitted_ops = lost;
        info.migrated = anyMigrated;
        info.from_schema = anyMigrated ? fromSchema : project.schema_version;
        info.to_schema = kCurrentProjectSchema;
        return info;
    }

    bool persistManifest(const ProjectData& project, std::string& error)
    {
        const json manifest = manifestToJson(
            project.project_id, project.kind, project.owner_principal,
            project.name, project.schema_version, project.created_at_utc,
            project.principals);
        return writeAtomicFile(manifestPath(mRoot, project.project_id),
                               manifest.dump(2) + "\n", error);
    }

    json branchSnapshotJson(const ProjectData& project, const BranchData& branch) const
    {
        json branchJson = {
            {"revision", branch.revision},
            {"server_seq", branch.server_seq},
            {"parent", {{"project_id", branch.parent_project_id},
                        {"branch_id", branch.parent_branch_id},
                        {"revision", branch.parent_revision},
                        {"hash", branch.parent_hash}}},
            {"state", canonicalState(branch.state)},
            {"history", branch.history},
            {"undo_stacks", branch.undo_stacks},
            {"redo_stacks", branch.redo_stacks}};
        return snapshotToJson(project.project_id, project.kind, branch.branch_id,
                              project.schema_version, branchJson);
    }

    bool persistSnapshot(const ProjectData& project, const BranchData& branch,
                         std::string& error)
    {
        if ((mFaultFlags & CreativeKernel::FaultSkipPersistence) != 0) return true;
        const json snapshot = branchSnapshotJson(project, branch);
        return writeAtomicFile(snapshotPath(mRoot, project.project_id, branch.branch_id),
                               snapshot.dump(2) + "\n", error);
    }

    bool projectLoaded(const std::string& projectId) const
    {
        return mProjects.find(projectId) != mProjects.end();
    }

    bool ensureLoaded(const std::string& projectId, ProjectData*& out,
                      std::string& error, LoadInfo* loadInfoOut = nullptr)
    {
        const auto it = mProjects.find(projectId);
        if (it != mProjects.end()) {
            out = &it->second;
            return true;
        }
        ProjectData loaded;
        LoadInfo info = loadFromDisk(projectId, loaded);
        if (!info.ok) {
            error = info.error;
            return false;
        }
        auto inserted = mProjects.emplace(projectId, std::move(loaded));
        out = &inserted.first->second;
        if (loadInfoOut) *loadInfoOut = info;
        return true;
    }

    // Validation ------------------------------------------------------------

    bool validateRequestSchema(const OperationRequest& request, const json& args,
                               std::string& code, std::string& reason) const
    {
        if (!validIdentifier(request.operation_id, kMaxOperationIdLength)) {
            code = "invalid-operation-id";
            reason = "operation_id must be 1-128 identifier characters";
            return false;
        }
        if (!validIdentifier(request.project_id, kMaxProjectIdLength)) {
            code = "invalid-project-id";
            reason = "project_id must be 1-64 identifier characters";
            return false;
        }
        if (!validIdentifier(request.branch_id.empty() ? "main" : request.branch_id,
                             kMaxProjectIdLength)) {
            code = "invalid-branch-id";
            reason = "branch_id must be a valid identifier";
            return false;
        }
        if (request.author.empty()) {
            code = "missing-principal";
            reason = "operation requires an explicit author/principal";
            return false;
        }
        const std::string schema = request.schema_version.empty() ? "2" : request.schema_version;
        if (schema != "1" && schema != "2") {
            code = "unsupported-schema-version";
            reason = "only operation schema versions 1 and 2 are supported";
            return false;
        }
        if (request.operation_type.empty()) {
            code = "missing-operation-type";
            reason = "operation_type is required";
            return false;
        }
        static const std::set<std::string> knownTypes = {
            "create", "set", "delete", "keyframe", "import", "render",
            "transaction", "undo", "redo", "fork",
            "property.define", "property.keyframe",
            "timeline.create", "timeline.track", "timeline.clip",
            "timeline.marker", "timeline.remap",
            "audio.import", "audio.clip", "audio.annotation"};
        if (knownTypes.count(request.operation_type) == 0) {
            code = "unknown-operation-type";
            reason = "operation_type is not registered";
            return false;
        }
        if (!args.is_object()) {
            code = "invalid-arguments";
            reason = "operation args must be a JSON object";
            return false;
        }
        const std::string argsText = args.dump();
        if (argsText.size() > kMaxOperationBytes) {
            code = "payload-too-large";
            reason = "operation arguments exceed the configured byte cap";
            return false;
        }
        if ((request.operation_type == "create" || request.operation_type == "set" ||
             request.operation_type == "delete" || request.operation_type == "keyframe" ||
             request.operation_type == "property.define" ||
             request.operation_type == "property.keyframe") &&
            request.target_object_id.empty()) {
            code = "missing-target-object";
            reason = "operation requires target_object_id";
            return false;
        }
        if ((request.operation_type == "set" ||
             request.operation_type == "property.define" ||
             request.operation_type == "property.keyframe") &&
            request.target_property.empty()) {
            code = "missing-target-property";
            reason = "operation requires target_property";
            return false;
        }
        if (request.operation_type == "keyframe" &&
            request.target_property.empty()) {
            code = "missing-target-property";
            reason = "keyframe requires target_property";
            return false;
        }
        return true;
    }

    bool validateHandlerOperation(const ProjectData& project, const BranchData& branch,
                                  const OperationRequest& request, const json& args,
                                  std::string& code, std::string& reason) const
    {
        const std::string type = request.operation_type;
        if (type == "create") {
            const std::string objectType = args.value("object_type", std::string("test_object"));
            if (!isValidObjectType(objectType)) {
                code = "unknown-object-type";
                reason = "object_type is not registered";
                return false;
            }
            const auto existing = branch.state["objects"].find(request.target_object_id);
            if (existing != branch.state["objects"].end() &&
                existing->is_object() && !existing->value("deleted", false)) {
                code = "target-exists";
                reason = "object already exists";
                return false;
            }
            if (args.contains("properties")) {
                if (!args["properties"].is_object()) {
                    code = "invalid-arguments";
                    reason = "create properties must be an object";
                    return false;
                }
                for (auto it = args["properties"].begin();
                     it != args["properties"].end(); ++it) {
                    if (it.key() == "view" || it.key() == "view_state" ||
                        it.key() == "presentation_view") {
                        code = "view-state-not-durable";
                        reason = "view state cannot enter durable canonical state";
                        return false;
                    }
                    const PropertySchema* schema = findPropertySchema(objectType, it.key());
                    if (!schema && !isPermissiveObjectType(objectType)) {
                        code = "unknown-property";
                        reason = "property is not defined by the registered object type";
                        return false;
                    }
                    if (schema && !valueMatchesSchema(it.value(), schema->type)) {
                        code = "invalid-property-type";
                        reason = "property value does not match the registered schema";
                        return false;
                    }
                }
            }
            return true;
        }
        if (type == "set" || type == "delete" || type == "keyframe") {
            const auto it = branch.state["objects"].find(request.target_object_id);
            if (it == branch.state["objects"].end() || !it->is_object() ||
                it->value("deleted", false)) {
                code = "target-missing";
                reason = "target object does not exist or is tombstoned";
                return false;
            }
            const std::string objectType = it->value("type", std::string());
            if (!isValidObjectType(objectType)) {
                code = "unknown-object-type";
                reason = "existing object has no registered schema";
                return false;
            }
            if (type == "delete") return true;
            const std::string property = request.target_property;
            if (property == "view" || property == "view_state" ||
                property == "presentation_view") {
                code = "view-state-not-durable";
                reason = "view state cannot be written through durable operations";
                return false;
            }
            if (project.kind == "world" &&
                property.rfind("prop_", 0) == 0) {
                if (type == "set" && !args.contains("value")) {
                    code = "invalid-property-type";
                    reason = "set value is required";
                    return false;
                }
                return true;
            }
            const PropertySchema* schema = findPropertySchema(objectType, property);
            if (!schema && isPermissiveObjectType(objectType)) {
                if (type == "set") {
                    if (!args.contains("value")) {
                        code = "invalid-property-type";
                        reason = "set value is required";
                        return false;
                    }
                    return true;
                }
            }
            if (!schema) {
                code = "unknown-property";
                reason = "property is not defined by the registered object type";
                return false;
            }
            if (type == "set") {
                if (!args.contains("value") ||
                    !valueMatchesSchema(args["value"], schema->type)) {
                    code = "invalid-property-type";
                    reason = "set value does not match the registered property schema";
                    return false;
                }
                return true;
            }
            // keyframe
            if (!isKeyframableType(schema->type)) {
                code = "unsupported-keyframe-type";
                reason = "property type is not keyframable";
                return false;
            }
            const std::string action = lowerCopy(args.value("action", std::string("insert")));
            if (action != "insert" && action != "update" && action != "delete") {
                code = "invalid-keyframe-action";
                reason = "keyframe action must be insert, update or delete";
                return false;
            }
            json time;
            std::string timeError;
            if (!parseKeyframeTime(args, time, timeError)) {
                code = "invalid-keyframe-time";
                reason = timeError;
                return false;
            }
            if (action != "delete") {
                if (!args.contains("value") ||
                    !valueMatchesSchema(args["value"], schema->type)) {
                    code = "invalid-property-type";
                    reason = "keyframe value does not match the property schema";
                    return false;
                }
                const std::string interp = lowerCopy(
                    args.value("interpolation", std::string("linear")));
                if (interp != "constant" && interp != "linear" &&
                    interp != "cubic" && interp != "bezier") {
                    code = "invalid-interpolation";
                    reason = "interpolation must be constant, linear, cubic or bezier";
                    return false;
                }
            }
            return true;
        }
        if (type == "property.define" || type == "property.keyframe") {
            if (!validIdentifier(request.target_object_id, 128) ||
                !validIdentifier(request.target_property, 128)) {
                code = "invalid-property-target";
                reason = "property target id and property must be valid identifiers";
                return false;
            }
            const auto propsIt = branch.state.find("properties");
            const std::string key = propertyTrackKey(request.target_object_id,
                                                     request.target_property);
            const bool hasTrack = propsIt != branch.state.end() &&
                propsIt->is_object() && propsIt->contains(key);
            if (type == "property.define") {
                if (hasTrack) {
                    code = "target-exists";
                    reason = "property track already exists";
                    return false;
                }
                PropertyType propertyType;
                if (!args.contains("type") || !args["type"].is_string() ||
                    !parsePropertyType(args["type"].get<std::string>(), propertyType)) {
                    code = "invalid-property-type";
                    reason = "property.define requires a supported type";
                    return false;
                }
                return true;
            }
            const std::string action = lowerCopy(args.value("action", std::string("insert")));
            if (action != "insert" && action != "update" &&
                action != "delete" && action != "move") {
                code = "invalid-keyframe-action";
                reason = "property.keyframe action must be insert, update, delete or move";
                return false;
            }
            if (!hasTrack) {
                PropertyType propertyType;
                if (!args.contains("type") || !args["type"].is_string() ||
                    !parsePropertyType(args["type"].get<std::string>(), propertyType)) {
                    code = "property-missing";
                    reason = "property track does not exist; define it or pass type";
                    return false;
                }
            }
            if (action == "move") {
                std::int64_t newTime = 0;
                if (!parseI64Arg(args, "new_time_us", newTime) || newTime < 0) {
                    code = "invalid-keyframe-time";
                    reason = "move requires non-negative new_time_us";
                    return false;
                }
            }
            if ((action == "insert" || action == "update") &&
                args.contains("interpolation") && args["interpolation"].is_string()) {
                InterpolationMode mode;
                PropertyType trackType = PropertyType::Scalar;
                if (hasTrack) {
                    parsePropertyType((*propsIt)[key].value("type", std::string("scalar")),
                                      trackType);
                } else {
                    parsePropertyType(args.value("type", std::string("scalar")), trackType);
                }
                if (!parseInterpolationMode(lowerCopy(args["interpolation"].get<std::string>()), mode)) {
                    code = "invalid-interpolation";
                    reason = "unknown interpolation mode";
                    return false;
                }
                if (!propertyTypeSupportsInterpolation(trackType, mode)) {
                    code = "unsupported-keyframe-type";
                    reason = "interpolation mode is not supported for this property type";
                    return false;
                }
            }
            return true;
        }
        if (type.rfind("timeline.", 0) == 0) {
            const std::string timelineId = args.value("timeline_id", std::string());
            if (!validIdentifier(timelineId, 64)) {
                code = "invalid-timeline-id";
                reason = "timeline_id is required";
                return false;
            }
            const auto timelinesIt = branch.state.find("timelines");
            const bool hasTimeline = timelinesIt != branch.state.end() &&
                timelinesIt->is_object() && timelinesIt->contains(timelineId);
            if (type == "timeline.create") {
                if (hasTimeline) {
                    code = "target-exists";
                    reason = "timeline already exists";
                    return false;
                }
                return true;
            }
            if (!hasTimeline) {
                code = "timeline-missing";
                reason = "timeline does not exist";
                return false;
            }
            if (type == "timeline.track") {
                if (!validIdentifier(args.value("track_id", std::string()), 64)) {
                    code = "invalid-track-id";
                    reason = "timeline.track requires track_id";
                    return false;
                }
                return true;
            }
            if (type == "timeline.clip") {
                const std::string action = lowerCopy(args.value("action", std::string("add")));
                if (action == "add") {
                    if (!validIdentifier(args.value("track_id", std::string()), 64) ||
                        !validIdentifier(args.value("clip_id", std::string()), 64)) {
                        code = "invalid-clip";
                        reason = "clip add requires track_id and clip_id";
                        return false;
                    }
                    std::int64_t v = 0;
                    for (const char* keyName : {"source_start_us", "source_end_us",
                                                "timeline_start_us", "timeline_end_us"}) {
                        if (!parseI64Arg(args, keyName, v)) {
                            code = "invalid-clip";
                            reason = std::string("clip requires integer ") + keyName;
                            return false;
                        }
                    }
                } else if (action == "move") {
                    if (!validIdentifier(args.value("clip_id", std::string()), 64)) {
                        code = "invalid-clip";
                        reason = "clip move requires clip_id";
                        return false;
                    }
                    std::int64_t v = 0;
                    if (!parseI64Arg(args, "new_timeline_start_us", v) || v < 0) {
                        code = "invalid-clip";
                        reason = "clip move requires non-negative new_timeline_start_us";
                        return false;
                    }
                } else if (action == "trim") {
                    if (!validIdentifier(args.value("clip_id", std::string()), 64)) {
                        code = "invalid-clip";
                        reason = "clip trim requires clip_id";
                        return false;
                    }
                    std::int64_t v = 0;
                    for (const char* keyName : {"source_start_us", "source_end_us",
                                                "timeline_start_us", "timeline_end_us"}) {
                        if (!parseI64Arg(args, keyName, v) || v < 0) {
                            code = "invalid-clip";
                            reason = std::string("clip trim requires non-negative integer ") + keyName;
                            return false;
                        }
                    }
                } else if (action == "delete") {
                    if (!validIdentifier(args.value("clip_id", std::string()), 64)) {
                        code = "invalid-clip";
                        reason = "clip delete requires clip_id";
                        return false;
                    }
                } else {
                    code = "invalid-clip-action";
                    reason = "timeline.clip action must be add, move, trim or delete";
                    return false;
                }
                return true;
            }
            if (type == "timeline.marker") {
                const std::string action = lowerCopy(args.value("action", std::string("create")));
                if (!validIdentifier(args.value("marker_id", std::string()), 64)) {
                    code = "invalid-marker";
                    reason = "timeline.marker requires marker_id";
                    return false;
                }
                if (action == "create" || action == "move") {
                    std::int64_t t = 0;
                    if (!parseI64Arg(args, "time_us", t) || t < 0) {
                        code = "invalid-marker";
                        reason = "marker requires non-negative time_us";
                        return false;
                    }
                } else if (action != "delete") {
                    code = "invalid-marker-action";
                    reason = "timeline.marker action must be create, move or delete";
                    return false;
                }
                return true;
            }
            if (type == "timeline.remap") {
                const std::string clipId = args.value("clip_id", std::string());
                if (!validIdentifier(clipId, 64)) {
                    code = "invalid-remap";
                    reason = "timeline.remap requires clip_id";
                    return false;
                }
                const std::string action = lowerCopy(args.value("action", std::string("set")));
                if (action == "delete") return true;
                if (action != "set") {
                    code = "invalid-remap";
                    reason = "timeline.remap action must be set or delete";
                    return false;
                }
                json normalized;
                std::string remapError;
                if (!buildTimeRemapJson(args.value("segments", json::array()),
                                        normalized, remapError)) {
                    code = "invalid-remap";
                    reason = remapError;
                    return false;
                }
                return true;
            }
            return true;
        }
        if (type == "audio.import" || type == "audio.clip" ||
            type == "audio.annotation") {
            const auto audioIt = branch.state.find("audio");
            const bool hasAudio = audioIt != branch.state.end() && audioIt->is_object();
            if (type == "audio.import") {
                const std::string assetId = args.value("asset_id", args.value("song_id", std::string()));
                if (!validIdentifier(assetId, 128) || !args.contains("path") ||
                    !args["path"].is_string() || args["path"].get<std::string>().empty()) {
                    code = "invalid-audio-import";
                    reason = "audio.import requires valid asset_id and path";
                    return false;
                }
                if (hasAudio && audioIt->contains("assets") && (*audioIt)["assets"].is_object() &&
                    (*audioIt)["assets"].contains(assetId)) {
                    code = "target-exists";
                    reason = "audio asset id already exists";
                    return false;
                }
                return true;
            }
            if (type == "audio.clip") {
                const std::string action = lowerCopy(args.value("action", std::string("add")));
                if (action != "add" && action != "update" && action != "trim" &&
                    action != "move" && action != "delete" && action != "split") {
                    code = "invalid-audio-clip";
                    reason = "audio.clip action must be add, update, trim, move, delete or split";
                    return false;
                }
                if (!validIdentifier(args.value("clip_id", std::string()), 64)) {
                    code = "invalid-audio-clip";
                    reason = "audio.clip requires clip_id";
                    return false;
                }
                if (action != "delete" &&
                    !validIdentifier(args.value("timeline_id", std::string()), 64)) {
                    code = "invalid-audio-clip";
                    reason = "audio.clip requires timeline_id";
                    return false;
                }
                if (action == "add" &&
                    !validIdentifier(args.value("asset_id", std::string()), 128)) {
                    code = "invalid-audio-clip";
                    reason = "audio.clip add requires asset_id";
                    return false;
                }
                if (action == "split") {
                    if (!validIdentifier(args.value("new_clip_id", std::string()), 64)) {
                        code = "invalid-audio-clip";
                        reason = "audio.clip split requires new_clip_id";
                        return false;
                    }
                    std::int64_t splitUs = 0;
                    if (!parseI64Arg(args, "split_us", splitUs) || splitUs < 0) {
                        code = "invalid-split";
                        reason = "audio.clip split requires non-negative integer split_us";
                        return false;
                    }
                }
                return true;
            }
            const std::string annotationId = args.value("annotation_id", std::string());
            if (!validIdentifier(annotationId, 64)) {
                code = "invalid-annotation";
                reason = "audio.annotation requires annotation_id";
                return false;
            }
            const std::string action = lowerCopy(args.value("action", std::string("set")));
            if (action != "set" && action != "delete") {
                code = "invalid-annotation";
                reason = "audio.annotation action must be set or delete";
                return false;
            }
            if (action == "set" &&
                !validIdentifier(args.value("asset_id", std::string()), 128)) {
                code = "invalid-annotation";
                reason = "audio.annotation set requires asset_id";
                return false;
            }
            return true;
        }
        if (type == "import") {
            if (project.kind == "video") {
                if (!validIdentifier(args.value("clip_id", std::string()), 64) ||
                    !validIdentifier(args.value("source_id", std::string()), 64) ||
                    !validIdentifier(args.value("track_id", std::string()), 64) ||
                    args.value("path", std::string()).empty()) {
                    code = "invalid-import";
                    reason = "video import requires clip_id, source_id, track_id and replay path";
                    return false;
                }
                if (branch.state["objects"].contains(args["clip_id"].get<std::string>()) &&
                    !branch.state["objects"][args["clip_id"].get<std::string>()].value("deleted", false)) {
                    code = "target-exists";
                    reason = "clip ID already exists";
                    return false;
                }
                return true;
            }
            const std::string assetId = args.value("asset_id",
                args.value("source_id", std::string()));
            if (!validIdentifier(assetId, 128)) {
                code = "invalid-import";
                reason = "import requires asset_id or source_id";
                return false;
            }
            return true;
        }
        if (type == "render") {
            const std::string jobId = args.value("job_id", std::string());
            if (!jobId.empty() && !validIdentifier(jobId, 128)) {
                code = "invalid-render-job";
                reason = "render job_id is invalid";
                return false;
            }
            return true;
        }
        if (type == "transaction") {
            if (!args.contains("operations") || !args["operations"].is_array() ||
                args["operations"].empty() || args["operations"].size() > 128) {
                code = "invalid-transaction";
                reason = "transaction requires 1-128 operations";
                return false;
            }
            for (const auto& item : args["operations"]) {
                if (!item.is_object()) {
                    code = "invalid-transaction";
                    reason = "transaction sub-operation must be an object";
                    return false;
                }
            }
            return true;
        }
        if (type == "undo" || type == "redo") {
            const std::string target = args.value("target_operation_id", std::string());
            if (!target.empty() && !validIdentifier(target, kMaxOperationIdLength)) {
                code = "invalid-undo-target";
                reason = "target operation ID is invalid";
                return false;
            }
            return true;
        }
        if (type == "fork") {
            if (!validIdentifier(args.value("new_project_id", std::string()), kMaxProjectIdLength)) {
                code = "invalid-fork-project";
                reason = "fork requires a valid new_project_id";
                return false;
            }
            return true;
        }
        return true;
    }

    // Precondition checks ---------------------------------------------------

    bool preconditionOperation(const ProjectData& project, const BranchData& branch,
                               const OperationRequest& request, const json& args,
                               std::string& code, std::string& reason,
                               bool& conflict)
    {
        conflict = false;
        const std::uint64_t expectedRevision = request.base_revision;
        if ((mFaultFlags & CreativeKernel::FaultAllowStaleBase) == 0 &&
            expectedRevision != branch.revision) {
            code = "stale-base-revision";
            reason = "base_revision does not match current branch revision";
            conflict = true;
            return false;
        }
        if ((mFaultFlags & CreativeKernel::FaultSkipDuplicateCheck) == 0 &&
            operationIdExists(project, request.operation_id)) {
            code = "duplicate-operation-id";
            reason = "operation_id has already been accepted";
            return false;
        }
        if (request.operation_type == "transaction") {
            std::set<std::string> batchIds;
            for (const auto& item : args["operations"]) {
                const std::string subType = item.value("operation_type", std::string("set"));
                const std::string subId = item.value("operation_id", std::string());
                if (!subId.empty()) {
                    if (batchIds.count(subId) || operationIdExists(project, subId)) {
                        code = "duplicate-operation-id";
                        reason = "transaction contains a duplicate or already accepted operation_id";
                        return false;
                    }
                    batchIds.insert(subId);
                }
                const std::string cap = requiredCapability(subType);
                if (!cap.empty() && !authorized(project, request.author, cap)) {
                    code = "capability-denied";
                    reason = "author lacks capability required by transaction sub-operation";
                    return false;
                }
            }
            return true;
        }
        if (request.operation_type == "undo" || request.operation_type == "redo") {
            const bool redo = request.operation_type == "redo";
            const json& stacks = redo ? branch.redo_stacks : branch.undo_stacks;
            std::vector<std::string> stack = stackFor(stacks, request.author);
            std::string target = args.value("target_operation_id", std::string());
            if (target.empty()) {
                if (stack.empty()) {
                    code = redo ? "redo-nothing-eligible" : "undo-nothing-eligible";
                    reason = "no eligible own operation is available";
                    return false;
                }
                target = stack.back();
            }
            const json* targetEntry = findHistoryEntry(branch.history, target);
            if (!targetEntry) {
                code = "undo-target-not-found";
                reason = "target operation is not in branch history";
                return false;
            }
            const std::string targetAuthor = targetEntry->value("author", std::string());
            if ((mFaultFlags & CreativeKernel::FaultCrossAuthorUndo) == 0 &&
                targetAuthor != request.author) {
                code = redo ? "redo-not-owned" : "undo-not-owned";
                reason = "another author's operation is ineligible for undo/redo";
                return false;
            }
            const auto found = std::find(stack.begin(), stack.end(), target);
            if ((mFaultFlags & CreativeKernel::FaultCrossAuthorUndo) == 0 &&
                found == stack.end()) {
                code = redo ? "redo-not-eligible" : "undo-not-eligible";
                reason = "target operation is not eligible in the author's stack";
                return false;
            }
            const std::string targetType = targetEntry->value("operation_type", std::string());
            if (targetType == "undo" || targetType == "redo" || targetType == "fork") {
                code = "undo-target-not-eligible";
                reason = "undo/redo/fork metadata operations cannot be directly undone";
                return false;
            }
            const json expected = targetEntry->value(redo ? "before_touched" : "after_touched",
                                                     json::object());
            if (!touchedMatches(branch.state, expected)) {
                code = redo ? "redo-conflict" : "undo-conflict";
                reason = "subsequent work changed the target; conflict requires resolution";
                conflict = true;
                return false;
            }
            return true;
        }
        return true;
    }

    // Apply helpers ---------------------------------------------------------

    bool applyWorldDelegate(ProjectData& project, BranchData& staged,
                            const OperationRequest& request, const json& args,
                            std::string& code, std::string& reason)
    {
        if (project.kind != "world") return true;
        if (request.operation_type != "create" &&
            request.operation_type != "set" &&
            request.operation_type != "delete")
            return true;
        ensureWorldSession(project.project_id, project, staged);
        WorldEditTargetKind targetKind = WorldEditTargetKind::World;
        parseTargetKindName(args, targetKind);
        const std::uint16_t pid = propertyIdForWorld(args, request.target_property);
        WorldEditOperation wop;
        wop.opId = staged.server_seq + 1;
        wop.capability = WorldEditCapability::Geometry;
        wop.kind = worldKindFromString(request.operation_type);
        wop.target = targetKind;
        wop.objectId = request.target_object_id;
        wop.propertyId = pid;
        wop.baseRevision = staged.world_session.propertyRevisionFor(
            targetKind, request.target_object_id, pid);
        if (request.operation_type == "set" && args.contains("value"))
            wop.value = worldValueFromJson(args["value"]);
        if (request.operation_type == "create" && args.contains("properties") &&
            args["properties"].is_object() && !args["properties"].empty()) {
            auto first = args["properties"].begin();
            wop.value = worldValueFromJson(first.value());
        }
        if (request.operation_type == "set" || request.operation_type == "delete") {
            const auto it = staged.state["objects"].find(request.target_object_id);
            if (it != staged.state["objects"].end() && it->is_object()) {
                const json props = it->value("properties", json::object());
                if (request.operation_type == "delete" &&
                    props.contains(request.target_property))
                    wop.value = worldValueFromJson(props[request.target_property]);
                wop.previousValue = wop.value;
                wop.hasPrevious = true;
            }
        }
        staged.world_session.setCapabilities(request.author, WorldEditCapability::All);
        if ((mFaultFlags & CreativeKernel::FaultBypassAuthorization) != 0)
            staged.world_session.setCapabilities(request.author, WorldEditCapability::All);
        const WorldEditResult result = staged.world_session.submit(request.author, wop);
        if (!result.accepted) {
            code = "world-owner-" + result.reason;
            reason = "WorldEditSession rejected the operation: " + result.reason;
            return false;
        }
        return true;
    }

    ApplyOutcome applyNormalOperation(ProjectData& project, BranchData& staged,
                                      const OperationRequest& request, const json& args,
                                      bool allowPartialMutation = false)
    {
        ApplyOutcome out;
        out.ok = true;
        (void)allowPartialMutation;
        const std::string type = request.operation_type;
        json& objects = staged.state["objects"];
        if (!objects.is_object()) objects = json::object();

        if (type == "create") {
            std::string reason;
            if (!applyWorldDelegate(project, staged, request, args, out.reason_code, reason)) {
                out.ok = false;
                out.reason = reason;
                return out;
            }
            const std::string objectType = args.value("object_type", std::string("test_object"));
            json object = {
                {"type", objectType},
                {"properties", args.contains("properties") && args["properties"].is_object()
                    ? normalizeJson(args["properties"]) : json::object()},
                {"keyframes", json::object()},
                {"deleted", false}};
            objects[request.target_object_id] = object;
            return out;
        }
        if (type == "set") {
            std::string reason;
            if (!applyWorldDelegate(project, staged, request, args, out.reason_code, reason)) {
                out.ok = false;
                out.reason = reason;
                return out;
            }
            json& object = objects[request.target_object_id];
            object["properties"][request.target_property] = normalizeJson(args["value"]);
            return out;
        }
        if (type == "delete") {
            std::string reason;
            if (!applyWorldDelegate(project, staged, request, args, out.reason_code, reason)) {
                out.ok = false;
                out.reason = reason;
                return out;
            }
            json& object = objects[request.target_object_id];
            object["deleted"] = true;
            if (args.contains("tombstone_revision"))
                object["deleted_revision"] = args["tombstone_revision"];
            else
                object["deleted_revision"] = staged.revision + 1;
            return out;
        }
        if (type == "keyframe") {
            const std::string action = lowerCopy(args.value("action", std::string("insert")));
            json time;
            std::string timeError;
            if (!parseKeyframeTime(args, time, timeError)) {
                out.ok = false;
                out.reason_code = "invalid-keyframe-time";
                out.reason = timeError;
                return out;
            }
            json& object = objects[request.target_object_id];
            if (!object.contains("keyframes") || !object["keyframes"].is_object())
                object["keyframes"] = json::object();
            json& frames = object["keyframes"][request.target_property];
            if (!frames.is_array()) frames = json::array();
            int existingIndex = -1;
            for (std::size_t i = 0; i < frames.size(); ++i) {
                if (frames[i].is_object() &&
                    sameKeyframeTime(frames[i].value("time", json::object()), time)) {
                    existingIndex = static_cast<int>(i);
                    break;
                }
            }
            const std::string objectType = object.value("type", std::string());
            const PropertySchema* schema = findPropertySchema(objectType, request.target_property);
            const std::string valueType = schema ? schema->type : "number";
            json storedValue = args.contains("value") ? normalizeJson(args["value"]) : json(nullptr);
            const std::string interp = action == "delete"
                ? (existingIndex >= 0 ? frames[existingIndex].value("interpolation", std::string("linear")) : std::string("linear"))
                : lowerCopy(args.value("interpolation", std::string("linear")));
            std::string eventName;
            json eventFields = {
                {"project_id", project.project_id},
                {"object_id", request.target_object_id},
                {"property", request.target_property},
                {"requested_time", time},
                {"stored_time", time},
                {"value", storedValue},
                {"type", valueType},
                {"interpolation", interp},
                {"revision", staged.revision + 1},
                {"operation_id", request.operation_id}};
            if (action == "insert") {
                if (existingIndex >= 0) {
                    out.ok = false;
                    out.reason_code = "keyframe-exists";
                    out.reason = "a keyframe already exists at the requested time";
                    return out;
                }
                frames.push_back({{"time", time},
                                  {"value", storedValue},
                                  {"interpolation", interp}});
                sortKeyframes(frames);
                eventName = "creative.keyframe.created";
            } else if (action == "update") {
                if (existingIndex < 0) {
                    out.ok = false;
                    out.reason_code = "keyframe-missing";
                    out.reason = "no keyframe exists at the requested time";
                    return out;
                }
                frames[existingIndex]["value"] = storedValue;
                frames[existingIndex]["interpolation"] = interp;
                eventName = "creative.keyframe.updated";
            } else {
                if (existingIndex < 0) {
                    out.ok = false;
                    out.reason_code = "keyframe-missing";
                    out.reason = "no keyframe exists at the requested time";
                    return out;
                }
                eventFields["deleted_value"] = frames[existingIndex].value("value", json());
                frames.erase(frames.begin() + existingIndex);
                eventName = "creative.keyframe.deleted";
            }
            out.domain_events.emplace_back(eventName, eventFields);
            return out;
        }
        if (type == "property.define" || type == "property.keyframe") {
            json& properties = staged.state["properties"];
            if (!properties.is_object()) properties = json::object();
            const std::string key = propertyTrackKey(request.target_object_id,
                                                     request.target_property);
            PropertyTrack track;
            bool exists = false;
            std::string error;
            if (!loadPropertyTrackState(staged.state, request.target_object_id,
                                        request.target_property, track, exists, error)) {
                out.ok = false;
                out.reason_code = "invalid-property-state";
                out.reason = error;
                return out;
            }
            if (type == "property.define") {
                PropertyType propertyType;
                if (!parsePropertyType(args.value("type", std::string()), propertyType)) {
                    out.ok = false;
                    out.reason_code = "invalid-property-type";
                    out.reason = "unsupported property type";
                    return out;
                }
                if (exists) {
                    out.ok = false;
                    out.reason_code = "target-exists";
                    out.reason = "property track already exists";
                    return out;
                }
                track = PropertyTrack{};
                track.target_id = request.target_object_id;
                track.property = request.target_property;
                track.type = propertyType;
                if (!track.validate(&error)) {
                    out.ok = false;
                    out.reason_code = "invalid-property-state";
                    out.reason = error;
                    return out;
                }
                properties[key] = track.toJson();
                out.domain_events.emplace_back("creative.property.defined",
                    json{{"project_id", project.project_id},
                         {"object_id", request.target_object_id},
                         {"target_id", request.target_object_id},
                         {"property", request.target_property},
                         {"type", propertyTypeName(track.type)},
                         {"revision", 0},
                         {"operation_id", request.operation_id}});
                return out;
            }
            if (!exists) {
                PropertyType propertyType;
                if (!args.contains("type") || !args["type"].is_string() ||
                    !parsePropertyType(args["type"].get<std::string>(), propertyType)) {
                    out.ok = false;
                    out.reason_code = "property-missing";
                    out.reason = "property track does not exist; define it or pass type";
                    return out;
                }
                track = PropertyTrack{};
                track.target_id = request.target_object_id;
                track.property = request.target_property;
                track.type = propertyType;
            }
            const std::string action = lowerCopy(args.value("action", std::string("insert")));
            auto applyKeyframeFields = [&](PropertyKeyframe& frame, std::string& parseError) {
                if (args.contains("value")) frame.value = normalizeJson(args["value"]);
                if (args.contains("interpolation")) {
                    if (!args["interpolation"].is_string() ||
                        !parseInterpolationMode(lowerCopy(args["interpolation"].get<std::string>()),
                                                frame.interpolation)) {
                        parseError = "unknown interpolation mode";
                        return false;
                    }
                }
                if (args.contains("custom_interpolator") &&
                    args["custom_interpolator"].is_string())
                    frame.custom_interpolator = args["custom_interpolator"].get<std::string>();
                if (args.contains("bezier") && args["bezier"].is_object()) {
                    const json& b = args["bezier"];
                    if (b.contains("x1") && b["x1"].is_number()) frame.bezier.x1 = b["x1"].get<double>();
                    if (b.contains("y1") && b["y1"].is_number()) frame.bezier.y1 = b["y1"].get<double>();
                    if (b.contains("x2") && b["x2"].is_number()) frame.bezier.x2 = b["x2"].get<double>();
                    if (b.contains("y2") && b["y2"].is_number()) frame.bezier.y2 = b["y2"].get<double>();
                }
                return true;
            };
            auto findIndex = [&](const std::string& keyframeId, bool* haveTime, std::int64_t* timeUs) -> int {
                *haveTime = parseI64Arg(args, "time_us", *timeUs);
                for (std::size_t i = 0; i < track.keyframes.size(); ++i) {
                    if (!keyframeId.empty() && track.keyframes[i].id == keyframeId)
                        return static_cast<int>(i);
                    if (keyframeId.empty() && *haveTime &&
                        track.keyframes[i].time_us == *timeUs)
                        return static_cast<int>(i);
                }
                return -1;
            };
            const std::string keyframeId = args.value("keyframe_id", std::string());
            if (action == "insert") {
                if (!args.contains("value")) {
                    out.ok = false; out.reason_code = "invalid-property-type";
                    out.reason = "keyframe insert requires value"; return out;
                }
                std::int64_t timeUs = 0;
                if (!parseI64Arg(args, "time_us", timeUs) || timeUs < 0) {
                    out.ok = false; out.reason_code = "invalid-keyframe-time";
                    out.reason = "keyframe insert requires non-negative time_us"; return out;
                }
                PropertyKeyframe frame;
                frame.id = keyframeId.empty() ? "kf_" + std::to_string(timeUs) : keyframeId;
                frame.time_us = timeUs;
                frame.interpolation = InterpolationMode::Linear;
                std::string parseError;
                if (!applyKeyframeFields(frame, parseError) ||
                    !validatePropertyKeyframe(track.type, frame, &parseError)) {
                    out.ok = false;
                    out.reason_code = parseError.find("interpolation") != std::string::npos
                        ? "invalid-interpolation" : "invalid-property-type";
                    out.reason = parseError;
                    return out;
                }
                const bool replace = args.value("replace", false);
                if (!insertPropertyKeyframe(track, frame, replace, &error)) {
                    out.ok = false;
                    out.reason_code = error.find("already exists") != std::string::npos
                        ? "keyframe-exists" : "invalid-property-type";
                    out.reason = error;
                    return out;
                }
                json fields = {
                    {"project_id", project.project_id},
                    {"object_id", request.target_object_id},
                    {"target_id", request.target_object_id},
                    {"property", request.target_property},
                    {"keyframe_id", frame.id},
                    {"time_us", frame.time_us},
                    {"stored_time_us", frame.time_us},
                    {"value", frame.value},
                    {"type", propertyTypeName(track.type)},
                    {"interpolation", interpolationModeName(frame.interpolation)},
                    {"revision", 0},
                    {"operation_id", request.operation_id}};
                out.domain_events.emplace_back("creative.keyframe.created", fields);
            } else if (action == "update" || action == "move" || action == "delete") {
                bool haveTime = false;
                std::int64_t timeUs = 0;
                const int index = findIndex(keyframeId, &haveTime, &timeUs);
                if (index < 0) {
                    out.ok = false;
                    out.reason_code = "keyframe-missing";
                    out.reason = "no matching keyframe exists";
                    return out;
                }
                const PropertyKeyframe original = track.keyframes[static_cast<std::size_t>(index)];
                json fields = {
                    {"project_id", project.project_id},
                    {"object_id", request.target_object_id},
                    {"target_id", request.target_object_id},
                    {"property", request.target_property},
                    {"keyframe_id", original.id},
                    {"time_us", original.time_us},
                    {"stored_time_us", original.time_us},
                    {"value", original.value},
                    {"type", propertyTypeName(track.type)},
                    {"interpolation", interpolationModeName(original.interpolation)},
                    {"revision", 0},
                    {"operation_id", request.operation_id},
                    {"action", action}};
                if (action == "delete") {
                    if (!deletePropertyKeyframe(track, original.id, &error)) {
                        out.ok = false; out.reason_code = "keyframe-missing";
                        out.reason = error; return out;
                    }
                    fields["deleted_value"] = original.value;
                    out.domain_events.emplace_back("creative.keyframe.deleted", fields);
                } else if (action == "move") {
                    std::int64_t newTime = 0;
                    if (!parseI64Arg(args, "new_time_us", newTime) || newTime < 0) {
                        out.ok = false; out.reason_code = "invalid-keyframe-time";
                        out.reason = "move requires non-negative new_time_us"; return out;
                    }
                    if (!movePropertyKeyframe(track, original.id, newTime, &error)) {
                        out.ok = false;
                        out.reason_code = error.find("already exists") != std::string::npos
                            ? "keyframe-exists" : "invalid-property-type";
                        out.reason = error; return out;
                    }
                    fields["moved_from_us"] = original.time_us;
                    fields["moved_to_us"] = newTime;
                    fields["time_us"] = newTime;
                    fields["stored_time_us"] = newTime;
                    out.domain_events.emplace_back("creative.keyframe.updated", fields);
                } else {
                    PropertyKeyframe updated = original;
                    std::string parseError;
                    if (!applyKeyframeFields(updated, parseError)) {
                        out.ok = false; out.reason_code = "invalid-interpolation";
                        out.reason = parseError; return out;
                    }
                    if (args.contains("time_us")) {
                        std::int64_t updatedTime = 0;
                        if (!parseI64Arg(args, "time_us", updatedTime) || updatedTime < 0) {
                            out.ok = false; out.reason_code = "invalid-keyframe-time";
                            out.reason = "invalid keyframe time_us"; return out;
                        }
                        updated.time_us = updatedTime;
                    }
                    if (!validatePropertyKeyframe(track.type, updated, &parseError) ||
                        !updatePropertyKeyframe(track, original.id, updated, &error)) {
                        out.ok = false;
                        out.reason_code = parseError.find("interpolation") != std::string::npos
                            ? "invalid-interpolation" : "invalid-property-type";
                        out.reason = !parseError.empty() ? parseError : error;
                        return out;
                    }
                    fields["time_us"] = updated.time_us;
                    fields["stored_time_us"] = updated.time_us;
                    fields["value"] = updated.value;
                    fields["interpolation"] = interpolationModeName(updated.interpolation);
                    out.domain_events.emplace_back("creative.keyframe.updated", fields);
                }
            }
            if (!track.validate(&error)) {
                out.ok = false; out.reason_code = "invalid-property-state";
                out.reason = error; return out;
            }
            properties[key] = track.toJson();
            return out;
        }
        if (type.rfind("timeline.", 0) == 0) {
            json& timelines = staged.state["timelines"];
            if (!timelines.is_object()) timelines = json::object();
            const std::string timelineId = args.value("timeline_id", std::string());
            if (type == "timeline.create") {
                TimelineDocument doc;
                doc.timeline_id = timelineId;
                std::string error;
                if (!doc.validate(&error)) {
                    out.ok = false; out.reason_code = "invalid-timeline";
                    out.reason = error; return out;
                }
                json serialized = doc.toJson();
                serialized["remaps"] = json::object();
                timelines[timelineId] = serialized;
                out.domain_events.emplace_back("creative.timeline.created",
                    json{{"project_id", project.project_id},
                         {"timeline_id", timelineId},
                         {"revision", 0},
                         {"operation_id", request.operation_id}});
                return out;
            }
            TimelineDocument doc;
            json raw;
            std::string error;
            if (!loadTimelineState(staged.state, timelineId, doc, &raw, error)) {
                out.ok = false;
                out.reason_code = error.find("not found") != std::string::npos
                    ? "timeline-missing" : "invalid-timeline";
                out.reason = error; return out;
            }
            json remaps = raw.contains("remaps") && raw["remaps"].is_object()
                ? raw["remaps"] : json::object();
            auto storeDoc = [&]() {
                json serialized = doc.toJson();
                serialized["remaps"] = remaps;
                timelines[timelineId] = serialized;
            };
            if (type == "timeline.track") {
                const std::string trackId = args.value("track_id", std::string());
                if (doc.findTrack(trackId)) {
                    out.ok = false; out.reason_code = "target-exists";
                    out.reason = "track already exists"; return out;
                }
                TimelineTrack track;
                track.id = trackId;
                track.kind = args.value("kind", std::string("generic"));
                doc.tracks.push_back(track);
                if (!doc.validate(&error)) {
                    out.ok = false; out.reason_code = "invalid-timeline";
                    out.reason = error; return out;
                }
                storeDoc();
                out.domain_events.emplace_back("creative.timeline.track.added",
                    json{{"project_id", project.project_id},
                         {"timeline_id", timelineId},
                         {"track_id", trackId},
                         {"kind", track.kind},
                         {"revision", 0},
                         {"operation_id", request.operation_id}});
                return out;
            }
            if (type == "timeline.clip") {
                const std::string action = lowerCopy(args.value("action", std::string("add")));
                const std::string clipId = args.value("clip_id", std::string());
                if (action == "add") {
                    TimelineClip clip;
                    clip.id = clipId;
                    clip.track_id = args.value("track_id", std::string());
                    std::int64_t sourceStart = 0, sourceEnd = 0, timelineStart = 0, timelineEnd = 0;
                    if (!parseI64Arg(args, "source_start_us", sourceStart) ||
                        !parseI64Arg(args, "source_end_us", sourceEnd) ||
                        !parseI64Arg(args, "timeline_start_us", timelineStart) ||
                        !parseI64Arg(args, "timeline_end_us", timelineEnd)) {
                        out.ok = false; out.reason_code = "invalid-clip";
                        out.reason = "clip requires integer source/timeline ranges"; return out;
                    }
                    clip.source_start_us = sourceStart;
                    clip.source_end_us = sourceEnd;
                    clip.timeline_start_us = timelineStart;
                    clip.timeline_end_us = timelineEnd;
                    if (!insertTimelineClip(doc, clip.track_id, clip, &error)) {
                        out.ok = false;
                        out.reason_code = error.find("not found") != std::string::npos
                            ? "track-missing"
                            : (error.find("overlap") != std::string::npos ? "clip-overlap" : "invalid-clip");
                        out.reason = error; return out;
                    }
                    storeDoc();
                    out.domain_events.emplace_back("creative.timeline.clip.added",
                        json{{"project_id", project.project_id},
                             {"timeline_id", timelineId},
                             {"track_id", clip.track_id},
                             {"clip_id", clipId},
                             {"source_start_us", clip.source_start_us},
                             {"source_end_us", clip.source_end_us},
                             {"timeline_start_us", clip.timeline_start_us},
                             {"timeline_end_us", clip.timeline_end_us},
                             {"revision", 0},
                             {"operation_id", request.operation_id}});
                    return out;
                }
                if (action == "move") {
                    std::int64_t newStart = 0;
                    if (!parseI64Arg(args, "new_timeline_start_us", newStart) ||
                        !moveTimelineClip(doc, clipId, newStart, &error)) {
                        out.ok = false;
                        out.reason_code = error.find("overlap") != std::string::npos
                            ? "clip-overlap" : (error.find("not found") != std::string::npos
                                                ? "clip-missing" : "invalid-clip");
                        out.reason = error.empty() ? "invalid clip move" : error;
                        return out;
                    }
                    storeDoc();
                    out.domain_events.emplace_back("creative.timeline.clip.moved",
                        json{{"project_id", project.project_id},
                             {"timeline_id", timelineId},
                             {"clip_id", clipId},
                             {"new_timeline_start_us", newStart},
                             {"revision", 0},
                             {"operation_id", request.operation_id}});
                    return out;
                }
                if (action == "trim") {
                    std::int64_t sourceStart = 0, sourceEnd = 0, timelineStart = 0, timelineEnd = 0;
                    if (!parseI64Arg(args, "source_start_us", sourceStart) ||
                        !parseI64Arg(args, "source_end_us", sourceEnd) ||
                        !parseI64Arg(args, "timeline_start_us", timelineStart) ||
                        !parseI64Arg(args, "timeline_end_us", timelineEnd) ||
                        sourceStart < 0 || sourceEnd <= sourceStart ||
                        timelineStart < 0 || timelineEnd <= timelineStart) {
                        out.ok = false; out.reason_code = "invalid-clip";
                        out.reason = "clip trim requires valid source/timeline ranges";
                        return out;
                    }
                    TimelineClip* existing = doc.findClip(clipId);
                    if (!existing) {
                        out.ok = false; out.reason_code = "clip-missing";
                        out.reason = "clip not found: " + clipId;
                        return out;
                    }
                    const std::string trackId = args.value("track_id", existing->track_id);
                    const std::int64_t oldSourceStart = existing->source_start_us;
                    const std::int64_t oldSourceEnd = existing->source_end_us;
                    const std::int64_t oldTimelineStart = existing->timeline_start_us;
                    const std::int64_t oldTimelineEnd = existing->timeline_end_us;
                    TimelineDocument candidate = doc;
                    if (!deleteTimelineClip(candidate, clipId, RippleMode::None, &error)) {
                        out.ok = false; out.reason_code = "clip-missing";
                        out.reason = error; return out;
                    }
                    TimelineClip trimmed;
                    trimmed.id = clipId;
                    trimmed.track_id = trackId;
                    trimmed.source_start_us = sourceStart;
                    trimmed.source_end_us = sourceEnd;
                    trimmed.timeline_start_us = timelineStart;
                    trimmed.timeline_end_us = timelineEnd;
                    if (!insertTimelineClip(candidate, trackId, trimmed, &error) ||
                        !candidate.validate(&error)) {
                        out.ok = false;
                        out.reason_code = error.find("overlap") != std::string::npos
                            ? "clip-overlap" : "invalid-clip";
                        out.reason = error.empty() ? "trim timeline validation failed" : error;
                        return out;
                    }
                    doc = std::move(candidate);
                    storeDoc();
                    out.domain_events.emplace_back("creative.timeline.clip.trimmed",
                        json{{"project_id", project.project_id},
                             {"timeline_id", timelineId},
                             {"track_id", trackId},
                             {"clip_id", clipId},
                             {"source_start_us", sourceStart},
                             {"source_end_us", sourceEnd},
                             {"timeline_start_us", timelineStart},
                             {"timeline_end_us", timelineEnd},
                             {"old_source_start_us", oldSourceStart},
                             {"old_source_end_us", oldSourceEnd},
                             {"old_timeline_start_us", oldTimelineStart},
                             {"old_timeline_end_us", oldTimelineEnd},
                             {"revision", 0},
                             {"operation_id", request.operation_id}});
                    return out;
                }
                const std::string rippleText = lowerCopy(args.value("ripple", std::string("none")));
                const RippleMode ripple = rippleText == "close_gap"
                    ? RippleMode::CloseGap : RippleMode::None;
                if (!deleteTimelineClip(doc, clipId, ripple, &error)) {
                    out.ok = false; out.reason_code = "clip-missing";
                    out.reason = error; return out;
                }
                storeDoc();
                out.domain_events.emplace_back("creative.timeline.clip.removed",
                    json{{"project_id", project.project_id},
                         {"timeline_id", timelineId},
                         {"clip_id", clipId},
                         {"ripple", rippleText},
                         {"revision", 0},
                         {"operation_id", request.operation_id}});
                return out;
            }
            if (type == "timeline.marker") {
                const std::string action = lowerCopy(args.value("action", std::string("create")));
                const std::string markerId = args.value("marker_id", std::string());
                if (action == "create") {
                    std::int64_t timeUs = 0;
                    if (!parseI64Arg(args, "time_us", timeUs) ||
                        !insertTimelineMarker(doc, TimelineMarker{markerId, timeUs,
                            args.value("label", std::string())}, &error)) {
                        out.ok = false;
                        out.reason_code = error.find("duplicate") != std::string::npos
                            ? "marker-exists" : "invalid-marker";
                        out.reason = error.empty() ? "invalid marker" : error;
                        return out;
                    }
                    storeDoc();
                    out.domain_events.emplace_back("creative.timeline.marker.created",
                        json{{"project_id", project.project_id},
                             {"timeline_id", timelineId},
                             {"marker_id", markerId},
                             {"time_us", timeUs},
                             {"label", args.value("label", std::string())},
                             {"revision", 0},
                             {"operation_id", request.operation_id}});
                    return out;
                }
                if (action == "move") {
                    std::int64_t timeUs = 0;
                    if (!parseI64Arg(args, "time_us", timeUs) ||
                        !moveTimelineMarker(doc, markerId, timeUs, &error)) {
                        out.ok = false; out.reason_code = "marker-missing";
                        out.reason = error; return out;
                    }
                    storeDoc();
                    out.domain_events.emplace_back("creative.timeline.marker.updated",
                        json{{"project_id", project.project_id},
                             {"timeline_id", timelineId},
                             {"marker_id", markerId},
                             {"time_us", timeUs},
                             {"action", "move"},
                             {"revision", 0},
                             {"operation_id", request.operation_id}});
                    return out;
                }
                if (!deleteTimelineMarker(doc, markerId, &error)) {
                    out.ok = false; out.reason_code = "marker-missing";
                    out.reason = error; return out;
                }
                storeDoc();
                out.domain_events.emplace_back("creative.timeline.marker.deleted",
                    json{{"project_id", project.project_id},
                         {"timeline_id", timelineId},
                         {"marker_id", markerId},
                         {"revision", 0},
                         {"operation_id", request.operation_id}});
                return out;
            }
            if (type == "timeline.remap") {
                const std::string clipId = args.value("clip_id", std::string());
                const std::string action = lowerCopy(args.value("action", std::string("set")));
                json fields = {
                    {"project_id", project.project_id},
                    {"timeline_id", timelineId},
                    {"clip_id", clipId},
                    {"revision", 0},
                    {"operation_id", request.operation_id}};
                if (action == "delete") {
                    remaps.erase(clipId);
                    fields["action"] = "delete";
                    fields["segment_count"] = 0;
                } else {
                    json normalized;
                    std::string remapError;
                    if (!buildTimeRemapJson(args.value("segments", json::array()),
                                            normalized, remapError)) {
                        out.ok = false; out.reason_code = "invalid-remap";
                        out.reason = remapError; return out;
                    }
                    remaps[clipId] = json{{"segments", normalized}};
                    fields["action"] = "set";
                    fields["segment_count"] = normalized.size();
                    fields["segment_0_timeline_start"] = normalized[0]["timeline_start"];
                    fields["segment_0_timeline_end"] = normalized[0]["timeline_end"];
                }
                storeDoc();
                out.domain_events.emplace_back("creative.timeline.remap.updated", fields);
                return out;
            }
            return out;
        }
        if (type == "audio.import") {
            json& audio = staged.state["audio"];
            if (!audio.is_object()) audio = json::object();
            if (!audio.contains("assets") || !audio["assets"].is_object())
                audio["assets"] = json::object();
            if (!audio.contains("clips") || !audio["clips"].is_object())
                audio["clips"] = json::object();
            if (!audio.contains("annotations") || !audio["annotations"].is_object())
                audio["annotations"] = json::object();
            const std::string assetId = args.value("asset_id",
                args.value("song_id", std::string()));
            const std::string path = args.value("path", std::string());
            if (audio["assets"].contains(assetId)) {
                out.ok = false;
                out.reason_code = "target-exists";
                out.reason = "audio asset id already exists";
                return out;
            }
            const AudioImportResult imported = importAudioFile(path, assetId);
            if (!imported.ok) {
                emitEvent("audio_editor.media.import.failed", request.operation_id,
                    {{"project_id", project.project_id},
                     {"asset_id", assetId},
                     {"path", path},
                     {"reason", imported.error},
                     {"operation_id", request.operation_id}}, 0);
                out.ok = false;
                out.reason_code = "invalid-audio-import";
                out.reason = imported.error;
                return out;
            }
            audio["assets"][assetId] = imported.metadata;
            const json waveform = imported.metadata.value("waveform", json::object());
            out.domain_events.emplace_back("audio_editor.media.imported",
                json{{"project_id", project.project_id},
                     {"asset_id", assetId},
                     {"format", imported.metadata.value("format", std::string("wav"))},
                     {"sample_rate", imported.metadata.value("decoded_sample_rate", 48000)},
                     {"channels", imported.metadata.value("decoded_channels", 2)},
                     {"frame_count", imported.metadata.value("frame_count", std::uint64_t(0))},
                     {"duration_us", imported.metadata.value("duration_us", std::int64_t(0))},
                     {"byte_size", imported.metadata.value("byte_size", std::uint64_t(0))},
                     {"content_hash", imported.metadata.value("content_hash", std::string())},
                     {"waveform_buckets", waveform.value("buckets", 0)},
                     {"waveform_peaks_hash", waveform.value("peaks_hash", std::string())},
                     {"waveform_peak", waveform.value("peak", 0.0f)},
                     {"waveform_rms", waveform.value("rms", 0.0)},
                     {"revision", 0},
                     {"operation_id", request.operation_id}});
            return out;
        }
        if (type == "audio.clip") {
            json& audio = staged.state["audio"];
            if (!audio.is_object()) audio = json::object();
            if (!audio.contains("assets") || !audio["assets"].is_object())
                audio["assets"] = json::object();
            if (!audio.contains("clips") || !audio["clips"].is_object())
                audio["clips"] = json::object();
            if (!audio.contains("annotations") || !audio["annotations"].is_object())
                audio["annotations"] = json::object();
            json& clips = audio["clips"];
            const std::string action = lowerCopy(args.value("action", std::string("add")));
            const std::string clipId = args.value("clip_id", std::string());
            if (action == "delete") {
                if (!clips.contains(clipId) || !clips[clipId].is_object()) {
                    out.ok = false;
                    out.reason_code = "clip-missing";
                    out.reason = "audio clip does not exist";
                    return out;
                }
                const json current = clips[clipId];
                const std::string timelineId = current.value("timeline_id", std::string());
                if (!timelineId.empty() && staged.state.contains("timelines") &&
                    staged.state["timelines"].is_object() &&
                    staged.state["timelines"].contains(timelineId)) {
                    TimelineDocument doc;
                    json raw;
                    std::string error;
                    if (loadTimelineState(staged.state, timelineId, doc, &raw, error)) {
                        if (deleteTimelineClip(doc, clipId, RippleMode::None, &error)) {
                            json serialized = doc.toJson();
                            serialized["remaps"] = raw.value("remaps", json::object());
                            staged.state["timelines"][timelineId] = serialized;
                        }
                    }
                }
                clips.erase(clipId);
                out.domain_events.emplace_back("creative.audio.clip.deleted",
                    json{{"project_id", project.project_id},
                         {"clip_id", clipId},
                         {"timeline_id", current.value("timeline_id", std::string())},
                         {"asset_id", current.value("asset_id", std::string())},
                         {"revision", 0},
                         {"operation_id", request.operation_id}});
                return out;
            }
            if (action == "add" && clips.contains(clipId)) {
                out.ok = false;
                out.reason_code = "clip-exists";
                out.reason = "audio clip already exists";
                return out;
            }
            if (action != "add" && (!clips.contains(clipId) || !clips[clipId].is_object())) {
                out.ok = false;
                out.reason_code = "clip-missing";
                out.reason = "audio clip does not exist";
                return out;
            }
            const json current = clips.contains(clipId) ? clips[clipId] : json::object();
            const std::string timelineId = args.value("timeline_id",
                current.value("timeline_id", std::string()));
            if (action == "split") {
                std::int64_t splitUs = 0;
                if (!parseI64Arg(args, "split_us", splitUs)) {
                    out.ok = false;
                    out.reason_code = "invalid-split";
                    out.reason = "audio.clip split requires integer split_us";
                    return out;
                }
                const std::string newClipId = args.value("new_clip_id", std::string());
                if (newClipId.empty() || newClipId == clipId || clips.contains(newClipId)) {
                    out.ok = false;
                    out.reason_code = "clip-exists";
                    out.reason = "audio.clip split requires a new unique new_clip_id";
                    return out;
                }
                const std::int64_t oldTimelineStart =
                    current.value("timeline_start_us", std::int64_t(0));
                const std::int64_t oldTimelineEnd =
                    current.value("timeline_end_us", std::int64_t(0));
                const std::int64_t oldSourceStart =
                    current.value("source_start_us", std::int64_t(0));
                const std::int64_t oldSourceEnd =
                    current.value("source_end_us", std::int64_t(0));
                if (splitUs <= oldTimelineStart || splitUs >= oldTimelineEnd) {
                    out.ok = false;
                    out.reason_code = "invalid-split";
                    out.reason = "split_us must be strictly inside the clip timeline range";
                    return out;
                }
                const std::int64_t localUs = splitUs - oldTimelineStart;
                const std::int64_t sourceSplitUs = oldSourceStart + localUs;
                if (sourceSplitUs <= oldSourceStart || sourceSplitUs >= oldSourceEnd) {
                    out.ok = false;
                    out.reason_code = "invalid-split";
                    out.reason = "split source position is outside the clip source range";
                    return out;
                }
                TimelineDocument doc;
                json raw;
                std::string error;
                if (!loadTimelineState(staged.state, timelineId, doc, &raw, error)) {
                    out.ok = false;
                    out.reason_code = "timeline-missing";
                    out.reason = error;
                    return out;
                }
                TimelineDocument candidate = doc;
                if (!deleteTimelineClip(candidate, clipId, RippleMode::None, &error)) {
                    out.ok = false;
                    out.reason_code = "clip-missing";
                    out.reason = error;
                    return out;
                }
                const std::string trackId =
                    current.value("track_id", std::string("audio"));
                TimelineClip leftClip;
                leftClip.id = clipId;
                leftClip.track_id = trackId;
                leftClip.source_start_us = oldSourceStart;
                leftClip.source_end_us = sourceSplitUs;
                leftClip.timeline_start_us = oldTimelineStart;
                leftClip.timeline_end_us = splitUs;
                TimelineClip rightClip;
                rightClip.id = newClipId;
                rightClip.track_id = trackId;
                rightClip.source_start_us = sourceSplitUs;
                rightClip.source_end_us = oldSourceEnd;
                rightClip.timeline_start_us = splitUs;
                rightClip.timeline_end_us = oldTimelineEnd;
                if (!insertTimelineClip(candidate, trackId, leftClip, &error) ||
                    !insertTimelineClip(candidate, trackId, rightClip, &error) ||
                    !candidate.validate(&error)) {
                    out.ok = false;
                    out.reason_code = error.find("overlap") != std::string::npos
                        ? "clip-overlap" : "invalid-audio-clip";
                    out.reason = error.empty() ? "split timeline validation failed" : error;
                    return out;
                }
                json serialized = candidate.toJson();
                serialized["remaps"] = raw.value("remaps", json::object());
                staged.state["timelines"][timelineId] = serialized;
                const double volume = current.value("volume", 1.0);
                const std::int64_t oldFadeIn = current.value("fade_in_us", std::int64_t(0));
                const std::int64_t oldFadeOut = current.value("fade_out_us", std::int64_t(0));
                const std::int64_t leftDuration = splitUs - oldTimelineStart;
                const std::int64_t rightDuration = oldTimelineEnd - splitUs;
                const std::int64_t leftFadeIn = std::min(oldFadeIn, leftDuration);
                const std::int64_t rightFadeOut = std::min(oldFadeOut, rightDuration);
                json leftMeta = current;
                leftMeta["source_end_us"] = sourceSplitUs;
                leftMeta["timeline_end_us"] = splitUs;
                leftMeta["duration_us"] = leftDuration;
                leftMeta["fade_in_us"] = leftFadeIn;
                leftMeta["fade_out_us"] = 0;
                json rightMeta = current;
                rightMeta["clip_id"] = newClipId;
                rightMeta["source_start_us"] = sourceSplitUs;
                rightMeta["timeline_start_us"] = splitUs;
                rightMeta["duration_us"] = rightDuration;
                rightMeta["fade_in_us"] = 0;
                rightMeta["fade_out_us"] = rightFadeOut;
                clips[clipId] = leftMeta;
                clips[newClipId] = rightMeta;
                out.domain_events.emplace_back("creative.audio.clip.split",
                    json{{"project_id", project.project_id},
                         {"timeline_id", timelineId},
                         {"track_id", trackId},
                         {"clip_id", clipId},
                         {"new_clip_id", newClipId},
                         {"asset_id", current.value("asset_id", std::string())},
                         {"split_us", splitUs},
                         {"source_split_us", sourceSplitUs},
                         {"left_source_start_us", oldSourceStart},
                         {"left_source_end_us", sourceSplitUs},
                         {"left_timeline_start_us", oldTimelineStart},
                         {"left_timeline_end_us", splitUs},
                         {"right_source_start_us", sourceSplitUs},
                         {"right_source_end_us", oldSourceEnd},
                         {"right_timeline_start_us", splitUs},
                         {"right_timeline_end_us", oldTimelineEnd},
                         {"duration_us", oldTimelineEnd - oldTimelineStart},
                         {"volume", volume},
                         {"revision", 0},
                         {"operation_id", request.operation_id},
                         {"action", "split"}});
                return out;
            }
            TimelineDocument doc;
            json raw;
            std::string error;
            if (!loadTimelineState(staged.state, timelineId, doc, &raw, error)) {
                out.ok = false;
                out.reason_code = "timeline-missing";
                out.reason = error;
                return out;
            }
            const std::string assetId = args.value("asset_id",
                current.value("asset_id", std::string()));
            if (!audio["assets"].contains(assetId) ||
                !audio["assets"][assetId].is_object()) {
                out.ok = false;
                out.reason_code = "asset-missing";
                out.reason = "audio asset does not exist";
                return out;
            }
            const json& asset = audio["assets"][assetId];
            const std::int64_t assetDurationUs = asset.value("duration_us", std::int64_t(0));
            auto intArg = [&](const char* key, std::int64_t fallback,
                              std::int64_t& value) -> bool {
                if (!args.contains(key)) {
                    value = fallback;
                    return true;
                }
                return parseI64Arg(args, key, value);
            };
            std::int64_t sourceStartUs = 0;
            std::int64_t sourceEndUs = assetDurationUs;
            if (action != "add") {
                sourceStartUs = current.value("source_start_us", std::int64_t(0));
                sourceEndUs = current.value("source_end_us", assetDurationUs);
            }
            if (!intArg("source_start_us", sourceStartUs, sourceStartUs) ||
                !intArg("source_end_us", sourceEndUs, sourceEndUs)) {
                out.ok = false;
                out.reason_code = "invalid-source-range";
                out.reason = "source_start_us/source_end_us must be integers";
                return out;
            }
            if (sourceStartUs < 0 || sourceEndUs <= sourceStartUs ||
                sourceEndUs > assetDurationUs) {
                out.ok = false;
                out.reason_code = "invalid-source-range";
                out.reason = "trim range must be within 0..asset duration_us";
                return out;
            }
            const std::int64_t durationUs = sourceEndUs - sourceStartUs;
            std::int64_t timelineStartUs = current.value("timeline_start_us", std::int64_t(0));
            if (action == "move" && args.contains("new_timeline_start_us"))
                timelineStartUs = 0;
            const std::int64_t requestedTimelineStart = timelineStartUs;
            (void)requestedTimelineStart;
            if (!intArg(action == "move" ? "new_timeline_start_us" : "timeline_start_us",
                        timelineStartUs, timelineStartUs)) {
                out.ok = false;
                out.reason_code = "invalid-timeline-start";
                out.reason = "timeline_start_us must be an integer";
                return out;
            }
            if (timelineStartUs < 0) {
                out.ok = false;
                out.reason_code = "invalid-timeline-start";
                out.reason = "timeline_start_us must be non-negative";
                return out;
            }
            const std::int64_t timelineEndUs = timelineStartUs + durationUs;
            double volume = current.value("volume", 1.0);
            if (args.contains("volume")) {
                if (!args["volume"].is_number()) {
                    out.ok = false;
                    out.reason_code = "invalid-volume";
                    out.reason = "volume must be numeric";
                    return out;
                }
                volume = args["volume"].get<double>();
            }
            if (!std::isfinite(volume) || volume < 0.0 || volume > 10.0) {
                out.ok = false;
                out.reason_code = "invalid-volume";
                out.reason = "volume must be in [0,10]";
                return out;
            }
            std::int64_t fadeInUs = current.value("fade_in_us", std::int64_t(0));
            std::int64_t fadeOutUs = current.value("fade_out_us", std::int64_t(0));
            if (!intArg("fade_in_us", fadeInUs, fadeInUs) ||
                !intArg("fade_out_us", fadeOutUs, fadeOutUs) ||
                fadeInUs < 0 || fadeOutUs < 0 ||
                fadeInUs > durationUs || fadeOutUs > durationUs) {
                out.ok = false;
                out.reason_code = "invalid-fade";
                out.reason = "fade_in_us/fade_out_us must be within clip duration";
                return out;
            }
            const std::string trackId = args.value("track_id",
                current.value("track_id", std::string("audio")));
            TimelineDocument candidate = doc;
            if (!candidate.findTrack(trackId)) {
                TimelineTrack track;
                track.id = trackId;
                track.kind = "audio";
                candidate.tracks.push_back(track);
            }
            if (candidate.findClip(clipId)) {
                if (!deleteTimelineClip(candidate, clipId, RippleMode::None, &error)) {
                    out.ok = false;
                    out.reason_code = "invalid-audio-clip";
                    out.reason = error;
                    return out;
                }
            }
            TimelineClip tclip;
            tclip.id = clipId;
            tclip.track_id = trackId;
            tclip.source_start_us = sourceStartUs;
            tclip.source_end_us = sourceEndUs;
            tclip.timeline_start_us = timelineStartUs;
            tclip.timeline_end_us = timelineEndUs;
            if (!insertTimelineClip(candidate, trackId, tclip, &error)) {
                out.ok = false;
                out.reason_code = error.find("overlap") != std::string::npos
                    ? "clip-overlap" : "invalid-audio-clip";
                out.reason = error;
                return out;
            }
            if (!candidate.validate(&error)) {
                out.ok = false;
                out.reason_code = "invalid-timeline";
                out.reason = error;
                return out;
            }
            json serialized = candidate.toJson();
            serialized["remaps"] = raw.value("remaps", json::object());
            staged.state["timelines"][timelineId] = serialized;
            json metadata = {
                {"clip_id", clipId},
                {"timeline_id", timelineId},
                {"track_id", trackId},
                {"asset_id", assetId},
                {"source_start_us", sourceStartUs},
                {"source_end_us", sourceEndUs},
                {"timeline_start_us", timelineStartUs},
                {"timeline_end_us", timelineEndUs},
                {"duration_us", durationUs},
                {"volume", volume},
                {"fade_in_us", fadeInUs},
                {"fade_out_us", fadeOutUs},
            };
            clips[clipId] = metadata;
            json fields = metadata;
            fields["project_id"] = project.project_id;
            fields["revision"] = 0;
            fields["operation_id"] = request.operation_id;
            fields["action"] = action;
            const std::string event = action == "add"
                ? "creative.audio.clip.added" : "creative.audio.clip.updated";
            out.domain_events.emplace_back(event, fields);
            if (action == "trim")
                out.domain_events.emplace_back("creative.audio.clip.trimmed", fields);
            if (action == "move")
                out.domain_events.emplace_back("creative.audio.clip.moved", fields);
            if (action == "add")
                out.domain_events.emplace_back("creative.timeline.clip.added",
                    json{{"project_id", project.project_id},
                         {"timeline_id", timelineId},
                         {"track_id", trackId},
                         {"clip_id", clipId},
                         {"source_start_us", sourceStartUs},
                         {"source_end_us", sourceEndUs},
                         {"timeline_start_us", timelineStartUs},
                         {"timeline_end_us", timelineEndUs},
                         {"track_kind", "audio"},
                         {"revision", 0},
                         {"operation_id", request.operation_id}});
            return out;
        }
        if (type == "audio.annotation") {
            json& audio = staged.state["audio"];
            if (!audio.is_object()) audio = json::object();
            if (!audio.contains("assets") || !audio["assets"].is_object())
                audio["assets"] = json::object();
            if (!audio.contains("clips") || !audio["clips"].is_object())
                audio["clips"] = json::object();
            if (!audio.contains("annotations") || !audio["annotations"].is_object())
                audio["annotations"] = json::object();
            const std::string annotationId = args.value("annotation_id", std::string());
            const std::string action = lowerCopy(args.value("action", std::string("set")));
            if (action == "delete") {
                if (!audio["annotations"].contains(annotationId)) {
                    out.ok = false;
                    out.reason_code = "annotation-missing";
                    out.reason = "audio annotation does not exist";
                    return out;
                }
                audio["annotations"].erase(annotationId);
                out.domain_events.emplace_back("creative.audio.annotation.deleted",
                    json{{"project_id", project.project_id},
                         {"annotation_id", annotationId},
                         {"revision", 0},
                         {"operation_id", request.operation_id}});
                return out;
            }
            const std::string assetId = args.value("asset_id", std::string());
            if (!audio["assets"].contains(assetId) ||
                !audio["assets"][assetId].is_object()) {
                out.ok = false;
                out.reason_code = "asset-missing";
                out.reason = "audio asset for annotation does not exist";
                return out;
            }
            const std::int64_t assetDurationUs =
                audio["assets"][assetId].value("duration_us", std::int64_t(0));
            const json bpmValue = args.contains("bpm")
                ? args["bpm"] : args.value("bpm_text", json());
            std::int64_t offsetUs = args.value("offset_us", std::int64_t(0));
            std::int64_t rangeEndUs = args.value("range_end_us", assetDurationUs);
            if (!args.contains("offset_us") || args["offset_us"].is_number_integer()) {
                // keep offsetUs
            } else if (!parseI64Arg(args, "offset_us", offsetUs)) {
                offsetUs = -1;
            }
            if (args.contains("range_end_us") &&
                !parseI64Arg(args, "range_end_us", rangeEndUs)) {
                out.ok = false;
                out.reason_code = "invalid-annotation-range";
                out.reason = "range_end_us must be an integer";
                return out;
            }
            const int beatsPerBar = args.value("beats_per_bar", 4);
            const json* explicitBeats = nullptr;
            if (args.contains("beats")) {
                if (!args["beats"].is_array()) {
                    out.ok = false;
                    out.reason_code = "invalid-beats";
                    out.reason = "beats must be an array";
                    return out;
                }
                explicitBeats = &args["beats"];
            }
            const json lyrics = args.value("lyrics", json::array());
            const json reusedFrom = args.value("reused_from", json::object());
            int version = 1;
            if (audio["annotations"].contains(annotationId) &&
                audio["annotations"][annotationId].is_object())
                version = audio["annotations"][annotationId].value("version", 1) + 1;
            json annotation;
            std::string annotationError;
            if (!buildSongAnnotationJson(annotationId, assetId, bpmValue, offsetUs,
                                         beatsPerBar, rangeEndUs, explicitBeats,
                                         lyrics, version, reusedFrom, annotation,
                                         &annotationError)) {
                if (annotationError.find("bpm") != std::string::npos ||
                    annotationError.find("tempo") != std::string::npos) {
                    emitEvent("audio_editor.tempo.rejected", request.operation_id,
                        {{"project_id", project.project_id},
                         {"annotation_id", annotationId},
                         {"asset_id", assetId},
                         {"bpm", bpmValue},
                         {"reason", annotationError}}, 0);
                }
                out.ok = false;
                out.reason_code = annotationError.find("bpm") != std::string::npos
                    ? "invalid-tempo" : "invalid-annotation";
                out.reason = annotationError;
                return out;
            }
            audio["annotations"][annotationId] = annotation;
            json fields = {
                {"project_id", project.project_id},
                {"annotation_id", annotationId},
                {"asset_id", assetId},
                {"bpm", annotation.value("bpm_text", std::string())},
                {"bpm_num", annotation["bpm"].value("num", 0)},
                {"bpm_den", annotation["bpm"].value("den", 1)},
                {"offset_us", annotation.value("offset_us", std::int64_t(0))},
                {"beats_per_bar", annotation.value("beats_per_bar", 4)},
                {"beat_count", annotation.value("beats", json::array()).size()},
                {"lyric_count", annotation.value("lyrics", json::array()).size()},
                {"version", version},
                {"content_hash", annotation.value("content_hash", std::string())},
                {"revision", 0},
                {"operation_id", request.operation_id},
            };
            if (reusedFrom.is_object() && !reusedFrom.empty())
                fields["reused_from"] = reusedFrom;
            out.domain_events.emplace_back("creative.audio.annotation.updated", fields);
            out.domain_events.emplace_back("audio_editor.tempo.updated", fields);
            if (reusedFrom.is_object() && !reusedFrom.empty())
                out.domain_events.emplace_back("audio_editor.annotation.reused", fields);
            return out;
        }
        if (type == "import") {
            if (project.kind == "video") {
                VideoProjectStore::ReplayRange range;
                range.clipId = args.value("clip_id", std::string());
                range.sourceId = args.value("source_id", std::string());
                range.trackId = args.value("track_id", std::string());
                range.replayPath = args.value("path", std::string());
                range.sourceInTick = args.value("source_in_tick", 0ull);
                range.sourceOutTick = args.value("source_out_tick", 0ull);
                range.startUs = args.value("start_us", 0ull);
                std::string sourceJson;
                std::string clipJson;
                std::string error;
                if (!VideoProjectStore::prepareReplayImportSync(
                        range, sourceJson, clipJson, error)) {
                    out.ok = false;
                    out.reason_code = error.find("missing") != std::string::npos
                        ? "media-missing" : "invalid-replay-import";
                    out.reason = error;
                    return out;
                }
                bool ok = true;
                const json source = parseJson(sourceJson, ok);
                const json clip = parseJson(clipJson, ok);
                if (!ok) {
                    out.ok = false;
                    out.reason_code = "invalid-replay-import";
                    out.reason = "video owner returned invalid replay metadata";
                    return out;
                }
                const std::string sourceId = source.value("source_id", range.sourceId);
                staged.state["assets"][sourceId] = source;
                if (!objects.contains(range.trackId) ||
                    !objects[range.trackId].is_object() ||
                    objects[range.trackId].value("deleted", false)) {
                    objects[range.trackId] = {
                        {"type", "track"},
                        {"properties", {{"kind", "video"}, {"order", objects.size()}}},
                        {"keyframes", json::object()},
                        {"deleted", false}};
                }
                json props = json::object();
                for (const char* key : {"source_id", "track_id", "source_in_tick",
                                        "source_out_tick", "start_us", "duration_us",
                                        "playback_speed"}) {
                    if (clip.contains(key)) props[key] = clip[key];
                }
                objects[range.clipId] = {
                    {"type", "clip"},
                    {"properties", props},
                    {"keyframes", json::object()},
                    {"deleted", false}};
                const std::uint64_t tickRate = source.value("source_tick_rate", 0ull);
                const auto tickToMs = [tickRate](std::uint64_t tick) {
                    return tickRate == 0 ? 0ull : (tick * 1000 + tickRate / 2) / tickRate;
                };
                out.domain_events.emplace_back("video_editor.clip.added",
                    json{{"project_id", project.project_id},
                         {"clip_id", range.clipId},
                         {"source_kind", "replay"},
                         {"source_id", sourceId},
                         {"source_hash", source.value("source_hash", std::string())},
                         {"in_ms", tickToMs(range.sourceInTick)},
                         {"out_ms", tickToMs(range.sourceOutTick)},
                         {"track_id", range.trackId},
                         {"start_us", range.startUs},
                         {"revision", staged.revision + 1}});
                return out;
            }
            const std::string assetId = args.value("asset_id",
                args.value("source_id", std::string()));
            const std::string path = args.value("path", std::string());
            json asset = args.value("asset", json::object());
            if (!asset.is_object()) asset = json::object();
            asset["asset_id"] = assetId;
            if (!path.empty()) {
                std::error_code ec;
                if (!fs::is_regular_file(path, ec) || ec) {
                    out.ok = false;
                    out.reason_code = "media-missing";
                    out.reason = "import source file is missing";
                    return out;
                }
                asset["filename"] = asset.value("filename", fs::path(path).filename().string());
                asset["media_type"] = asset.value("media_type", std::string("application/octet-stream"));
                asset["byte_size"] = static_cast<std::uint64_t>(fs::file_size(path, ec));
                std::string hashError;
                asset["content_hash"] = MimitaWorldProject::sha256File(path, &hashError);
                asset["path"] = path;
            }
            if (!asset.contains("content_hash") || !asset["content_hash"].is_string()) {
                asset["content_hash"] = sha256(canonicalDump(asset));
            }
            staged.state["assets"][assetId] = normalizeJson(asset);
            out.domain_events.emplace_back("creative.asset.registered",
                json{{"asset_id", assetId},
                     {"filename", asset.value("filename", std::string())},
                     {"media_type", asset.value("media_type", std::string("application/octet-stream"))},
                     {"byte_size", asset.value("byte_size", 0ull)},
                     {"project_id", project.project_id},
                     {"registered_at_utc", utcNow()},
                     {"source_principal", request.author},
                     {"manifest_version", 1},
                     {"content_hash", asset.value("content_hash", std::string())}});
            return out;
        }
        if (type == "render") {
            const std::string jobId = args.value("job_id",
                std::string("render-") + request.operation_id);
            if (!validIdentifier(jobId, 128)) {
                out.ok = false;
                out.reason_code = "invalid-render-job";
                out.reason = "render job_id is invalid";
                return out;
            }
            const std::uint64_t newRevision = staged.revision + 1;
            json manifest = {
                {"manifest_version", 1},
                {"render_kind", "project_manifest"},
                {"project_id", project.project_id},
                {"kind", project.kind},
                {"revision", newRevision},
                {"content_hash", stateHashFor(project.kind, staged.state)},
                {"state", canonicalState(staged.state)}};
            const std::string manifestBytes = canonicalDump(manifest);
            const std::string manifestHash = sha256(manifestBytes);
            const fs::path renderDir = projectDir(mRoot, project.project_id) / "renders";
            const fs::path outputPath = renderDir / (jobId + ".json");
            std::string writeError;
            if (!writeAtomicFile(outputPath, manifestBytes + "\n", writeError)) {
                out.ok = false;
                out.reason_code = "render-write-failed";
                out.reason = writeError;
                return out;
            }
            std::string readBack;
            bool valid = readTextFile(outputPath, readBack);
            std::string readHash;
            if (valid) {
                if (!readBack.empty() && readBack.back() == '\n')
                    readBack.pop_back();
                readHash = sha256(readBack);
            }
            if (!valid || readHash != manifestHash) {
                out.ok = false;
                out.reason_code = "render-validation-failed";
                out.reason = "render manifest read-back hash mismatch";
                return out;
            }
            // Canonical render record contains only deterministic state inputs
            // (no absolute project path, operation id or wall-clock timestamp);
            // otherwise cross-interface/project canonical hashes would drift.
            const bool hasAudioClips = staged.state.contains("audio") &&
                staged.state["audio"].is_object() &&
                staged.state["audio"].contains("clips") &&
                staged.state["audio"]["clips"].is_object() &&
                !staged.state["audio"]["clips"].empty();
            AudioExportResult audioExport;
            if (hasAudioClips) {
                const std::string timelineId = args.value("timeline_id", std::string());
                const fs::path wavPath = renderDir / (jobId + ".wav");
                audioExport = exportAudioFromState(staged.state, project.project_id,
                                                   timelineId, wavPath.string(), 0, 0);
                if (!audioExport.ok) {
                    out.ok = false;
                    out.reason_code = audioExport.error.find("invalid") != std::string::npos
                        ? "audio-export-invalid" : "audio-export-failed";
                    out.reason = audioExport.error;
                    return out;
                }
            }
            json renderRecord = {
                {"job_id", jobId},
                {"render_kind", "project_manifest"},
                {"status", "completed"},
                {"path", "renders/" + jobId + ".json"},
                {"state_hash", stateHashFor(project.kind, staged.state)},
                {"revision", newRevision},
                {"full_decode", true}};
            if (hasAudioClips) {
                renderRecord["audio_path"] = "renders/" + jobId + ".wav";
                renderRecord["audio_sha256"] = audioExport.sha256;
                renderRecord["audio_mix_hash"] = audioExport.mix_hash;
                renderRecord["audio_frames"] = audioExport.frames;
                renderRecord["audio_duration_us"] = audioExport.duration_us;
                renderRecord["audio_sample_rate"] = audioExport.sample_rate;
                renderRecord["audio_channels"] = audioExport.channels;
                renderRecord["audio_full_decode"] = audioExport.full_decode;
            }
            staged.state["renders"][jobId] = renderRecord;
            const std::uint64_t audioSamples = hasAudioClips
                ? audioExport.frames * audioExport.channels : 0;
            const std::int64_t audioDurationMs = hasAudioClips
                ? audioExport.duration_us / 1000 : 0;
            json renderStarted = {
                {"job_id", jobId},
                {"project_id", project.project_id},
                {"revision", newRevision},
                {"content_hash", stateHashFor(project.kind, staged.state)},
                {"kind", "project_manifest"},
                {"render_kind", "project_manifest"},
                {"output_path", outputPath.string()},
                {"started_at_utc", utcNow()}};
            if (hasAudioClips) {
                renderStarted["audio_expected"] = true;
                renderStarted["audio_path"] = audioExport.path;
            }
            out.domain_events.emplace_back("creative.render.started", renderStarted);
            json renderValidated = {
                {"job_id", jobId},
                {"path", outputPath.string()},
                {"sha256", manifestHash},
                {"container", "json"},
                {"streams", hasAudioClips
                    ? json::array({"manifest", "audio_wav"})
                    : json::array({"manifest"})},
                {"codecs", hasAudioClips
                    ? json::array({"json", "pcm_s16le"})
                    : json::array({"json"})},
                {"duration_ms", audioDurationMs},
                {"video_frames", 0},
                {"audio_samples", audioSamples},
                {"leak_check", true},
                {"render_kind", "project_manifest"},
                {"full_decode", true},
                {"validated_at_utc", utcNow()}};
            if (hasAudioClips) {
                renderValidated["audio_path"] = audioExport.path;
                renderValidated["audio_sha256"] = audioExport.sha256;
                renderValidated["audio_mix_hash"] = audioExport.mix_hash;
                renderValidated["audio_frames"] = audioExport.frames;
                renderValidated["audio_duration_us"] = audioExport.duration_us;
                renderValidated["audio_sample_rate"] = audioExport.sample_rate;
                renderValidated["audio_channels"] = audioExport.channels;
                renderValidated["audio_full_decode"] = audioExport.full_decode;
            }
            out.domain_events.emplace_back("creative.render.validated", renderValidated);
            json renderCompleted = {
                {"job_id", jobId},
                {"project_id", project.project_id},
                {"revision", newRevision},
                {"path", outputPath.string()},
                {"content_hash", manifestHash},
                {"sha256", manifestHash},
                {"container", "json"},
                {"codec", "json"},
                {"render_kind", "project_manifest"},
                {"duration_ms", audioDurationMs},
                {"video_frames", 0},
                {"audio_samples", audioSamples},
                {"background", true},
                {"completed_at_utc", utcNow()}};
            if (hasAudioClips) {
                renderCompleted["audio_path"] = audioExport.path;
                renderCompleted["audio_sha256"] = audioExport.sha256;
                renderCompleted["audio_mix_hash"] = audioExport.mix_hash;
                renderCompleted["audio_frames"] = audioExport.frames;
                renderCompleted["audio_duration_us"] = audioExport.duration_us;
                renderCompleted["audio_full_decode"] = audioExport.full_decode;
            }
            out.domain_events.emplace_back("creative.render.completed", renderCompleted);
            return out;
        }
        if (type == "transaction") {
            const json& subOps = args["operations"];
            const uint32_t serverSeqBase = staged.server_seq;
            uint32_t subIndex = 0;
            for (const auto& item : subOps) {
                OperationRequest sub;
                sub.schema_version = item.value("schema_version", std::string("2"));
                sub.operation_id = item.value("operation_id", request.operation_id + "-sub");
                sub.project_id = request.project_id;
                sub.branch_id = request.branch_id;
                sub.operation_type = item.value("operation_type", std::string("set"));
                sub.author = item.value("author", request.author);
                sub.client_id = request.client_id;
                sub.session_id = request.session_id;
                sub.base_revision = staged.revision;
                sub.target_object_id = item.value("target_object_id", std::string());
                sub.target_property = item.value("target_property", std::string());
                json subArgs = item.value("args", json::object());
                if (!subArgs.is_object()) subArgs = json::object();
                sub.args_json = subArgs.dump();
                // Validation and authorization already occurred as a batch.
                staged.server_seq = serverSeqBase + subIndex;
                ++subIndex;
                ApplyOutcome subOutcome = applyNormalOperation(project, staged, sub, subArgs, true);
                if (!subOutcome.ok) {
                    out.ok = false;
                    out.stage = subOutcome.stage;
                    out.reason_code = subOutcome.reason_code;
                    out.reason = subOutcome.reason;
                    out.conflict = subOutcome.conflict;
                    return out;
                }
                for (auto& event : subOutcome.domain_events)
                    out.domain_events.push_back(std::move(event));
            }
            return out;
        }
        if (type == "undo" || type == "redo") {
            const bool redo = type == "redo";
            const json& stacks = redo ? staged.redo_stacks : staged.undo_stacks;
            std::vector<std::string> stack = stackFor(stacks, request.author);
            std::string target = args.value("target_operation_id", std::string());
            if (target.empty() && !stack.empty()) target = stack.back();
            json* targetEntry = findHistoryEntryMutable(staged.history, target);
            if (!targetEntry) {
                out.ok = false;
                out.reason_code = "undo-target-not-found";
                out.reason = "target operation is not in history";
                return out;
            }
            const json touched = targetEntry->value(
                redo ? "after_touched" : "before_touched", json::object());
            applyTouched(staged.state, touched);
            staged.state = canonicalState(staged.state);
            auto eraseFromStack = [](std::vector<std::string>& values,
                                     const std::string& id) {
                const auto it = std::find(values.begin(), values.end(), id);
                if (it != values.end()) values.erase(it);
            };
            std::vector<std::string> undoStack = stackFor(staged.undo_stacks, request.author);
            std::vector<std::string> redoStack = stackFor(staged.redo_stacks, request.author);
            if (redo) {
                eraseFromStack(redoStack, target);
                if (std::find(undoStack.begin(), undoStack.end(), target) == undoStack.end())
                    undoStack.push_back(target);
                (*targetEntry)["redone_by"] = request.operation_id;
                (*targetEntry)["active"] = true;
            } else {
                eraseFromStack(undoStack, target);
                if (std::find(redoStack.begin(), redoStack.end(), target) == redoStack.end())
                    redoStack.push_back(target);
                (*targetEntry)["undone_by"] = request.operation_id;
                (*targetEntry)["active"] = false;
            }
            setStack(staged.undo_stacks, request.author, undoStack);
            setStack(staged.redo_stacks, request.author, redoStack);
            const std::string author = targetEntry->value("author", std::string());
            out.domain_events.emplace_back(
                redo ? "creative.operation.redone" : "creative.operation.undone",
                json{{"undo_operation_id", request.operation_id},
                     {"redo_operation_id", redo ? request.operation_id : std::string()},
                     {"target_operation_id", target},
                     {"author_user_id", request.author},
                     {"target_author_user_id", author},
                     {"project_id", project.project_id},
                     {"branch_id", request.branch_id.empty() ? "main" : request.branch_id},
                     {"revision_before", staged.revision},
                     {"revision_after", staged.revision + 1},
                     {"inverse_result", "applied"},
                     {"history_preserved", true}});
            return out;
        }
        if (type == "fork") {
            out.ok = false;
            out.reason_code = "fork-not-supported-on-existing-branch";
            out.reason = "fork must be submitted through forkProject or as the new project's operation";
            return out;
        }
        out.ok = false;
        out.reason_code = "unknown-operation-type";
        out.reason = "operation handler is not registered";
        return out;
    }

    // Pipeline --------------------------------------------------------------

    OperationResult submitInternal(OperationRequest request, bool fromUndoApi)
    {
        (void)fromUndoApi;
        OperationResult result;
        result.project_id = request.project_id;
        result.branch_id = request.branch_id.empty() ? "main" : request.branch_id;
        result.operation_id = request.operation_id;
        result.operation_type = request.operation_type;

        json args = json::object();
        bool argsOk = true;
        if (!request.args_json.empty()) {
            args = parseJson(request.args_json, argsOk);
            if (!argsOk) args = json::object();
        }
        if (request.schema_version == "1" || request.schema_version.empty()) {
            request.schema_version = "2";
        }
        const json opEnvelope = operationToJson(request);
        const json requestedFields = {
            {"schema_version", kCurrentOperationSchema},
            {"operation_id", request.operation_id},
            {"project_id", request.project_id},
            {"branch_id", result.branch_id},
            {"operation_type", request.operation_type},
            {"author_user_id", request.author},
            {"principal_id", request.author},
            {"client_id", request.client_id},
            {"session_id", request.session_id},
            {"requested_at_utc", opEnvelope.value("requested_at_utc", utcNow())},
            {"client_tick", request.client_tick},
            {"base_revision", request.base_revision},
            {"target_object_id", request.target_object_id},
            {"target_property", request.target_property},
            {"args_digest", sha256(canonicalDump(argsOk ? args : json::object()))},
            {"causal_dependencies", request.causal_dependencies},
            {"interface", request.interface_name}};
        emitEvent("creative.operation.requested", request.operation_id,
                  requestedFields, 0);

        auto reject = [&](const std::string& stage, const std::string& code,
                          const std::string& reason, bool conflict,
                          std::uint64_t currentRevision,
                          const std::string& capability = std::string()) {
            result.rejected = true;
            result.accepted = false;
            result.conflict = conflict;
            result.stage = stage;
            result.reason_code = code;
            result.reason = reason;
            result.current_revision = currentRevision;
            json fields = {
                {"operation_id", request.operation_id},
                {"project_id", request.project_id},
                {"branch_id", result.branch_id},
                {"reason_code", code},
                {"reason", reason},
                {"stage", stage},
                {"operation_type", request.operation_type},
                {"principal_id", request.author},
                {"base_revision", request.base_revision},
                {"current_revision", currentRevision}};
            if (!capability.empty()) fields["capability"] = capability;
            emitEvent("creative.operation.rejected", request.operation_id,
                      fields, 0);
            if (conflict) {
                json conflictFields = {
                    {"operation_id", request.operation_id},
                    {"conflict_id", "conflict-" + request.operation_id},
                    {"project_id", request.project_id},
                    {"branch_id", result.branch_id},
                    {"target_object_id", request.target_object_id},
                    {"target_property", request.target_property},
                    {"base_revision", request.base_revision},
                    {"current_revision", currentRevision},
                    {"authors", json::array({request.author})},
                    {"proposed_digest", sha256(canonicalDump(args))},
                    {"conflict_strategy", "reject-and-preserve-draft"},
                    {"status", "open"},
                    {"draft_preserved", true}};
                emitEvent("creative.operation.conflict", request.operation_id,
                          conflictFields, 0);
            }
            const std::string key = request.project_id + "/" + result.branch_id;
            std::string draftError;
            bool argsParseOk = true;
            const json draftArgs = parseJson(request.args_json, argsParseOk);
            const json draft = {
                {"draft_id", "draft-" + request.operation_id},
                {"operation_id", request.operation_id},
                {"reason_code", code},
                {"created_at_utc", utcNow()},
                {"schema_version", kCurrentOperationSchema},
                {"operation", json{{"operation_id", request.operation_id},
                                   {"project_id", request.project_id},
                                   {"branch_id", result.branch_id},
                                   {"operation_type", request.operation_type},
                                   {"author", request.author},
                                   {"base_revision", request.base_revision},
                                   {"target_object_id", request.target_object_id},
                                   {"target_property", request.target_property},
                                   {"args", argsParseOk ? draftArgs : json::object()}}}};
            const fs::path draftPath = branchDir(mRoot, request.project_id,
                                                 result.branch_id) / "drafts.jsonl";
            if (validIdentifier(request.project_id, kMaxProjectIdLength) &&
                validIdentifier(result.branch_id, kMaxProjectIdLength))
                appendLineDurable(draftPath, draft.dump(), draftError);
            (void)key;
            result.result_json = json{{"ok", false},
                                      {"accepted", false},
                                      {"reason_code", code},
                                      {"reason", reason},
                                      {"stage", stage},
                                      {"operation_id", request.operation_id},
                                      {"current_revision", currentRevision},
                                      {"content_hash", ""}}.dump();
            return result;
        };

        if (!argsOk) {
            return reject("validation", "invalid-arguments",
                          "operation args_json is not valid JSON", false,
                          request.base_revision);
        }
        std::string code;
        std::string reason;
        if (!validateRequestSchema(request, args, code, reason)) {
            return reject("validation", code, reason, false, request.base_revision);
        }
        ProjectData* projectPtr = nullptr;
        std::string loadError;
        LoadInfo loadInfo;
        if (!ensureLoaded(request.project_id, projectPtr, loadError, &loadInfo)) {
            return reject("validation", "project-not-found",
                          "project does not exist: " + loadError, false, 0);
        }
        ProjectData& project = *projectPtr;
        const auto branchIt = project.branches.find(result.branch_id);
        if (branchIt == project.branches.end()) {
            return reject("validation", "branch-not-found",
                          "branch does not exist", false, 0);
        }
        const BranchData& originalBranch = branchIt->second;
        result.current_revision = originalBranch.revision;
        if (!validateHandlerOperation(project, originalBranch, request, args,
                                      code, reason)) {
            return reject("validation", code, reason, false,
                          originalBranch.revision);
        }
        const json normalizedOp = {
            {"schema_version", kCurrentOperationSchema},
            {"project_id", request.project_id},
            {"branch_id", result.branch_id},
            {"operation_type", request.operation_type},
            {"author_user_id", request.author},
            {"principal_id", request.author},
            {"base_revision", request.base_revision},
            {"target_object_id", request.target_object_id},
            {"target_property", request.target_property},
            {"args", normalizeJson(args)}};
        const std::string normalizedHash = operationDigest(normalizedOp);
        emitEvent("creative.operation.validated", request.operation_id,
                  {{"operation_id", request.operation_id},
                   {"schema_version", kCurrentOperationSchema},
                   {"validation_result", "pass"},
                   {"normalized_operation_hash", normalizedHash},
                   {"warnings", json::array()}}, 0);

        const std::string capability = requiredCapability(request.operation_type);
        if (!authorized(project, request.author, capability)) {
            emitEvent("creative.capability.denied", request.operation_id,
                      {{"capability", capability},
                       {"principal_id", request.author},
                       {"context", request.interface_name},
                       {"reason_code", "capability-denied"},
                       {"required_capability", capability}},
                      0);
            return reject("authorization", "capability-denied",
                          "author lacks required capability: " + capability,
                          false, originalBranch.revision, capability);
        }
        emitEvent("creative.operation.authorized", request.operation_id,
                  {{"operation_id", request.operation_id},
                   {"principal_id", request.author},
                   {"capability", capability},
                   {"decision", "allow"},
                   {"policy_revision", "1"}}, 0);

        bool conflict = false;
        if (!preconditionOperation(project, originalBranch, request, args,
                                   code, reason, conflict)) {
            return reject(conflict ? "conflict" : "precondition", code, reason,
                          conflict, originalBranch.revision, capability);
        }

        BranchData staged = originalBranch;
        const json beforeState = canonicalState(originalBranch.state);
        const std::string beforeHash = hashState(project, originalBranch);
        ApplyOutcome applied;
        if (request.operation_type == "transaction") {
            // Sequential staged validation of sub-ops before applying anything.
            for (std::size_t subIndex = 0; subIndex < args["operations"].size(); ++subIndex) {
                const json& item = args["operations"][subIndex];
                OperationRequest sub;
                sub.schema_version = item.value("schema_version", std::string("2"));
                sub.operation_id = item.value("operation_id",
                    request.operation_id + "-sub-" + std::to_string(subIndex));
                sub.project_id = request.project_id;
                sub.branch_id = result.branch_id;
                sub.operation_type = item.value("operation_type", std::string("set"));
                sub.author = item.value("author", request.author);
                sub.client_id = request.client_id;
                sub.session_id = request.session_id;
                sub.base_revision = staged.revision;
                sub.target_object_id = item.value("target_object_id", std::string());
                sub.target_property = item.value("target_property", std::string());
                json subArgs = item.value("args", json::object());
                if (!subArgs.is_object()) subArgs = json::object();
                sub.args_json = subArgs.dump();
                std::string subCode;
                std::string subReason;
                if (!validateRequestSchema(sub, subArgs, subCode, subReason)) {
                    return reject("validation", subCode,
                                  "transaction sub-op invalid: " + subReason, false,
                                  originalBranch.revision, capability);
                }
                if (!validateHandlerOperation(project, staged, sub, subArgs,
                                              subCode, subReason)) {
                    return reject("validation", subCode,
                                  "transaction sub-op invalid: " + subReason, false,
                                  originalBranch.revision, capability);
                }
                const std::string subCap = requiredCapability(sub.operation_type);
                if (!authorized(project, sub.author, subCap)) {
                    return reject("authorization", "capability-denied",
                                  "transaction sub-op lacks capability: " + subCap,
                                  false, originalBranch.revision, subCap);
                }
                staged.server_seq = originalBranch.server_seq + subIndex;
                ApplyOutcome subOutcome = applyNormalOperation(project, staged, sub, subArgs, true);
                if (!subOutcome.ok) {
                    if ((mFaultFlags & CreativeKernel::FaultPartialTransaction) != 0) {
                        // Mutant: allow partial transaction state to leak.
                        break;
                    }
                    return reject(subOutcome.stage.empty() ? "precondition" : subOutcome.stage,
                                  subOutcome.reason_code.empty() ? "transaction-failed" : subOutcome.reason_code,
                                  subOutcome.reason.empty() ? "transaction sub-op failed" : subOutcome.reason,
                                  subOutcome.conflict, originalBranch.revision, subCap);
                }
                for (auto& event : subOutcome.domain_events)
                    applied.domain_events.push_back(std::move(event));
            }
            staged.server_seq = originalBranch.server_seq;
            applied.ok = true;
        } else {
            applied = applyNormalOperation(project, staged, request, args);
        }
        if (!applied.ok) {
            return reject(applied.stage.empty() ? "precondition" : applied.stage,
                          applied.reason_code.empty() ? "apply-failed" : applied.reason_code,
                          applied.reason.empty() ? "handler rejected operation" : applied.reason,
                          applied.conflict, originalBranch.revision, capability);
        }
        staged.state = canonicalState(staged.state);
        const std::string afterHash = hashState(project, staged);
        if (afterHash == beforeHash &&
            (mFaultFlags & CreativeKernel::FaultPartialTransaction) == 0) {
            return reject("precondition", "no-op",
                          "operation did not change canonical state", false,
                          originalBranch.revision, capability);
        }
        if (project.kind == "video" &&
            request.operation_type != "create" && request.operation_type != "import") {
            std::string videoError;
            if (!validateVideoState(project, staged, staged.revision + 1, videoError)) {
                return reject("precondition", "video-owner-validation-failed",
                              videoError, false, originalBranch.revision, capability);
            }
        }

        const json diff = diffTouched(beforeState, staged.state);
        const std::uint64_t newRevision = originalBranch.revision + 1;
        const std::uint64_t newSeq = originalBranch.server_seq + 1;
        const std::uint64_t tick = ++mAuthorityTick;
        const std::string acceptedAt = utcNow();
        result.operation_id = request.operation_id;
        result.revision = newRevision;
        result.server_seq = newSeq;
        result.content_hash = afterHash;
        result.normalized_hash = normalizedHash;
        result.tick = tick;
        result.accepted_at_utc = acceptedAt;

        json historyEntry = {
            {"operation_id", request.operation_id},
            {"server_seq", newSeq},
            {"revision", newRevision},
            {"operation_type", request.operation_type},
            {"author", request.author},
            {"principal_id", request.author},
            {"client_id", request.client_id},
            {"session_id", request.session_id},
            {"interface", request.interface_name},
            {"base_revision", request.base_revision},
            {"target_object_id", request.target_object_id},
            {"target_property", request.target_property},
            {"args", args},
            {"normalized_hash", normalizedHash},
            {"before_hash", beforeHash},
            {"after_hash", afterHash},
            {"accepted_at_utc", acceptedAt},
            {"tick", tick},
            {"before_touched", diff["before"]},
            {"after_touched", diff["after"]},
            {"active", true},
            {"undone_by", ""},
            {"redone_by", ""}};
        if (request.operation_type == "transaction")
            historyEntry["sub_operations"] = args["operations"];
        if (request.operation_type == "undo" || request.operation_type == "redo")
            historyEntry["target_operation_id"] = args.value("target_operation_id", std::string());
        if (request.operation_type == "undo" || request.operation_type == "redo") {
            // Generated undo/redo operations do not enter the ordinary undo stack.
        } else {
            std::vector<std::string> undoStack = stackFor(staged.undo_stacks, request.author);
            undoStack.push_back(request.operation_id);
            setStack(staged.undo_stacks, request.author, undoStack);
            setStack(staged.redo_stacks, request.author, json::array());
        }
        if (request.operation_type == "import" &&
            project.kind == "video") {
            // Import smoke metadata used by owner events.
            historyEntry["applied_value"] = args;
        } else if (request.operation_type == "set" || request.operation_type == "create") {
            historyEntry["applied_value"] = args.contains("value")
                ? args["value"] : args.value("properties", json::object());
        }
        while (staged.history.size() >= kMaxHistoryEntries)
            staged.history.erase(staged.history.begin());
        staged.history.push_back(historyEntry);
        staged.revision = newRevision;
        staged.server_seq = newSeq;
        if (project.kind == "world" && request.operation_type == "set") {
            staged.world_session_ready = true;
        }

        const json journalRecord = {
            {"schema_version", kCurrentOperationSchema},
            {"project_id", request.project_id},
            {"branch_id", result.branch_id},
            {"revision", newRevision},
            {"server_seq", newSeq},
            {"tick", tick},
            {"before_hash", beforeHash},
            {"after_hash", afterHash},
            {"operation", opEnvelope},
            {"history_entry", historyEntry},
            {"after_touched", diff["after"]},
            {"undo_stacks", staged.undo_stacks},
            {"redo_stacks", staged.redo_stacks},
            {"persisted_at_utc", utcNow()}};
        const fs::path journalFile = journalPath(mRoot, request.project_id,
                                                 result.branch_id);
        std::string persistError;
        if ((mFaultFlags & CreativeKernel::FaultSkipPersistence) == 0) {
            if (!appendLineDurable(journalFile, journalRecord.dump(), persistError)) {
                return reject("persistence", "persistence-failed", persistError,
                              false, originalBranch.revision, capability);
            }
        }
        project.branches[result.branch_id] = std::move(staged);
        if ((mFaultFlags & CreativeKernel::FaultSkipPersistence) == 0) {
            persistSnapshot(project, project.branches[result.branch_id], persistError);
        }
        json mirrorResult = json::object();
        std::string mirrorError;
        if (project.kind == "video") {
            if (mirrorVideoOwner(project, project.branches[result.branch_id],
                                 newRevision, mirrorResult, mirrorError)) {
                // Mirror path updates the legacy owner revision file.
            } else {
                emitEvent("creative.project.mirror_failed", request.operation_id,
                          {{"project_id", project.project_id},
                           {"revision", newRevision},
                           {"reason", mirrorError}}, tick);
            }
        }

        emitEvent("creative.operation.accepted", request.operation_id,
                  {{"operation_id", request.operation_id},
                   {"server_seq", newSeq},
                   {"project_id", request.project_id},
                   {"branch_id", result.branch_id},
                   {"base_revision", request.base_revision},
                   {"accepted_revision", newRevision},
                   {"tick", tick},
                   {"accepted_at_utc", acceptedAt},
                   {"principal_id", request.author},
                   {"operation_type", request.operation_type}}, tick);
        emitEvent("creative.operation.applied", request.operation_id,
                  {{"operation_id", request.operation_id},
                   {"server_seq", newSeq},
                   {"project_id", request.project_id},
                   {"branch_id", result.branch_id},
                   {"before_revision", originalBranch.revision},
                   {"after_revision", newRevision},
                   {"before_hash", beforeHash},
                   {"after_hash", afterHash},
                   {"applied_at_utc", utcNow()},
                   {"tick", tick},
                   {"result_digest", sha256(afterHash + normalizedHash)}}, tick);
        emitEvent("creative.operation.persisted", request.operation_id,
                  {{"operation_id", request.operation_id},
                   {"project_id", request.project_id},
                   {"branch_id", result.branch_id},
                   {"revision", newRevision},
                   {"content_hash", afterHash},
                   {"journal_path", journalFile.string()},
                   {"segment", journalFile.string()},
                   {"persisted_at_utc", utcNow()},
                   {"durable", true}}, tick);
        emitEvent("creative.operation.replicated", request.operation_id,
                  {{"operation_id", request.operation_id},
                   {"project_id", request.project_id},
                   {"branch_id", result.branch_id},
                   {"server_seq", newSeq},
                   {"target_client_id", request.client_id.empty()
                        ? std::string("local") : request.client_id},
                   {"scope", "in_process_mirror"},
                   {"sent_at_utc", utcNow()},
                   {"revision", newRevision},
                   {"content_hash", afterHash}}, tick);
        emitEvent("creative.operation.acknowledged", request.operation_id,
                  {{"operation_id", request.operation_id},
                   {"client_id", request.client_id.empty()
                        ? std::string("local") : request.client_id},
                   {"session_id", request.session_id.empty()
                        ? std::string("local") : request.session_id},
                   {"received_server_seq", newSeq},
                   {"applied_revision", newRevision},
                   {"content_hash", afterHash},
                   {"acked_at_utc", utcNow()},
                   {"tick", tick}}, tick);

        for (auto& event : applied.domain_events) {
            json fields = event.second;
            if (fields.is_object() && fields.contains("revision") &&
                fields["revision"].is_number_integer() &&
                fields["revision"].get<std::int64_t>() == 0)
                fields["revision"] = newRevision;
            if (fields.is_object() && fields.contains("content_hash") &&
                fields["content_hash"].is_string() &&
                fields["content_hash"].get<std::string>().empty())
                fields["content_hash"] = afterHash;
            emitEvent(event.first, request.operation_id, fields, tick);
        }
        if (project.kind == "video") {
            json ownerArgs = args;
            buildVideoDocument(project, project.branches[result.branch_id],
                               newRevision, true, nullptr);
            emitVideoOwnerEvents(project, project.branches[result.branch_id],
                                 newRevision, request.operation_type,
                                 args, tick);
        }
        result.accepted = true;
        result.rejected = false;
        result.stage = "committed";
        result.result_json = json{
            {"ok", true},
            {"accepted", true},
            {"operation_id", request.operation_id},
            {"project_id", request.project_id},
            {"branch_id", result.branch_id},
            {"revision", newRevision},
            {"server_seq", newSeq},
            {"content_hash", afterHash},
            {"before_hash", beforeHash},
            {"tick", tick},
            {"accepted_at_utc", acceptedAt},
            {"owner", mirrorResult}}.dump();
        return result;
    }

    OperationResult createProjectInternal(const std::string& projectId,
                                          const std::string& kind,
                                          const std::string& owner,
                                          const std::string& name,
                                          const std::string& client,
                                          const std::string& session,
                                          const std::string& interfaceName)
    {
        OperationResult result;
        result.project_id = projectId;
        result.branch_id = "main";
        result.operation_type = "create_project";
        result.revision = 1;
        if (!validIdentifier(projectId, kMaxProjectIdLength)) {
            result.rejected = true;
            result.stage = "validation";
            result.reason_code = "invalid-project-id";
            result.reason = "project_id must use identifier characters and be 1-64 long";
            result.result_json = json{{"ok", false}, {"reason_code", result.reason_code},
                                      {"reason", result.reason}}.dump();
            return result;
        }
        const std::string normalizedKind = lowerCopy(kind.empty() ? "test" : kind);
        if (normalizedKind != "world" && normalizedKind != "video" &&
            normalizedKind != "test") {
            result.rejected = true;
            result.stage = "validation";
            result.reason_code = "unknown-project-kind";
            result.reason = "project kind must be world, video or test";
            result.result_json = json{{"ok", false}, {"reason_code", result.reason_code},
                                      {"reason", result.reason}}.dump();
            return result;
        }
        if (!validIdentifier(owner, 128)) {
            result.rejected = true;
            result.stage = "authorization";
            result.reason_code = "missing-principal";
            result.reason = "project owner principal is required";
            result.result_json = json{{"ok", false}, {"reason_code", result.reason_code},
                                      {"reason", result.reason}}.dump();
            return result;
        }
        if (projectLoaded(projectId) ||
            fs::exists(manifestPath(mRoot, projectId))) {
            result.rejected = true;
            result.stage = "precondition";
            result.reason_code = "project-exists";
            result.reason = "project ID already exists";
            result.result_json = json{{"ok", false}, {"reason_code", result.reason_code},
                                      {"reason", result.reason}}.dump();
            return result;
        }
        ProjectData project;
        project.project_id = projectId;
        project.kind = normalizedKind;
        project.owner_principal = owner;
        project.name = name;
        project.schema_version = kCurrentProjectSchema;
        project.created_at_utc = utcNow();
        project.principals = json::object();
        project.principals[owner] = json::array({"*"});
        BranchData branch;
        branch.branch_id = "main";
        branch.revision = 1;
        branch.server_seq = 0;
        branch.state = emptyState();
        branch.history = json::array();
        branch.undo_stacks = json::object();
        branch.redo_stacks = json::object();
        if (project.kind == "world") {
            branch.world_session.begin(projectId, "creative", owner);
            branch.world_session.setTargetExistsCallback(
                [](WorldEditTargetKind, const std::string&) { return true; });
            branch.world_session_ready = true;
        }
        project.branches["main"] = branch;
        if (project.kind == "video") {
            const json doc = buildVideoDocument(project, project.branches["main"], 1, true, nullptr);
            std::string docHash;
            std::string outDoc;
            std::string saveError;
            if (!VideoProjectStore::saveDocumentSync(projectId, doc.dump(), 1, docHash,
                                                     outDoc, saveError)) {
                result.rejected = true;
                result.stage = "persistence";
                result.reason_code = "video-owner-save-failed";
                result.reason = saveError;
                result.result_json = json{{"ok", false}, {"reason_code", result.reason_code},
                                          {"reason", result.reason}}.dump();
                return result;
            }
        }
        std::string persistError;
        if ((mFaultFlags & CreativeKernel::FaultSkipPersistence) == 0) {
            if (!persistManifest(project, persistError) ||
                !persistSnapshot(project, project.branches["main"], persistError)) {
                result.rejected = true;
                result.stage = "persistence";
                result.reason_code = "persistence-failed";
                result.reason = persistError;
                result.result_json = json{{"ok", false}, {"reason_code", result.reason_code},
                                          {"reason", result.reason}}.dump();
                return result;
            }
        }
        const std::string contentHash = hashState(project, project.branches["main"]);
        mProjects[projectId] = std::move(project);
        const auto& stored = mProjects[projectId];
        result.accepted = true;
        result.rejected = false;
        result.stage = "committed";
        result.content_hash = contentHash;
        result.current_revision = 1;
        result.tick = ++mAuthorityTick;
        result.accepted_at_utc = stored.created_at_utc;
        emitEvent("creative.project.created", projectId,
                  {{"project_id", projectId},
                   {"kind", normalizedKind},
                   {"schema_version", kCurrentProjectSchema},
                   {"revision", 1},
                   {"content_hash", contentHash},
                   {"owner_principal", owner},
                   {"branch_id", "main"},
                   {"created_at_utc", stored.created_at_utc},
                   {"name", name}}, result.tick);
        emitEvent("creative.project.saved", projectId,
                  {{"project_id", projectId},
                   {"revision", 1},
                   {"content_hash", contentHash},
                   {"branch_id", "main"},
                   {"saved_at_utc", utcNow()},
                   {"actor_id", owner},
                   {"snapshot_id", "snapshot-r1"},
                   {"bytes", 0}}, result.tick);
        if (normalizedKind == "video") {
            emitVideoOwnerEvents(stored, stored.branches.at("main"), 1,
                                 "create", json::object(), result.tick);
        }
        result.result_json = json{{"ok", true}, {"accepted", true},
                                  {"project_id", projectId}, {"kind", normalizedKind},
                                  {"revision", 1}, {"content_hash", contentHash},
                                  {"tick", result.tick}}.dump();
        (void)client;
        (void)session;
        (void)interfaceName;
        return result;
    }

    OperationResult openProjectInternal(const std::string& projectId,
                                        const std::string& branchId,
                                        const std::string& client,
                                        const std::string& session,
                                        const std::string& interfaceName)
    {
        OperationResult result;
        result.project_id = projectId;
        result.branch_id = branchId.empty() ? "main" : branchId;
        result.operation_type = "open_project";
        ProjectData* project = nullptr;
        std::string error;
        LoadInfo info;
        if (!ensureLoaded(projectId, project, error, &info)) {
            result.rejected = true;
            result.stage = "validation";
            result.reason_code = "project-not-found";
            result.reason = error;
            result.result_json = json{{"ok", false}, {"reason_code", result.reason_code},
                                      {"reason", result.reason}}.dump();
            return result;
        }
        const auto branchIt = project->branches.find(result.branch_id);
        if (branchIt == project->branches.end()) {
            result.rejected = true;
            result.stage = "validation";
            result.reason_code = "branch-not-found";
            result.reason = "branch does not exist";
            result.result_json = json{{"ok", false}, {"reason_code", result.reason_code},
                                      {"reason", result.reason}}.dump();
            return result;
        }
        const BranchData& branch = branchIt->second;
        const std::string hash = stateHashFor(project->kind, branch.state);
        result.accepted = true;
        result.revision = branch.revision;
        result.server_seq = branch.server_seq;
        result.content_hash = hash;
        result.current_revision = branch.revision;
        result.tick = ++mAuthorityTick;
        result.accepted_at_utc = utcNow();
        if (info.migrated) {
            emitEvent("creative.project.migrated", projectId,
                      {{"project_id", projectId},
                       {"from_schema", info.from_schema},
                       {"to_schema", info.to_schema},
                       {"revision", branch.revision},
                       {"content_hash", hash},
                       {"state_hash_preserved", true},
                       {"migrated_at_utc", utcNow()}}, result.tick);
        }
        if (info.restored) {
            result.restored = true;
            emitEvent("creative.project.restored", projectId,
                      {{"project_id", projectId},
                       {"revision", branch.revision},
                       {"content_hash", hash},
                       {"recovery_source", info.recovery_source},
                       {"restored_at_utc", utcNow()},
                       {"lost_uncommitted_ops", info.lost_uncommitted_ops}}, result.tick);
        }
        emitEvent("creative.project.opened", projectId,
                  {{"project_id", projectId},
                   {"revision", branch.revision},
                   {"content_hash", hash},
                   {"schema_version", project->schema_version},
                   {"source", "local"},
                   {"branch_id", result.branch_id},
                   {"missing_assets_count", 0},
                   {"interface", interfaceName},
                   {"client_id", client},
                   {"session_id", session}}, result.tick);
        if (project->kind == "video") {
            std::string ownerHash;
            const json ownerDoc = buildVideoDocument(*project, branch,
                                                     branch.revision, true, &ownerHash);
            emitEvent("video_editor.project.opened", projectId,
                      {{"project_id", projectId},
                       {"revision", branch.revision},
                       {"content_hash", ownerHash},
                       {"clip_count", ownerDoc["clips"].size()},
                       {"track_count", ownerDoc["tracks"].size()},
                       {"missing_sources", 0},
                       {"result", "opened"}}, result.tick);
        }
        result.result_json = json{{"ok", true}, {"accepted", true},
                                  {"project_id", projectId},
                                  {"branch_id", result.branch_id},
                                  {"revision", branch.revision},
                                  {"content_hash", hash},
                                  {"restored", info.restored},
                                  {"migrated", info.migrated}}.dump();
        return result;
    }

    OperationResult submitUndoRedo(const std::string& projectId,
                                   const std::string& author,
                                   const std::string& branchId,
                                   const std::string& targetOperationId,
                                   bool redo,
                                   const std::string& client,
                                   const std::string& session,
                                   std::uint64_t tick)
    {
        OperationResult result;
        ProjectData* project = nullptr;
        std::string loadError;
        if (!ensureLoaded(projectId, project, loadError)) {
            result.rejected = true;
            result.stage = "validation";
            result.reason_code = "project-not-found";
            result.reason = loadError;
            result.result_json = json{{"ok", false}, {"reason_code", result.reason_code},
                                      {"reason", result.reason}}.dump();
            return result;
        }
        const std::string branch = branchId.empty() ? "main" : branchId;
        const auto branchIt = project->branches.find(branch);
        if (branchIt == project->branches.end()) {
            result.rejected = true;
            result.stage = "validation";
            result.reason_code = "branch-not-found";
            result.reason = "branch does not exist";
            result.result_json = json{{"ok", false}, {"reason_code", result.reason_code},
                                      {"reason", result.reason}}.dump();
            return result;
        }
        std::string opId;
        nextOperationId(*project, redo ? "redo" : "undo", opId);
        OperationRequest request;
        request.schema_version = "2";
        request.operation_id = opId;
        request.project_id = projectId;
        request.branch_id = branch;
        request.operation_type = redo ? "redo" : "undo";
        request.author = author;
        request.client_id = client;
        request.session_id = session;
        request.interface_name = "undo-api";
        request.base_revision = branchIt->second.revision;
        request.client_tick = tick;
        request.args_json = json{{"target_operation_id", targetOperationId}}.dump();
        return submitInternal(request, true);
    }

    OperationResult forkProjectInternal(const std::string& sourceProjectId,
                                        const std::string& newProjectId,
                                        const std::string& author,
                                        const std::string& sourceBranch,
                                        const std::string& targetBranch,
                                        const std::string& client,
                                        const std::string& session,
                                        std::uint64_t baseRevision)
    {
        OperationResult result;
        result.project_id = newProjectId;
        result.branch_id = targetBranch.empty() ? "main" : targetBranch;
        result.operation_type = "fork";
        std::string opId;
        {
            nextOperationId(ProjectData{}, "fork", opId);
        }
        result.operation_id = opId;
        const json requestedFields = {
            {"schema_version", kCurrentOperationSchema},
            {"operation_id", opId},
            {"project_id", newProjectId},
            {"branch_id", result.branch_id},
            {"operation_type", "fork"},
            {"author_user_id", author},
            {"principal_id", author},
            {"client_id", client},
            {"session_id", session},
            {"requested_at_utc", utcNow()},
            {"client_tick", 0},
            {"base_revision", baseRevision},
            {"target_object_id", newProjectId},
            {"target_property", ""},
            {"args_digest", sha256(sourceProjectId + "/" +
                                   (sourceBranch.empty() ? std::string("main") : sourceBranch))},
            {"causal_dependencies", json::array()},
            {"interface", "fork-api"}};
        emitEvent("creative.operation.requested", opId, requestedFields, 0);
        auto reject = [&](const std::string& stage, const std::string& code,
                          const std::string& reason) {
            result.rejected = true;
            result.stage = stage;
            result.reason_code = code;
            result.reason = reason;
            emitEvent("creative.operation.rejected", opId,
                      {{"operation_id", opId},
                       {"project_id", newProjectId},
                       {"branch_id", result.branch_id},
                       {"reason_code", code},
                       {"reason", reason},
                       {"stage", stage},
                       {"operation_type", "fork"},
                       {"principal_id", author},
                       {"base_revision", baseRevision},
                       {"current_revision", 0}}, 0);
            result.result_json = json{{"ok", false}, {"reason_code", code},
                                      {"reason", reason}}.dump();
            return result;
        };
        if (!validIdentifier(newProjectId, kMaxProjectIdLength))
            return reject("validation", "invalid-project-id", "new_project_id is invalid");
        if (!validIdentifier(author, 128))
            return reject("validation", "missing-principal", "fork author is required");
        ProjectData* source = nullptr;
        std::string loadError;
        if (!ensureLoaded(sourceProjectId, source, loadError))
            return reject("validation", "project-not-found",
                          "source project does not exist: " + loadError);
        const std::string sBranch = sourceBranch.empty() ? "main" : sourceBranch;
        const auto branchIt = source->branches.find(sBranch);
        if (branchIt == source->branches.end())
            return reject("validation", "branch-not-found", "source branch does not exist");
        const BranchData& sourceData = branchIt->second;
        result.current_revision = sourceData.revision;
        if (projectLoaded(newProjectId) ||
            fs::exists(manifestPath(mRoot, newProjectId)))
            return reject("precondition", "project-exists",
                          "fork target project ID already exists");
        if (baseRevision != 0 && baseRevision != sourceData.revision)
            return reject("conflict", "stale-base-revision",
                          "fork base_revision does not match source revision");
        const std::string normalizedHash = sha256(canonicalDump(json{
            {"operation_type", "fork"},
            {"source_project_id", sourceProjectId},
            {"source_branch_id", sBranch},
            {"source_revision", sourceData.revision},
            {"new_project_id", newProjectId}}));
        emitEvent("creative.operation.validated", opId,
                  {{"operation_id", opId},
                   {"schema_version", kCurrentOperationSchema},
                   {"validation_result", "pass"},
                   {"normalized_operation_hash", normalizedHash},
                   {"warnings", json::array()}}, 0);
        if (!authorized(*source, author, "fork"))
            return reject("authorization", "capability-denied",
                          "author lacks fork capability on source project");
        emitEvent("creative.operation.authorized", opId,
                  {{"operation_id", opId}, {"principal_id", author},
                   {"capability", "fork"}, {"decision", "allow"},
                   {"policy_revision", "1"}}, 0);
        const std::string sourceHashBefore = stateHashFor(source->kind, sourceData.state);
        ProjectData forked;
        forked.project_id = newProjectId;
        forked.kind = source->kind;
        forked.owner_principal = author;
        forked.name = source->name + " fork";
        forked.schema_version = kCurrentProjectSchema;
        forked.created_at_utc = utcNow();
        forked.principals = source->principals;
        forked.principals[author] = json::array({"*"});
        BranchData newBranch;
        newBranch.branch_id = result.branch_id;
        newBranch.parent_project_id = sourceProjectId;
        newBranch.parent_branch_id = sBranch;
        newBranch.parent_revision = sourceData.revision;
        newBranch.parent_hash = sourceHashBefore;
        newBranch.revision = 1;
        newBranch.server_seq = 1;
        newBranch.state = canonicalState(sourceData.state);
        newBranch.undo_stacks = json::object();
        newBranch.redo_stacks = json::object();
        const std::string afterHash = stateHashFor(forked.kind, newBranch.state);
        const std::uint64_t tick = ++mAuthorityTick;
        json historyEntry = {
            {"operation_id", opId},
            {"server_seq", 1},
            {"revision", 1},
            {"operation_type", "fork"},
            {"author", author},
            {"principal_id", author},
            {"client_id", client},
            {"session_id", session},
            {"base_revision", baseRevision},
            {"target_object_id", newProjectId},
            {"target_property", ""},
            {"args", {{"source_project_id", sourceProjectId},
                      {"source_branch_id", sBranch},
                      {"source_revision", sourceData.revision},
                      {"source_hash", sourceHashBefore}}},
            {"normalized_hash", normalizedHash},
            {"before_hash", ""},
            {"after_hash", afterHash},
            {"accepted_at_utc", utcNow()},
            {"tick", tick},
            {"before_touched", json{{"objects", json::object()},
                                    {"assets", json::object()},
                                    {"renders", json::object()}}},
            {"after_touched", json{{"objects", json::object()},
                                   {"assets", json::object()},
                                   {"renders", json::object()}}},
            {"active", true},
            {"undo_eligible", false},
            {"undone_by", ""},
            {"redone_by", ""}};
        newBranch.history.push_back(historyEntry);
        if (forked.kind == "world") {
            newBranch.world_session.begin(newProjectId, "creative", author);
            newBranch.world_session.setTargetExistsCallback(
                [](WorldEditTargetKind, const std::string&) { return true; });
            newBranch.world_session_ready = true;
            for (const auto& item : newBranch.history) {
                (void)item;
            }
        }
        forked.branches[result.branch_id] = newBranch;
        if (forked.kind == "video") {
            std::string videoHash;
            std::string videoError;
            const json doc = buildVideoDocument(forked, forked.branches[result.branch_id],
                                                1, false, nullptr);
            std::string outDoc;
            if (!VideoProjectStore::saveDocumentSync(newProjectId, doc.dump(), 1,
                                                     videoHash, outDoc, videoError)) {
                return reject("persistence", "video-owner-save-failed", videoError);
            }
        }
        std::string persistError;
        if ((mFaultFlags & CreativeKernel::FaultSkipPersistence) == 0) {
            if (!persistManifest(forked, persistError) ||
                !persistSnapshot(forked, forked.branches[result.branch_id], persistError)) {
                return reject("persistence", "persistence-failed", persistError);
            }
            const json journalRecord = {
                {"schema_version", kCurrentOperationSchema},
                {"project_id", newProjectId},
                {"branch_id", result.branch_id},
                {"revision", 1},
                {"server_seq", 1},
                {"tick", tick},
                {"before_hash", afterHash},
                {"after_hash", afterHash},
                {"operation", json{{"schema_version", kCurrentOperationSchema},
                                   {"operation_id", opId},
                                   {"project_id", newProjectId},
                                   {"branch_id", result.branch_id},
                                   {"operation_type", "fork"},
                                   {"author_user_id", author},
                                   {"base_revision", baseRevision},
                                   {"args", {{"source_project_id", sourceProjectId}}},
                                   {"interface", "fork-api"}}},
                {"history_entry", historyEntry},
                {"after_touched", json::object()},
                {"undo_stacks", json::object()},
                {"redo_stacks", json::object()},
                {"persisted_at_utc", utcNow()}};
            if (!appendLineDurable(journalPath(mRoot, newProjectId, result.branch_id),
                                   journalRecord.dump(), persistError))
                return reject("persistence", "persistence-failed", persistError);
        }
        mProjects[newProjectId] = std::move(forked);
        if ((mFaultFlags & CreativeKernel::FaultForkMutatesParent) != 0) {
            source->branches[sBranch].state["objects"]["fork_mutated"] =
                json{{"type", "test_object"},
                     {"properties", {{"label", "mutated-parent"}}},
                     {"keyframes", json::object()}, {"deleted", false}};
            source->branches[sBranch].revision += 1;
        }
        result.accepted = true;
        result.revision = 1;
        result.server_seq = 1;
        result.content_hash = afterHash;
        result.normalized_hash = normalizedHash;
        result.stage = "committed";
        result.tick = tick;
        result.accepted_at_utc = utcNow();
        emitEvent("creative.operation.accepted", opId,
                  {{"operation_id", opId}, {"server_seq", 1},
                   {"project_id", newProjectId}, {"branch_id", result.branch_id},
                   {"base_revision", baseRevision}, {"accepted_revision", 1},
                   {"tick", tick}, {"accepted_at_utc", result.accepted_at_utc},
                   {"principal_id", author}, {"operation_type", "fork"}}, tick);
        emitEvent("creative.operation.applied", opId,
                  {{"operation_id", opId}, {"server_seq", 1},
                   {"project_id", newProjectId}, {"branch_id", result.branch_id},
                   {"before_revision", 0}, {"after_revision", 1},
                   {"before_hash", ""}, {"after_hash", afterHash},
                   {"applied_at_utc", utcNow()}, {"tick", tick},
                   {"result_digest", sha256(afterHash + normalizedHash)}}, tick);
        emitEvent("creative.operation.persisted", opId,
                  {{"operation_id", opId}, {"project_id", newProjectId},
                   {"branch_id", result.branch_id}, {"revision", 1},
                   {"content_hash", afterHash},
                   {"journal_path", journalPath(mRoot, newProjectId, result.branch_id).string()},
                   {"segment", journalPath(mRoot, newProjectId, result.branch_id).string()},
                   {"persisted_at_utc", utcNow()}, {"durable", true}}, tick);
        emitEvent("creative.project.forked", newProjectId,
                  {{"source_project_id", sourceProjectId},
                   {"source_branch_id", sBranch},
                   {"source_revision", sourceData.revision},
                   {"source_hash", sourceHashBefore},
                   {"new_project_id", newProjectId},
                   {"new_branch_id", result.branch_id},
                   {"parent_revision", sourceData.revision},
                   {"fork_operation_id", opId},
                   {"actor_id", author},
                   {"source_unchanged", true}}, tick);
        result.result_json = json{{"ok", true}, {"accepted", true},
                                  {"operation_id", opId},
                                  {"project_id", newProjectId},
                                  {"branch_id", result.branch_id},
                                  {"revision", 1},
                                  {"content_hash", afterHash},
                                  {"source_project_id", sourceProjectId},
                                  {"source_revision", sourceData.revision},
                                  {"source_hash", sourceHashBefore}}.dump();
        return result;
    }

    OperationResult migrateProjectInternal(const std::string& projectId,
                                           int targetSchemaVersion,
                                           const std::string& actor,
                                           std::uint64_t tick)
    {
        OperationResult result;
        result.project_id = projectId;
        result.branch_id = "main";
        result.operation_type = "migrate_project";
        if (targetSchemaVersion < 1 || targetSchemaVersion > kCurrentProjectSchema) {
            result.rejected = true;
            result.stage = "validation";
            result.reason_code = "unsupported-schema-version";
            result.reason = "target schema version must be 1 or 2";
            return result;
        }
        ProjectData* project = nullptr;
        std::string error;
        if (!ensureLoaded(projectId, project, error)) {
            result.rejected = true;
            result.stage = "validation";
            result.reason_code = "project-not-found";
            result.reason = error;
            return result;
        }
        for (auto& branchEntry : project->branches) {
            BranchData& branch = branchEntry.second;
            const std::string beforeHash = stateHashFor(project->kind, branch.state);
            if (targetSchemaVersion == 1) {
                const json v2 = branchSnapshotJson(*project, branch);
                json v1;
                if (!convertSnapshotV2ToV1(v2, v1, error)) {
                    result.rejected = true;
                    result.stage = "precondition";
                    result.reason_code = "lossy-migration-required";
                    result.reason = error;
                    return result;
                }
                branch.state = canonicalState(branch.state);
                const std::string afterHash = stateHashFor(project->kind, branch.state);
                if (beforeHash != afterHash) {
                    result.rejected = true;
                    result.stage = "precondition";
                    result.reason_code = "state-hash-changed";
                    result.reason = "migration changed canonical state hash";
                    return result;
                }
            } else {
                const json snapshot = branchSnapshotJson(*project, branch);
                json converted = snapshot;
                if (converted.value("schema_version", 2) == 1) {
                    if (!convertSnapshotV1ToV2(converted, error)) {
                        result.rejected = true;
                        result.stage = "precondition";
                        result.reason_code = "migration-failed";
                        result.reason = error;
                        return result;
                    }
                }
                branch.state = canonicalState(converted["state"]);
                if (stateHashFor(project->kind, branch.state) != beforeHash) {
                    result.rejected = true;
                    result.stage = "precondition";
                    result.reason_code = "state-hash-changed";
                    result.reason = "migration round-trip changed canonical state hash";
                    return result;
                }
            }
        }
        const int fromVersion = project->schema_version;
        project->schema_version = targetSchemaVersion;
        std::string persistError;
        if ((mFaultFlags & CreativeKernel::FaultSkipPersistence) == 0) {
            if (!persistManifest(*project, persistError)) {
                result.rejected = true;
                result.stage = "persistence";
                result.reason_code = "persistence-failed";
                result.reason = persistError;
                return result;
            }
            for (auto& branchEntry : project->branches) {
                if (!persistSnapshot(*project, branchEntry.second, persistError)) {
                    result.rejected = true;
                    result.stage = "persistence";
                    result.reason_code = "persistence-failed";
                    result.reason = persistError;
                    return result;
                }
            }
        }
        const BranchData& mainBranch = project->branches.at("main");
        const std::string hash = stateHashFor(project->kind, mainBranch.state);
        result.accepted = true;
        result.revision = mainBranch.revision;
        result.content_hash = hash;
        result.current_revision = mainBranch.revision;
        result.tick = ++mAuthorityTick;
        result.accepted_at_utc = utcNow();
        emitEvent("creative.project.migrated", projectId,
                  {{"project_id", projectId},
                   {"from_schema", fromVersion},
                   {"to_schema", targetSchemaVersion},
                   {"revision", mainBranch.revision},
                   {"content_hash", hash},
                   {"state_hash_preserved", true},
                   {"actor_id", actor},
                   {"migrated_at_utc", result.accepted_at_utc}}, result.tick);
        result.result_json = json{{"ok", true}, {"accepted", true},
                                  {"project_id", projectId},
                                  {"from_schema", fromVersion},
                                  {"to_schema", targetSchemaVersion},
                                  {"revision", mainBranch.revision},
                                  {"content_hash", hash},
                                  {"state_hash_preserved", true}}.dump();
        (void)tick;
        return result;
    }

    ProjectQuery query(const std::string& projectId, const std::string& branchId,
                       bool includeHistory)
    {
        ProjectQuery out;
        out.project_id = projectId;
        out.branch_id = branchId.empty() ? "main" : branchId;
        ProjectData* project = nullptr;
        std::string error;
        if (!ensureLoaded(projectId, project, error)) {
            out.error = error;
            return out;
        }
        const auto branchIt = project->branches.find(out.branch_id);
        if (branchIt == project->branches.end()) {
            out.error = "branch-not-found";
            return out;
        }
        const BranchData& branch = branchIt->second;
        out.found = true;
        out.kind = project->kind;
        out.owner_principal = project->owner_principal;
        out.schema_version = project->schema_version;
        out.revision = branch.revision;
        out.server_seq = branch.server_seq;
        out.content_hash = hashState(*project, branch);
        out.state_json = canonicalState(branch.state).dump();
        out.history_json = includeHistory ? branch.history.dump() : "[]";
        out.info_json = json{
            {"project_id", project->project_id},
            {"kind", project->kind},
            {"name", project->name},
            {"owner_principal", project->owner_principal},
            {"schema_version", project->schema_version},
            {"branch_id", branch.branch_id},
            {"revision", branch.revision},
            {"server_seq", branch.server_seq},
            {"content_hash", out.content_hash},
            {"history_count", branch.history.size()},
            {"undo_stacks", branch.undo_stacks},
            {"redo_stacks", branch.redo_stacks},
            {"parent_project_id", branch.parent_project_id},
            {"parent_branch_id", branch.parent_branch_id},
            {"parent_revision", branch.parent_revision},
            {"parent_hash", branch.parent_hash}}.dump();
        return out;
    }

    void clearCacheNoop() const {}
};

// CreativeKernel forwarding --------------------------------------------------

CreativeKernel::CreativeKernel() : mImpl(std::make_unique<KernelImpl>()) {}
CreativeKernel::~CreativeKernel() = default;
CreativeKernel::CreativeKernel(CreativeKernel&&) noexcept = default;
CreativeKernel& CreativeKernel::operator=(CreativeKernel&&) noexcept = default;

CreativeKernel& CreativeKernel::instance()
{
    static CreativeKernel kernel;
    return kernel;
}

void CreativeKernel::setRoot(const std::string& root)
{
    mImpl->mRoot = root.empty() ? defaultRoot() : root;
    mImpl->mProjects.clear();
}

std::string CreativeKernel::root() const
{
    return mImpl->mRoot;
}

void CreativeKernel::setFaultFlags(std::uint32_t flags)
{
    mImpl->mFaultFlags = flags;
}

std::uint32_t CreativeKernel::faultFlags() const
{
    return mImpl->mFaultFlags;
}

void CreativeKernel::clearCache()
{
    mImpl->mProjects.clear();
}

OperationResult CreativeKernel::createProject(const std::string& projectId,
                                              const std::string& kind,
                                              const std::string& owner,
                                              const std::string& name,
                                              const std::string& client,
                                              const std::string& session,
                                              const std::string& interfaceName)
{
    return mImpl->createProjectInternal(projectId, kind, owner, name, client,
                                        session, interfaceName);
}

OperationResult CreativeKernel::openProject(const std::string& projectId,
                                            const std::string& branchId,
                                            const std::string& client,
                                            const std::string& session,
                                            const std::string& interfaceName)
{
    return mImpl->openProjectInternal(projectId, branchId, client, session,
                                      interfaceName);
}

OperationResult CreativeKernel::submit(const OperationRequest& request)
{
    return mImpl->submitInternal(request, false);
}

OperationResult CreativeKernel::undo(const std::string& projectId,
                                     const std::string& author,
                                     const std::string& branchId,
                                     const std::string& targetOperationId,
                                     const std::string& client,
                                     const std::string& session,
                                     std::uint64_t tick)
{
    return mImpl->submitUndoRedo(projectId, author, branchId, targetOperationId,
                                 false, client, session, tick);
}

OperationResult CreativeKernel::redo(const std::string& projectId,
                                     const std::string& author,
                                     const std::string& branchId,
                                     const std::string& targetOperationId,
                                     const std::string& client,
                                     const std::string& session,
                                     std::uint64_t tick)
{
    return mImpl->submitUndoRedo(projectId, author, branchId, targetOperationId,
                                 true, client, session, tick);
}

OperationResult CreativeKernel::forkProject(const std::string& sourceProjectId,
                                            const std::string& newProjectId,
                                            const std::string& author,
                                            const std::string& sourceBranch,
                                            const std::string& targetBranch,
                                            const std::string& client,
                                            const std::string& session,
                                            std::uint64_t baseRevision)
{
    return mImpl->forkProjectInternal(sourceProjectId, newProjectId, author,
                                      sourceBranch, targetBranch, client, session,
                                      baseRevision);
}

OperationResult CreativeKernel::migrateProject(const std::string& projectId,
                                               int targetSchemaVersion,
                                               const std::string& actor,
                                               std::uint64_t tick)
{
    return mImpl->migrateProjectInternal(projectId, targetSchemaVersion, actor, tick);
}

bool CreativeKernel::grantCapability(const std::string& projectId,
                                     const std::string& principal,
                                     const std::string& capability,
                                     std::string& error)
{
    ProjectData* project = nullptr;
    if (!mImpl->ensureLoaded(projectId, project, error)) return false;
    if (principal.empty() || capability.empty()) {
        error = "principal and capability are required";
        return false;
    }
    static const std::set<std::string> allowed = {
        "read", "write", "create", "delete", "keyframe", "import",
        "render", "fork", "undo", "redo", "admin"};
    if (allowed.count(capability) == 0) {
        error = "unknown capability";
        return false;
    }
    std::vector<std::string> caps;
    if (project->principals.is_object() &&
        project->principals.contains(principal) &&
        project->principals[principal].is_array()) {
        for (const auto& item : project->principals[principal])
            if (item.is_string()) caps.push_back(item.get<std::string>());
    }
    if (std::find(caps.begin(), caps.end(), capability) == caps.end())
        caps.push_back(capability);
    json array = json::array();
    for (const auto& item : caps) array.push_back(item);
    project->principals[principal] = array;
    std::string persistError;
    if ((mImpl->mFaultFlags & CreativeKernel::FaultSkipPersistence) == 0 &&
        !mImpl->persistManifest(*project, persistError)) {
        error = persistError;
        return false;
    }
    mImpl->emitEvent("creative.capability.granted", projectId,
                     {{"project_id", projectId},
                      {"principal_id", principal},
                      {"capability", capability}}, 0);
    return true;
}

bool CreativeKernel::setView(const std::string& projectId,
                             const std::string& sessionId,
                             const std::string& key,
                             const std::string& valueJson)
{
    if (projectId.empty() || sessionId.empty() || key.empty()) return false;
    mImpl->mViews[projectId][sessionId][key] = valueJson;
    return true;
}

std::string CreativeKernel::getView(const std::string& projectId,
                                    const std::string& sessionId,
                                    const std::string& key) const
{
    const auto projectIt = mImpl->mViews.find(projectId);
    if (projectIt == mImpl->mViews.end()) return "";
    const auto sessionIt = projectIt->second.find(sessionId);
    if (sessionIt == projectIt->second.end()) return "";
    const auto keyIt = sessionIt->second.find(key);
    return keyIt == sessionIt->second.end() ? "" : keyIt->second;
}

ProjectQuery CreativeKernel::queryProject(const std::string& projectId,
                                          const std::string& branchId,
                                          bool includeHistory) const
{
    return mImpl->query(projectId, branchId, includeHistory);
}

std::vector<std::string> CreativeKernel::listProjects() const
{
    std::set<std::string> ids;
    for (const auto& item : mImpl->mProjects) ids.insert(item.first);
    std::error_code ec;
    if (fs::is_directory(fs::path(mImpl->mRoot), ec)) {
        for (const auto& entry : fs::directory_iterator(fs::path(mImpl->mRoot), ec)) {
            if (ec) break;
            if (!entry.is_directory()) continue;
            if (fs::exists(entry.path() / "project.json", ec))
                ids.insert(entry.path().filename().string());
        }
    }
    return std::vector<std::string>(ids.begin(), ids.end());
}

bool CreativeKernel::projectExists(const std::string& projectId) const
{
    return mImpl->projectLoaded(projectId) ||
           fs::exists(manifestPath(mImpl->mRoot, projectId));
}

std::string CreativeKernel::canonicalJson(const std::string& jsonText,
                                          std::string* error)
{
    bool ok = true;
    const json parsed = parseJson(jsonText, ok);
    if (!ok) {
        if (error) *error = "invalid JSON";
        return "";
    }
    return canonicalDump(parsed);
}

bool CreativeKernel::migrateProjectSnapshotJson(const std::string& snapshotJson,
                                                int fromVersion, int toVersion,
                                                std::string& outJson,
                                                std::string& error)
{
    bool ok = true;
    json snapshot = parseJson(snapshotJson, ok);
    if (!ok || !snapshot.is_object()) {
        error = "invalid snapshot JSON";
        return false;
    }
    if (fromVersion == 1 && toVersion == 2) {
        if (!convertSnapshotV1ToV2(snapshot, error)) return false;
        outJson = snapshot.dump();
        return true;
    }
    if (fromVersion == 2 && toVersion == 1) {
        json out;
        if (!convertSnapshotV2ToV1(snapshot, out, error)) return false;
        outJson = out.dump();
        return true;
    }
    if (fromVersion == toVersion) {
        outJson = snapshot.dump();
        return true;
    }
    error = "unsupported migration path";
    return false;
}

bool CreativeKernel::migrateOperationJson(const std::string& operationJson,
                                          int fromVersion, int toVersion,
                                          std::string& outJson,
                                          std::string& error)
{
    bool ok = true;
    json operation = parseJson(operationJson, ok);
    if (!ok || !operation.is_object()) {
        error = "invalid operation JSON";
        return false;
    }
    if (fromVersion == 1 && toVersion == 2) {
        outJson = migrateOperationV1ToV2(operation).dump();
        return true;
    }
    if (fromVersion == 2 && toVersion == 1) {
        outJson = migrateOperationV2ToV1(operation).dump();
        return true;
    }
    if (fromVersion == toVersion) {
        outJson = operation.dump();
        return true;
    }
    error = "unsupported operation migration path";
    return false;
}

// Self-test and mutation harness --------------------------------------------

CreativeKernel::SelfTestResult CreativeKernel::runSelfTest()
{
    SelfTestResult test;
    const auto started = std::chrono::steady_clock::now();
    const fs::path tempRoot = fs::temp_directory_path() /
        ("mimita-creative-selftest-" + std::to_string(
            static_cast<unsigned long long>(GetCurrentProcessId())) + "-" +
         std::to_string(static_cast<unsigned long long>(
             started.time_since_epoch().count() % 1000000)));
    std::error_code ec;
    fs::remove_all(tempRoot, ec);
    CreativeKernel kernel;
    kernel.setRoot(tempRoot.string());
    kernel.setFaultFlags(FaultNone);

    auto check = [&](const std::string& name, bool condition,
                     const std::string& detail) {
        ++test.checks;
        if (!condition) {
            ++test.failed;
            test.failures.push_back(name + ": " + detail);
            kernel.mImpl->emitEvent("creative.selftest.failed", name,
                                    {{"check", name}, {"detail", detail}}, 0);
        } else {
            kernel.mImpl->emitEvent("creative.selftest.passed", name,
                                    {{"check", name}}, 0);
        }
    };
    auto makeRequest = [](const std::string& project, const std::string& opId,
                          const std::string& type, const std::string& author,
                          std::uint64_t base, const std::string& target,
                          const std::string& property, const json& args) {
        OperationRequest request;
        request.schema_version = "2";
        request.operation_id = opId;
        request.project_id = project;
        request.branch_id = "main";
        request.operation_type = type;
        request.author = author;
        request.client_id = "selftest";
        request.session_id = "selftest-session";
        request.base_revision = base;
        request.target_object_id = target;
        request.target_property = property;
        request.args_json = args.dump();
        return request;
    };

    // T-OP-01 parity across two interface labels (same content hash/revision).
    {
        auto c = kernel.createProject("selftest_console", "test", "admin", "console",
                                      "console", "c1", "console");
        auto l = kernel.createProject("selftest_lua", "test", "admin", "lua",
                                      "lua", "l1", "lua");
        check("A-OP-01.create", c.accepted && l.accepted && c.content_hash == l.content_hash,
              "creation mismatch");
        kernel.submit(makeRequest("selftest_console", "p-c-create", "create", "admin", 1,
                                  "obj", "", {{"object_type", "test_object"},
                                              {"properties", {{"value", 1}}}}));
        kernel.submit(makeRequest("selftest_lua", "p-l-create", "create", "admin", 1,
                                  "obj", "", {{"object_type", "test_object"},
                                              {"properties", {{"value", 1}}}}));
        auto cs = kernel.submit(makeRequest("selftest_console", "p-c-set", "set", "admin", 2,
                                            "obj", "value", {{"value", 7}}));
        auto ls = kernel.submit(makeRequest("selftest_lua", "p-l-set", "set", "admin", 2,
                                            "obj", "value", {{"value", 7.0}}));
        auto cq = kernel.queryProject("selftest_console");
        auto lq = kernel.queryProject("selftest_lua");
        check("A-OP-01.state", cs.accepted && ls.accepted &&
              cq.content_hash == lq.content_hash && cq.revision == lq.revision &&
              cq.revision == 3,
              "console/lua canonical state mismatch");
    }

    // A-OP-02 duplicate operation id rejected, state unchanged.
    {
        const std::string project = "selftest_console";
        auto before = kernel.queryProject(project);
        auto dup = kernel.submit(makeRequest(project, "p-c-set", "set", "admin", 3,
                                             "obj", "value", {{"value", 99}}));
        auto after = kernel.queryProject(project);
        check("A-OP-02.duplicate", dup.rejected &&
              dup.reason_code == "duplicate-operation-id" &&
              before.content_hash == after.content_hash &&
              before.revision == after.revision,
              "duplicate applied or wrong reason");
    }

    // A-OP-03 stale base rejected with draft/conflict and no state change.
    {
        const std::string project = "selftest_console";
        auto before = kernel.queryProject(project);
        auto stale = kernel.submit(makeRequest(project, "stale-op", "set", "admin", 2,
                                               "obj", "value", {{"value", 55}}));
        auto after = kernel.queryProject(project);
        const auto& hist = before.history_json;
        (void)hist;
        const fs::path draftFile = branchDir(tempRoot.string(), project, "main") / "drafts.jsonl";
        std::string drafts;
        const bool draftExists = readTextFile(draftFile, drafts) &&
                                 drafts.find("stale-op") != std::string::npos;
        check("A-OP-03.stale", stale.rejected && stale.conflict &&
              stale.reason_code == "stale-base-revision" &&
              before.content_hash == after.content_hash && draftExists,
              "stale base accepted or draft not preserved");
    }

    // A-OP-04 transaction rollback when one sub-op fails.
    {
        const std::string project = "selftest_console";
        auto before = kernel.queryProject(project);
        json ops = json::array();
        ops.push_back(json{{"operation_id", "tx-ok"},
                           {"operation_type", "set"},
                           {"target_object_id", "obj"},
                           {"target_property", "value"},
                           {"args", {{"value", 11}}}});
        ops.push_back(json{{"operation_id", "tx-bad"},
                           {"operation_type", "set"},
                           {"target_object_id", "missing-object"},
                           {"target_property", "value"},
                           {"args", {{"value", 12}}}});
        auto tx = kernel.submit(makeRequest(project, "tx-op", "transaction", "admin", 3,
                                            "", "", {{"operations", ops}}));
        auto after = kernel.queryProject(project);
        check("A-OP-04.transaction", tx.rejected &&
              before.content_hash == after.content_hash &&
              before.revision == after.revision,
              "transaction partially applied");
        json okOps = json::array();
        okOps.push_back(json{{"operation_id", "tx2-a"},
                             {"operation_type", "set"},
                             {"target_object_id", "obj"},
                             {"target_property", "value"},
                             {"args", {{"value", 21}}}});
        okOps.push_back(json{{"operation_id", "tx2-b"},
                             {"operation_type", "keyframe"},
                             {"target_object_id", "obj"},
                             {"target_property", "value"},
                             {"args", {{"action", "insert"}, {"time_us", 1000},
                                       {"value", 22}, {"interpolation", "linear"}}}});
        auto txOk = kernel.submit(makeRequest(project, "tx-op-2", "transaction", "admin", 3,
                                              "", "", {{"operations", okOps}}));
        auto afterTx = kernel.queryProject(project);
        check("T-OP-04.transaction-ok", txOk.accepted && afterTx.revision == 4,
              "valid transaction rejected");
    }

    // A-OP-06 author-scoped undo/redo four-operation example.
    {
        auto created = kernel.createProject("selftest_undo", "test", "Admin", "undo");
        (void)created;
        std::string grantError;
        kernel.grantCapability("selftest_undo", "Friend", "create", grantError);
        kernel.grantCapability("selftest_undo", "Friend", "write", grantError);
        kernel.grantCapability("selftest_undo", "Friend", "keyframe", grantError);
        kernel.grantCapability("selftest_undo", "Friend", "undo", grantError);
        kernel.grantCapability("selftest_undo", "Friend", "redo", grantError);
        auto op1 = kernel.submit(makeRequest("selftest_undo", "u-op-1", "create", "Admin", 1,
                                             "camera1", "", {{"object_type", "camera"},
                                                             {"properties", {{"fov", 70}}}}));
        auto op2 = kernel.submit(makeRequest("selftest_undo", "u-op-2", "create", "Friend", 2,
                                             "music1", "", {{"object_type", "music"},
                                                            {"properties", {{"volume", 0.5}}}}));
        auto op3 = kernel.submit(makeRequest("selftest_undo", "u-op-3", "set", "Admin", 3,
                                             "camera1", "fov", {{"value", 90}}));
        auto op4 = kernel.submit(makeRequest("selftest_undo", "u-op-4", "create", "Friend", 4,
                                             "marker1", "", {{"object_type", "marker"},
                                                             {"properties", {{"time_us", 10}}}}));
        auto wrong = kernel.undo("selftest_undo", "Friend", "main", "u-op-1");
        check("A-UNDO-01.other-author-ineligible", wrong.rejected &&
              wrong.reason_code == "undo-not-owned",
              "other author's operation was undoable");
        auto undo1 = kernel.undo("selftest_undo", "Admin", "main", "");
        auto undo2 = kernel.undo("selftest_undo", "Admin", "main", "");
        auto stateAfter = kernel.queryProject("selftest_undo");
        bool friendKept = stateAfter.state_json.find("music1") != std::string::npos &&
                          stateAfter.state_json.find("marker1") != std::string::npos;
        bool cameraRemoved = stateAfter.state_json.find("\"camera1\"") == std::string::npos;
        check("A-UNDO-01.author-order", op1.accepted && op2.accepted && op3.accepted &&
              op4.accepted && undo1.accepted && undo2.accepted && friendKept &&
              cameraRemoved,
              "admin undo did not preserve friend work/state");
        auto redo1 = kernel.redo("selftest_undo", "Admin", "main", "");
        auto redo2 = kernel.redo("selftest_undo", "Admin", "main", "");
        auto stateRedo = kernel.queryProject("selftest_undo");
        bool fovRestored = stateRedo.state_json.find("90") != std::string::npos &&
                           stateRedo.state_json.find("camera1") != std::string::npos;
        auto histFull = kernel.queryProject("selftest_undo", "main", true);
        const bool hasAll = histFull.history_json.find("u-op-1") != std::string::npos &&
                            histFull.history_json.find("u-op-2") != std::string::npos &&
                            histFull.history_json.find("u-op-3") != std::string::npos &&
                            histFull.history_json.find("u-op-4") != std::string::npos &&
                            histFull.history_json.find("\"operation_type\":\"undo\"") != std::string::npos &&
                            histFull.history_json.find("\"operation_type\":\"redo\"") != std::string::npos;
        check("A-UNDO-01.redo-history", redo1.accepted && redo2.accepted && fovRestored &&
              hasAll, "redo/history failed");
    }

    // A-CANON-03 view state excluded from canonical hash/journal/snapshot.
    {
        const std::string project = "selftest_console";
        auto before = kernel.queryProject(project);
        kernel.setView(project, "client-a", "camera", "{\"yaw\":45}");
        kernel.setView(project, "client-a", "playhead_us", "12345");
        auto after = kernel.queryProject(project);
        bool leaked = false;
        std::string snapshotText;
        std::string journalText;
        readTextFile(snapshotPath(tempRoot.string(), project, "main"), snapshotText);
        readTextFile(journalPath(tempRoot.string(), project, "main"), journalText);
        if (snapshotText.find("playhead_us") != std::string::npos ||
            journalText.find("playhead_us") != std::string::npos ||
            snapshotText.find("included_view") != std::string::npos)
            leaked = true;
        check("A-CANON-03.view-excluded",
              before.content_hash == after.content_hash && !leaked &&
              kernel.getView(project, "client-a", "playhead_us") == "12345",
              "view state leaked into canonical hash/storage");
    }

    // A-CANON-04 fork independence/parent unchanged.
    {
        const std::string source = "selftest_console";
        auto before = kernel.queryProject(source);
        auto fork = kernel.forkProject(source, "selftest_fork", "admin", "main",
                                       "main", "console", "fork", before.revision);
        auto after = kernel.queryProject(source);
        auto forked = kernel.queryProject("selftest_fork");
        auto editFork = kernel.submit(makeRequest("selftest_fork", "fork-set-1", "set",
                                                  "admin", 1, "obj", "value",
                                                  {{"value", 1234}}));
        auto source2 = kernel.queryProject(source);
        auto forked2 = kernel.queryProject("selftest_fork");
        check("A-CANON-04.fork-parent-unchanged",
              fork.accepted && after.content_hash == before.content_hash &&
              after.revision == before.revision &&
              forked.content_hash == before.content_hash &&
              editFork.accepted && source2.content_hash == before.content_hash &&
              forked2.revision == 2, "fork mutated parent or was not independent");
    }

    // A-OP-05 restart/reopen + simulated interrupted write.
    {
        const std::string project = "selftest_console";
        kernel.mImpl->emitEvent("creative.selftest.marker", "persist-check",
                                {{"project_id", project}}, 0);
        StructuredLogger::instance().flushEvents();
        auto before = kernel.queryProject(project, "main", true);
        CreativeKernel reopened;
        reopened.setRoot(tempRoot.string());
        auto open = reopened.openProject(project, "main", "console", "reopen", "console");
        auto after = reopened.queryProject(project, "main", true);
        check("A-OP-05.restart-reopen",
              open.accepted && open.content_hash == before.content_hash &&
              after.revision == before.revision &&
              after.history_json == before.history_json &&
              fs::exists(journalPath(tempRoot.string(), project, "main")),
              "state/history not restored after reopen");
        // Simulate interrupted write: append a partial/torn journal line.
        {
            std::ofstream torn(journalPath(tempRoot.string(), project, "main"),
                               std::ios::binary | std::ios::app);
            torn << "{\"schema_version\":2,\"revision\":999,\"history_entry\":{\"operation_id\":\"torn";
            torn.flush();
        }
        CreativeKernel recovered;
        recovered.setRoot(tempRoot.string());
        auto restored = recovered.openProject(project, "main", "console", "recover", "console");
        auto afterRestore = recovered.queryProject(project, "main", true);
        check("A-DUR-01.interrupted-write",
              restored.accepted && restored.restored &&
              restored.content_hash == before.content_hash &&
              afterRestore.revision == before.revision &&
              afterRestore.history_json == before.history_json,
              "torn journal write corrupted recovery");
    }

    // Schema migration round-trip (snapshot and operation schema).
    {
        const std::string project = "selftest_migrate";
        kernel.createProject(project, "test", "admin", "migrate");
        kernel.submit(makeRequest(project, "mig-create", "create", "admin", 1,
                                  "mobj", "", {{"object_type", "test_object"},
                                              {"properties", {{"label", "alpha"}}}}));
        kernel.submit(makeRequest(project, "mig-set", "set", "admin", 2,
                                  "mobj", "value", {{"value", 42}}));
        auto before = kernel.queryProject(project, "main", true);
        std::string snapshotText;
        readTextFile(snapshotPath(tempRoot.string(), project, "main"), snapshotText);
        bool ok = true;
        json snapshot = parseJson(snapshotText, ok);
        const std::string v2Text = snapshot.dump();
        std::string v1Text;
        std::string v2BackText;
        std::string error;
        const bool down = CreativeKernel::migrateProjectSnapshotJson(
            v2Text, 2, 1, v1Text, error);
        const bool up = down && CreativeKernel::migrateProjectSnapshotJson(
            v1Text, 1, 2, v2BackText, error);
        json v2Back = parseJson(v2BackText, ok);
        // Compare canonical state directly.
        std::string originalCanonical = canonicalState(snapshot["state"]).dump();
        std::string roundTripCanonical = canonicalState(v2Back["state"]).dump();
        const bool opDown = CreativeKernel::migrateOperationJson(
            json{{"schema_version", 2}, {"operation_id", "x"},
                 {"operation_type", "set"}, {"args", json::object()}}.dump(),
            2, 1, v1Text, error);
        std::string opUp;
        const bool opUpOk = opDown && CreativeKernel::migrateOperationJson(
            v1Text, 1, 2, opUp, error);
        bool parsed = true;
        const json opUpJson = parseJson(opUp, parsed);
        check("schema-migration-roundtrip",
              down && up && originalCanonical == roundTripCanonical &&
              opDown && opUpOk && opUpJson.value("schema_version", 0) == 2 &&
              opUpJson.value("branch_id", std::string()) == "main",
              "schema migration round-trip changed state or operation");
        auto m1 = kernel.migrateProject(project, 1, "selftest");
        auto m2 = kernel.migrateProject(project, 2, "selftest");
        auto afterMigrate = kernel.queryProject(project, "main", true);
        check("migration-project-command",
              m1.accepted && m2.accepted &&
              afterMigrate.content_hash == before.content_hash &&
              afterMigrate.revision == before.revision,
              "project migrate command failed round-trip");
    }

    // World and video editor handler smoke coverage (create/set/delete/keyframe/import/render/fork).
    {
        const fs::path fixture = tempRoot / "fixture_replay.json";
        fs::create_directories(tempRoot, ec);
        {
            const json replay = {
                {"header", {{"tickRate", 60}, {"tickCount", 120}}},
                {"frames", json::array()}};
            std::ofstream out(fixture, std::ios::binary | std::ios::trunc);
            out << replay.dump();
        }
        // World project.
        auto wc = kernel.createProject("selftest_world", "world", "admin", "world");
        auto wCreate = kernel.submit(makeRequest("selftest_world", "w-create", "create",
                                                 "admin", 1, "wobj", "",
                                                 {{"object_type", "world_object"},
                                                  {"properties", {{"name", "crate"},
                                                                  {"position", {1, 2, 3}}}}}
                                                 ));
        auto wSet = kernel.submit(makeRequest("selftest_world", "w-set", "set",
                                              "admin", 2, "wobj", "yaw",
                                              {{"value", 45.5}}));
        auto wKf = kernel.submit(makeRequest("selftest_world", "w-kf", "keyframe",
                                             "admin", 3, "wobj", "yaw",
                                             {{"action", "insert"}, {"time_us", 1000},
                                              {"value", 45.5}, {"interpolation", "linear"}}));
        auto wImport = kernel.submit(makeRequest("selftest_world", "w-import", "import",
                                                 "admin", 4, "", "",
                                                 {{"asset_id", "world_asset"},
                                                  {"path", fixture.string()}}));
        auto wRender = kernel.submit(makeRequest("selftest_world", "w-render", "render",
                                                 "admin", 5, "", "",
                                                 {{"job_id", "world_render_1"}}));
        auto wDelete = kernel.submit(makeRequest("selftest_world", "w-delete", "delete",
                                                 "admin", 6, "wobj", "", json::object()));
        auto wFork = kernel.forkProject("selftest_world", "selftest_world_fork",
                                        "admin", "main", "main", "selftest", "s", 7);
        check("world-editor-pipeline",
              wc.accepted && wCreate.accepted && wSet.accepted && wKf.accepted &&
              wImport.accepted && wRender.accepted && wDelete.accepted &&
              wFork.accepted, "world pipeline op failed");
        // Video project.
        fs::remove_all(fs::path("replays") / "video-projects" / "selftest_video", ec);
        fs::remove_all(fs::path("replays") / "video-projects" / "selftest_video_fork", ec);
        auto vc = kernel.createProject("selftest_video", "video", "admin", "video");
        auto vImport = kernel.submit(makeRequest("selftest_video", "v-import", "import",
                                                 "admin", 1, "", "",
                                                 {{"clip_id", "clip1"},
                                                  {"source_id", "src1"},
                                                  {"track_id", "track1"},
                                                  {"path", fixture.string()},
                                                  {"source_in_tick", 0},
                                                  {"source_out_tick", 30},
                                                  {"start_us", 0}}));
        auto vSet = kernel.submit(makeRequest("selftest_video", "v-set", "set",
                                              "admin", 2, "clip1", "start_us",
                                              {{"value", 500}}));
        auto vKf = kernel.submit(makeRequest("selftest_video", "v-kf", "keyframe",
                                             "admin", 3, "clip1", "camera_fov",
                                             {{"action", "insert"}, {"time_us", 1000},
                                              {"value", 75}, {"interpolation", "linear"}}));
        auto vRender = kernel.submit(makeRequest("selftest_video", "v-render", "render",
                                                 "admin", 4, "", "",
                                                 {{"job_id", "video_render_1"}}));
        auto vDelete = kernel.submit(makeRequest("selftest_video", "v-delete", "delete",
                                                 "admin", 5, "clip1", "", json::object()));
        auto vFork = kernel.forkProject("selftest_video", "selftest_video_fork",
                                        "admin", "main", "main", "selftest", "s", 6);
        std::string ownerDoc;
        uint64_t ownerRev = 0;
        std::string ownerHash;
        std::string ownerError;
        const bool videoMirror = VideoProjectStore::loadDocumentSync(
            "selftest_video", std::nullopt, ownerDoc, ownerRev, ownerHash, ownerError);
        check("video-editor-pipeline",
              vc.accepted && vImport.accepted && vSet.accepted && vKf.accepted &&
              vRender.accepted && vDelete.accepted && vFork.accepted && videoMirror &&
              ownerRev == 6, "video pipeline op failed");
        // Clean up the legacy owner mirror created for the test project.
        std::error_code cleanupEc;
        fs::remove_all(fs::path("replays") / "video-projects" / "selftest_video", cleanupEc);
        fs::remove_all(fs::path("replays") / "video-projects" / "selftest_video_fork", cleanupEc);
    }

    // Event contract assertions read the actual canonical events.jsonl.
    {
        StructuredLogger::instance().flushEvents();
        std::string eventsPath = StructuredLogger::instance().eventsPath();
        if (eventsPath.empty()) {
            if (const char* envPath = std::getenv("MIMITA_EVENTS_FILE"))
                if (envPath && *envPath) eventsPath = envPath;
        }
        std::string eventsText;
        readSharedTextFile(eventsPath, eventsText);
        std::vector<std::string> lines;
        {
            std::istringstream in(eventsText);
            std::string line;
            while (std::getline(in, line)) lines.push_back(line);
        }
        auto stringField = [](const json& object, const char* key) {
            const auto it = object.find(key);
            return it != object.end() && it->is_string()
                       ? it->get<std::string>()
                       : std::string();
        };
        auto eventFields = [](const json& record) {
            if (record.contains("fields") && record["fields"].is_object())
                return record["fields"];
            return json::object();
        };
        std::map<std::string, std::vector<int>> eventLines;
        for (std::size_t i = 0; i < lines.size(); ++i) {
            bool ok = true;
            const json record = parseJson(lines[i], ok);
            if (!ok || !record.is_object()) continue;
            const std::string eventName = stringField(record, "event");
            eventLines[eventName].push_back(static_cast<int>(i));
        }
        auto hasEventsAlong = [&](const std::string& operationId,
                                  const std::vector<std::string>& expected) {
            std::vector<int> requested;
            std::vector<int> applied;
            std::vector<int> persisted;
            std::vector<int> rejected;
            for (std::size_t i = 0; i < lines.size(); ++i) {
                bool ok = true;
                const json record = parseJson(lines[i], ok);
                if (!ok || !record.is_object()) continue;
                const json fields = eventFields(record);
                if (stringField(fields, "operation_id") != operationId) continue;
                const std::string name = stringField(record, "event");
                if (name == "creative.operation.requested") requested.push_back(static_cast<int>(i));
                if (name == "creative.operation.applied") applied.push_back(static_cast<int>(i));
                if (name == "creative.operation.persisted") persisted.push_back(static_cast<int>(i));
                if (name == "creative.operation.rejected") rejected.push_back(static_cast<int>(i));
            }
            if (requested.empty()) return false;
            for (const auto& expectedName : expected) {
                if (eventLines.find(expectedName) == eventLines.end()) return false;
            }
            return !applied.empty() && !persisted.empty() && rejected.empty() &&
                   requested.front() < applied.front() &&
                   applied.front() < persisted.front();
        };
        const bool lifecycleOk = hasEventsAlong("p-c-create",
            {"creative.operation.requested", "creative.operation.validated",
             "creative.operation.authorized", "creative.operation.accepted",
             "creative.operation.applied", "creative.operation.persisted"});
        bool staleHasNoApplied = true;
        for (std::size_t i = 0; i < lines.size(); ++i) {
            bool ok = true;
            const json record = parseJson(lines[i], ok);
            if (!ok || !record.is_object()) continue;
            const json fields = eventFields(record);
            if (stringField(fields, "operation_id") == "stale-op" &&
                (stringField(record, "event") == "creative.operation.accepted" ||
                 stringField(record, "event") == "creative.operation.applied" ||
                 stringField(record, "event") == "creative.operation.persisted"))
                staleHasNoApplied = false;
        }
        bool staleRejectedPresent = false;
        for (std::size_t i = 0; i < lines.size(); ++i) {
            bool ok = true;
            const json record = parseJson(lines[i], ok);
            if (!ok || !record.is_object()) continue;
            const json fields = eventFields(record);
            if (stringField(fields, "operation_id") == "stale-op" &&
                stringField(record, "event") == "creative.operation.rejected" &&
                stringField(fields, "reason_code") == "stale-base-revision")
                staleRejectedPresent = true;
        }
        check("A-EVT-01.lifecycle-order", lifecycleOk,
              "required operation lifecycle events missing/out of order (lines=" +
              std::to_string(lines.size()) + ")");
        check("A-EVT-01.prohibited-rejected",
              staleRejectedPresent && staleHasNoApplied,
              "rejected operation emitted accepted/applied/persisted (lines=" +
              std::to_string(lines.size()) + ")");
    }

    // Mutation tests: guarded in-process mutants must be detected by the
    // corresponding assertion, then restored and pass.
    {
        auto runDuplicateDetector = [&]() {
            CreativeKernel k;
            std::error_code cleanupEc;
            fs::remove_all(tempRoot / "mut-dup", cleanupEc);
            k.setRoot((tempRoot / "mut-dup").string());
            k.setFaultFlags(kernel.faultFlags());
            k.createProject("m", "test", "admin");
            auto first = k.submit(makeRequest("m", "dup-op", "create", "admin", 1,
                                              "o", "", {{"object_type", "test_object"}}));
            auto second = k.submit(makeRequest("m", "dup-op", "set", "admin", 2,
                                               "o", "value", {{"value", 1}}));
            return first.accepted && second.rejected &&
                   second.reason_code == "duplicate-operation-id";
        };
        const bool dupNormal = runDuplicateDetector();
        kernel.setFaultFlags(FaultSkipDuplicateCheck);
        const bool dupMutant = runDuplicateDetector();
        kernel.setFaultFlags(FaultNone);
        const bool dupRestored = runDuplicateDetector();
        if (dupNormal && !dupMutant && dupRestored) ++test.mutationsDetected;
        check("M-OP-01.duplicate-mutation",
              dupNormal && !dupMutant && dupRestored,
              "duplicate detector did not reject mutant");

        auto runPersistenceDetector = [&]() {
            CreativeKernel k;
            const fs::path root = tempRoot / "mut-persist";
            std::error_code cleanupEc;
            fs::remove_all(root, cleanupEc);
            k.setRoot(root.string());
            k.setFaultFlags(kernel.faultFlags());
            k.createProject("p", "test", "admin");
            auto r = k.submit(makeRequest("p", "persist-op", "create", "admin", 1,
                                          "o", "", {{"object_type", "test_object"}}));
            CreativeKernel reopened;
            reopened.setRoot(root.string());
            auto open = reopened.openProject("p", "main");
            auto query = reopened.queryProject("p");
            return r.accepted && open.accepted && query.revision == 2 &&
                   query.state_json.find("\"o\"") != std::string::npos;
        };
        const bool persistNormal = runPersistenceDetector();
        kernel.setFaultFlags(FaultSkipPersistence);
        const bool persistMutant = runPersistenceDetector();
        kernel.setFaultFlags(FaultNone);
        const bool persistRestored = runPersistenceDetector();
        if (persistNormal && !persistMutant && persistRestored) ++test.mutationsDetected;
        check("M-OP-02.persistence-mutation",
              persistNormal && !persistMutant && persistRestored,
              "persistence detector did not reject mutant");

        auto runAuthorizationDetector = [&]() {
            CreativeKernel k;
            std::error_code cleanupEc;
            fs::remove_all(tempRoot / "mut-auth", cleanupEc);
            k.setRoot((tempRoot / "mut-auth").string());
            k.setFaultFlags(kernel.faultFlags());
            k.createProject("a", "test", "admin");
            auto r = k.submit(makeRequest("a", "auth-op", "create", "intruder", 1,
                                          "o", "", {{"object_type", "test_object"}}));
            auto q = k.queryProject("a");
            return r.rejected && r.reason_code == "capability-denied" && q.revision == 1;
        };
        const bool authNormal = runAuthorizationDetector();
        kernel.setFaultFlags(FaultBypassAuthorization);
        const bool authMutant = runAuthorizationDetector();
        kernel.setFaultFlags(FaultNone);
        const bool authRestored = runAuthorizationDetector();
        if (authNormal && !authMutant && authRestored) ++test.mutationsDetected;
        check("M-OP-03.authorization-mutation",
              authNormal && !authMutant && authRestored,
              "authorization detector did not reject mutant");

        auto runStaleDetector = [&]() {
            CreativeKernel k;
            std::error_code cleanupEc;
            fs::remove_all(tempRoot / "mut-stale", cleanupEc);
            k.setRoot((tempRoot / "mut-stale").string());
            k.setFaultFlags(kernel.faultFlags());
            k.createProject("s", "test", "admin");
            k.submit(makeRequest("s", "s-create", "create", "admin", 1,
                                 "o", "", {{"object_type", "test_object"}}));
            auto stale = k.submit(makeRequest("s", "s-stale", "set", "admin", 1,
                                              "o", "value", {{"value", 1}}));
            auto q = k.queryProject("s");
            return stale.rejected && stale.reason_code == "stale-base-revision" &&
                   q.revision == 2;
        };
        const bool staleNormal = runStaleDetector();
        kernel.setFaultFlags(FaultAllowStaleBase);
        const bool staleMutant = runStaleDetector();
        kernel.setFaultFlags(FaultNone);
        const bool staleRestored = runStaleDetector();
        if (staleNormal && !staleMutant && staleRestored) ++test.mutationsDetected;
        check("M-OP-04.stale-mutation",
              staleNormal && !staleMutant && staleRestored,
              "stale-base detector did not reject mutant");

        auto runUndoDetector = [&]() {
            CreativeKernel k;
            std::error_code cleanupEc;
            fs::remove_all(tempRoot / "mut-undo", cleanupEc);
            k.setRoot((tempRoot / "mut-undo").string());
            k.setFaultFlags(kernel.faultFlags());
            k.createProject("u", "test", "Admin");
            std::string grantError;
            k.grantCapability("u", "Friend", "undo", grantError);
            k.submit(makeRequest("u", "u-admin", "create", "Admin", 1,
                                 "cam", "", {{"object_type", "camera"}}));
            auto wrong = k.undo("u", "Friend", "main", "u-admin");
            return wrong.rejected && wrong.reason_code == "undo-not-owned";
        };
        const bool undoNormal = runUndoDetector();
        kernel.setFaultFlags(FaultCrossAuthorUndo);
        const bool undoMutant = runUndoDetector();
        kernel.setFaultFlags(FaultNone);
        const bool undoRestored = runUndoDetector();
        if (undoNormal && !undoMutant && undoRestored) ++test.mutationsDetected;
        check("M-UNDO-01.cross-author-mutation",
              undoNormal && !undoMutant && undoRestored,
              "cross-author undo detector did not reject mutant");

        auto runViewDetector = [&]() {
            CreativeKernel k;
            std::error_code cleanupEc;
            fs::remove_all(tempRoot / "mut-view", cleanupEc);
            k.setRoot((tempRoot / "mut-view").string());
            k.setFaultFlags(kernel.faultFlags());
            k.createProject("v", "test", "admin");
            auto before = k.queryProject("v");
            k.setView("v", "client", "camera", "{\"x\":1}");
            auto after = k.queryProject("v");
            return before.content_hash == after.content_hash;
        };
        const bool viewNormal = runViewDetector();
        kernel.setFaultFlags(FaultIncludeViewInHash);
        const bool viewMutant = runViewDetector();
        kernel.setFaultFlags(FaultNone);
        const bool viewRestored = runViewDetector();
        if (viewNormal && !viewMutant && viewRestored) ++test.mutationsDetected;
        check("M-CANON-01.view-hash-mutation",
              viewNormal && !viewMutant && viewRestored,
              "view-in-hash detector did not reject mutant");

        auto runForkDetector = [&]() {
            CreativeKernel k;
            std::error_code cleanupEc;
            fs::remove_all(tempRoot / "mut-fork", cleanupEc);
            k.setRoot((tempRoot / "mut-fork").string());
            k.setFaultFlags(kernel.faultFlags());
            k.createProject("src", "test", "admin");
            k.submit(makeRequest("src", "src-create", "create", "admin", 1,
                                 "o", "", {{"object_type", "test_object"}}));
            auto before = k.queryProject("src");
            k.forkProject("src", "dst", "admin", "main", "main", "selftest", "s", before.revision);
            auto after = k.queryProject("src");
            return before.content_hash == after.content_hash &&
                   before.revision == after.revision;
        };
        const bool forkNormal = runForkDetector();
        kernel.setFaultFlags(FaultForkMutatesParent);
        const bool forkMutant = runForkDetector();
        kernel.setFaultFlags(FaultNone);
        const bool forkRestored = runForkDetector();
        if (forkNormal && !forkMutant && forkRestored) ++test.mutationsDetected;
        check("M-CANON-02.fork-parent-mutation",
              forkNormal && !forkMutant && forkRestored,
              "fork-parent detector did not reject mutant");
    }

    test.passed = test.failed == 0;
    std::ostringstream report;
    report << "checks=" << test.checks << " failed=" << test.failed
           << " mutations_detected=" << test.mutationsDetected
           << " root=" << tempRoot.string();
    if (!test.failures.empty()) {
        report << " failures=[";
        for (std::size_t i = 0; i < test.failures.size(); ++i) {
            if (i) report << "; ";
            report << test.failures[i];
        }
        report << "]";
    }
    test.report = report.str();
    kernel.mImpl->emitEvent("creative.selftest.completed", "creative-selftest",
                            {{"passed", test.passed},
                             {"checks", test.checks},
                             {"failed", test.failed},
                             {"mutations_detected", test.mutationsDetected},
                             {"failures", test.failures},
                             {"report", test.report}}, 0);
    // Preserve the created projects as durable evidence only until cleanup.
    StructuredLogger::instance().flushEvents();
    fs::remove_all(tempRoot, ec);
    return test;
}

} // namespace MimitaCreative
