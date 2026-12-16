#include "replay/video-project-store.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cctype>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <limits>
#include <sstream>
#include <exception>
#include <unordered_map>
#include <unordered_set>
#include <utility>

#include <nlohmann/json.hpp>

#include "debug/structured-log.h"
#include "game/job-bridge-module.h"
#include "replay/replay-capture.h"
#include "worldproject/world-project-sha256.h"

namespace {

namespace fs = std::filesystem;
using json = nlohmann::json;

constexpr std::uint64_t kProjectTimebase = 1000000;
constexpr std::size_t kMaxProjectSources = 128;
constexpr std::size_t kMaxProjectTracks = 64;
constexpr std::size_t kMaxProjectClips = 4096;

std::atomic<bool> gProjectJobActive{false};
std::atomic<std::uint64_t> gProjectJobSequence{0};

struct JobResult {
    bool succeeded = false;
    std::string reason;
    std::uint64_t revision = 0;
    std::string contentHash;
    std::size_t missingSources = 0;
    bool previousRevisionActive = true;
};

struct LoadedProject {
    json document;
    fs::path path;
};

void writeEvent(const char* name, const std::string& projectId,
                const json& fields)
{
    StructuredLogger::instance().writeEvent(
        StructuredCategory::General, StructuredLevel::Important, name,
        projectId, "video project operation", 0, fields,
        __FILE__, __LINE__, __func__);
}

bool validId(const std::string& value)
{
    if (value.empty() || value.size() > 64) return false;
    return std::all_of(value.begin(), value.end(), [](unsigned char ch) {
        return (ch >= 'a' && ch <= 'z') || (ch >= '0' && ch <= '9') ||
               ch == '_' || ch == '-';
    });
}

bool isSha256(const std::string& value)
{
    return value.size() == 64 && std::all_of(value.begin(), value.end(),
        [](unsigned char ch) {
            return (ch >= '0' && ch <= '9') || (ch >= 'a' && ch <= 'f');
        });
}

fs::path projectDirectory(const std::string& projectId)
{
    return fs::path("replays") / "video-projects" / projectId;
}

std::string contentHash(const json& document)
{
    json content = document;
    content.erase("content_hash");
    return MimitaWorldProject::sha256Hex(content.dump());
}

std::string newJobId()
{
    const auto now = static_cast<std::uint64_t>(
        std::chrono::steady_clock::now().time_since_epoch().count());
    const auto sequence = ++gProjectJobSequence;
    std::ostringstream value;
    value << std::hex << now << '-' << sequence;
    return value.str();
}

void reportRejected(const std::string& projectId, const std::string& operation,
                    const std::string& clipId, const std::string& reason)
{
    writeEvent("video_editor.edit.rejected", projectId,
               {{"project_id", projectId}, {"operation", operation},
                {"clip_id", clipId}, {"reason", reason}});
}

void reportJobFinished(const std::string& jobId, const std::string& operation,
                       const std::string& projectId,
                       const JobResult& result)
{
    if (result.succeeded) {
        writeEvent("video_editor.project.job.completed", projectId,
                   {{"job_id", jobId}, {"operation", operation},
                    {"project_id", projectId}, {"revision", result.revision},
                    {"content_hash", result.contentHash},
                    {"result", "completed"},
                    {"missing_sources", result.missingSources}});
    } else {
        writeEvent("video_editor.project.job.failed", projectId,
                   {{"job_id", jobId}, {"operation", operation},
                    {"project_id", projectId}, {"reason", result.reason},
                    {"previous_revision_active",
                     result.previousRevisionActive}});
    }
}

template <typename Work>
bool enqueueProjectJob(const std::string& projectId,
                       const std::string& operation,
                       bool previousRevisionActive,
                       Work work, std::string& jobId, std::string& error)
{
    jobId = newJobId();
    bool expected = false;
    if (!gProjectJobActive.compare_exchange_strong(
            expected, true, std::memory_order_acq_rel)) {
        error = "another video project operation is already running";
        reportRejected(projectId, operation, "", error);
        writeEvent("video_editor.project.job.failed", projectId,
                   {{"job_id", jobId}, {"operation", operation},
                    {"project_id", projectId}, {"reason", error},
                    {"previous_revision_active", previousRevisionActive}});
        return false;
    }

    writeEvent("video_editor.project.job.queued", projectId,
               {{"job_id", jobId}, {"operation", operation},
                {"project_id", projectId}, {"revision", 0},
                {"content_hash", ""}, {"result", "queued"}});

    const std::string ownedJobId = jobId;
    const std::string ownedProjectId = projectId;
    const std::string ownedOperation = operation;
    const bool queued = mimita::game::runDetached(
        [ownedJobId, ownedProjectId, ownedOperation,
         previousRevisionActive, work = std::move(work)]() mutable {
            JobResult result;
            result.previousRevisionActive = previousRevisionActive;
            try {
                result = work();
            } catch (const std::exception& exception) {
                result.reason = exception.what();
                result.previousRevisionActive = previousRevisionActive;
            } catch (...) {
                result.reason = "unknown video project worker failure";
                result.previousRevisionActive = previousRevisionActive;
            }
            reportJobFinished(ownedJobId, ownedOperation,
                              ownedProjectId, result);
            gProjectJobActive.store(false, std::memory_order_release);
        },
        "video-project");

    if (!queued) {
        gProjectJobActive.store(false, std::memory_order_release);
        error = "host job service rejected the video project operation";
        reportRejected(projectId, operation, "", error);
        writeEvent("video_editor.project.job.failed", projectId,
                   {{"job_id", jobId}, {"operation", operation},
                    {"project_id", projectId}, {"reason", error},
                    {"previous_revision_active", previousRevisionActive}});
        return false;
    }
    return true;
}

std::string revisionFileName(std::uint64_t revision,
                             const std::string& hash)
{
    std::ostringstream name;
    name << "revision-" << std::setw(10) << std::setfill('0') << revision
         << '-' << hash << ".json";
    return name.str();
}

bool parseRevisionNumber(const std::string& name, std::uint64_t& revision)
{
    constexpr std::size_t kPrefix = sizeof("revision-") - 1;
    constexpr std::size_t kDigits = 10;
    if (name.size() < kPrefix + kDigits + 1 + 64 + 5 ||
        name.compare(0, kPrefix, "revision-") != 0 ||
        name[kPrefix + kDigits] != '-')
        return false;
    try {
        std::size_t consumed = 0;
        revision = std::stoull(name.substr(kPrefix, kDigits), &consumed);
        return consumed == kDigits;
    } catch (...) {
        return false;
    }
}

bool validateProject(const json& document, const std::string& projectId,
                     std::string& error)
{
    if (!document.is_object() || document.value("schema_version", 0) != 1 ||
        document.value("project_id", std::string()) != projectId ||
        !document.contains("revision") ||
        !document["revision"].is_number_unsigned() ||
        !document.contains("timebase") || !document["timebase"].is_object() ||
        document["timebase"].value("unit", std::string()) != "microsecond" ||
        document["timebase"].value("per_second", 0ull) != kProjectTimebase ||
        !document.contains("sources") || !document["sources"].is_array() ||
        !document.contains("tracks") || !document["tracks"].is_array() ||
        !document.contains("clips") || !document["clips"].is_array()) {
        error = "invalid video project document shape";
        return false;
    }
    const auto& sources = document["sources"];
    const auto& tracks = document["tracks"];
    const auto& clips = document["clips"];
    if (sources.size() > kMaxProjectSources || tracks.size() > kMaxProjectTracks ||
        clips.size() > kMaxProjectClips) {
        error = "video project exceeds source, track, or clip limit";
        return false;
    }

    std::unordered_map<std::string, std::uint64_t> sourceLimits;
    std::unordered_set<std::string> trackIds;
    for (const auto& source : sources) {
        const std::string id = source.value("source_id", std::string());
        const std::string path = source.value("path", std::string());
        const std::string hash = source.value("source_hash", std::string());
        const auto tickRate = source.value("source_tick_rate", 0u);
        const auto totalTicks = source.value("source_total_ticks", 0ull);
        if (!validId(id) || path.empty() || !isSha256(hash) || tickRate == 0 ||
            totalTicks == 0 || sourceLimits.count(id)) {
            error = "invalid or duplicate replay source record";
            return false;
        }
        sourceLimits.emplace(id, totalTicks);
    }
    for (const auto& track : tracks) {
        const std::string id = track.value("track_id", std::string());
        if (!validId(id) || !trackIds.insert(id).second) {
            error = "invalid or duplicate video track ID";
            return false;
        }
    }
    std::unordered_set<std::string> clipIds;
    for (const auto& clip : clips) {
        const std::string clipId = clip.value("clip_id", std::string());
        const std::string sourceId = clip.value("source_id", std::string());
        const std::string trackId = clip.value("track_id", std::string());
        const auto sourceIn = clip.value("source_in_tick", 0ull);
        const auto sourceOut = clip.value("source_out_tick", 0ull);
        const auto startUs = clip.value("start_us", 0ull);
        const auto durationUs = clip.value("duration_us", 0ull);
        if (!validId(clipId) || !clipIds.insert(clipId).second ||
            !sourceLimits.count(sourceId) || !trackIds.count(trackId) ||
            sourceIn >= sourceOut || sourceOut > sourceLimits[sourceId] ||
            durationUs == 0 || startUs >
                std::numeric_limits<std::uint64_t>::max() - durationUs) {
            error = "invalid video clip range, timing, or reference";
            return false;
        }
    }
    const std::string storedHash = document.value("content_hash", std::string());
    if (!isSha256(storedHash) || storedHash != contentHash(document)) {
        error = "video project content hash mismatch";
        return false;
    }
    return true;
}

bool loadRevision(const std::string& projectId,
                  std::optional<std::uint64_t> requestedRevision,
                  LoadedProject& loaded, std::string& error)
{
    const fs::path directory = projectDirectory(projectId);
    if (!fs::exists(directory)) {
        error = "video project does not exist";
        return false;
    }
    std::vector<std::pair<std::uint64_t, fs::path>> revisions;
    for (const auto& entry : fs::directory_iterator(directory)) {
        if (!entry.is_regular_file()) continue;
        std::uint64_t revision = 0;
        const std::string name = entry.path().filename().string();
        if (parseRevisionNumber(name, revision) &&
            (!requestedRevision || *requestedRevision == revision))
            revisions.emplace_back(revision, entry.path());
    }
    if (revisions.empty()) {
        error = requestedRevision ? "requested video project revision not found"
                                  : "video project has no saved revisions";
        return false;
    }
    const std::uint64_t selected = requestedRevision.value_or(
        std::max_element(revisions.begin(), revisions.end(),
            [](const auto& a, const auto& b) { return a.first < b.first; })->first);
    std::vector<fs::path> heads;
    for (const auto& candidate : revisions)
        if (candidate.first == selected) heads.push_back(candidate.second);
    if (heads.size() != 1) {
        error = "concurrent video project heads share one revision number";
        return false;
    }

    std::ifstream input(heads.front(), std::ios::binary);
    if (!input.is_open()) {
        error = "cannot open video project revision";
        return false;
    }
    try {
        input >> loaded.document;
    } catch (const std::exception& exception) {
        error = std::string("cannot parse video project revision: ") +
                exception.what();
        return false;
    }
    if (loaded.document.value("revision", 0ull) != selected ||
        !validateProject(loaded.document, projectId, error))
        return false;
    const std::string name = heads.front().filename().string();
    if (name != revisionFileName(selected,
            loaded.document.value("content_hash", std::string()))) {
        error = "video project revision filename hash mismatch";
        return false;
    }
    loaded.path = heads.front();
    return true;
}

bool saveRevision(const std::string& projectId, json& document,
                  std::uint64_t revision, const std::string& jobId,
                  std::string& contentHashOut, std::string& error)
{
    document["revision"] = revision;
    document.erase("content_hash");
    contentHashOut = contentHash(document);
    document["content_hash"] = contentHashOut;
    if (!validateProject(document, projectId, error)) return false;

    const fs::path directory = projectDirectory(projectId);
    std::error_code ec;
    fs::create_directories(directory, ec);
    if (ec) {
        error = "cannot create video project directory: " + ec.message();
        return false;
    }
    const fs::path target = directory / revisionFileName(revision, contentHashOut);
    fs::path temporary = target;
    temporary += ".tmp-" + jobId;
    {
        std::ofstream output(temporary, std::ios::binary | std::ios::trunc);
        if (!output.is_open()) {
            error = "cannot create temporary video project revision";
            return false;
        }
        const std::string bytes = document.dump(2) + "\n";
        output.write(bytes.data(), static_cast<std::streamsize>(bytes.size()));
        output.flush();
        if (!output.good()) {
            error = "cannot write complete video project revision";
            output.close();
            fs::remove(temporary, ec);
            return false;
        }
    }
    fs::rename(temporary, target, ec);
    if (ec) {
        error = "cannot publish immutable video project revision: " + ec.message();
        fs::remove(temporary, ec);
        return false;
    }
    return true;
}

bool readReplayMetadata(const VideoProjectStore::ReplayRange& range,
                        json& source, std::string& error)
{
    std::error_code ec;
    const fs::path canonical = fs::weakly_canonical(range.replayPath, ec);
    const fs::path sourcePath = ec ? fs::path(range.replayPath) : canonical;
    const auto initialSize = fs::file_size(sourcePath, ec);
    if (ec) {
        error = "replay source is missing or unreadable";
        return false;
    }
    const auto initialWriteTime = fs::last_write_time(sourcePath, ec);
    if (ec) {
        error = "cannot inspect replay source timestamp";
        return false;
    }
    std::ifstream input(sourcePath, std::ios::binary);
    if (!input.is_open()) {
        error = "replay source is missing or unreadable";
        return false;
    }
    std::string firstLine;
    std::getline(input, firstLine);
    bool isStream = false;
    if (!firstLine.empty()) {
        const json probe = json::parse(firstLine, nullptr, false);
        if (probe.is_object() && probe.value("r", probe.value("record", std::string())) == "header" &&
            probe.value("format", std::string()) == ReplayCapture::kStreamFormat)
            isStream = true;
    }
    if (isStream) {
        std::string reason;
        std::string hash;
        if (!ReplayCapture::validateSourceBeforeLoad(sourcePath.string(), nullptr,
                                                     &reason, &hash)) {
            error = "replay source validation failed: " + reason;
            return false;
        }
        input.clear();
        input.seekg(0, std::ios::end);
        const std::streamoff endPos = input.tellg();
        if (endPos <= 0) {
            error = "replay source is empty";
            return false;
        }
        const std::streamoff chunk = std::min<std::streamoff>(1024 * 1024, endPos);
        input.seekg(endPos - chunk, std::ios::beg);
        std::string tail(static_cast<std::size_t>(chunk), '\0');
        input.read(tail.data(), chunk);
        const std::size_t tailEnd = tail.find_last_not_of("\r\n");
        if (tailEnd == std::string::npos) {
            error = "replay source footer is missing";
            return false;
        }
        const std::size_t previous = tail.rfind('\n', tailEnd);
        const std::size_t start = previous == std::string::npos ? 0 : previous + 1;
        json header = json::parse(firstLine, nullptr, false);
        json footer = json::parse(tail.substr(start, tailEnd - start + 1), nullptr, false);
        if (!header.is_object() || header.is_discarded() ||
            !footer.is_object() || footer.is_discarded()) {
            error = "replay source header/footer is invalid";
            return false;
        }
        const std::uint64_t tickRate = header.value("tick_rate", 0ull);
        const std::uint64_t totalTicks = footer.value("total_ticks", 0ull);
        if (tickRate == 0 || totalTicks == 0 ||
            tickRate > std::numeric_limits<std::uint32_t>::max() ||
            totalTicks > std::numeric_limits<std::uint32_t>::max() ||
            range.sourceInTick >= range.sourceOutTick ||
            range.sourceOutTick > totalTicks) {
            error = "replay source tick range is empty or outside its header";
            return false;
        }
        const auto finalSize = fs::file_size(sourcePath, ec);
        const auto finalWriteTime = fs::last_write_time(sourcePath, ec);
        if (ec || finalSize != initialSize || finalWriteTime != initialWriteTime) {
            error = "replay source changed while being validated";
            return false;
        }
        source = {
            {"source_id", range.sourceId}, {"source_kind", "replay"},
            {"path", sourcePath.string()}, {"source_hash", hash},
            {"source_tick_rate", tickRate}, {"source_total_ticks", totalTicks},
            {"source_format", "c05-schema-v2"},
            {"replay_schema_version", header.value("schema_version", 0)},
            {"record_id", header.value("record_id", footer.value("record_id", std::string()))},
            {"map_name", header.value("map_name", std::string())},
            {"map_path", header.value("map_path", std::string())},
            {"direct_import", true}};
        return true;
    }
    input.clear();
    input.seekg(0, std::ios::beg);
    json replay;
    try {
        const json::parser_callback_t keepHeaderOnly =
            [](int depth, json::parse_event_t event, json& parsed) {
                if (depth == 1 && event == json::parse_event_t::key)
                    return parsed == "header";
                return true;
            };
        replay = json::parse(input, keepHeaderOnly);
    } catch (const std::exception& exception) {
        error = std::string("replay source JSON is invalid: ") + exception.what();
        return false;
    }
    if (!replay.contains("header") || !replay["header"].is_object()) {
        error = "replay source has no valid header";
        return false;
    }
    const auto& header = replay["header"];
    const std::uint64_t tickRate = header.value("tickRate", 0ull);
    const std::uint64_t totalTicks = header.value("tickCount", 0ull);
    if (tickRate == 0 || totalTicks == 0 ||
        tickRate > std::numeric_limits<std::uint32_t>::max() ||
        totalTicks > std::numeric_limits<std::uint32_t>::max() ||
        range.sourceInTick >= range.sourceOutTick ||
        range.sourceOutTick > totalTicks) {
        error = "replay source tick range is empty or outside its header";
        return false;
    }
    std::string hashError;
    const std::string hash = MimitaWorldProject::sha256File(
        sourcePath.string(), &hashError);
    if (!isSha256(hash)) {
        error = hashError.empty() ? "cannot hash replay source" : hashError;
        return false;
    }
    const auto finalSize = fs::file_size(sourcePath, ec);
    const auto finalWriteTime = fs::last_write_time(sourcePath, ec);
    if (ec || finalSize != initialSize || finalWriteTime != initialWriteTime) {
        error = "replay source changed while being validated";
        return false;
    }
    source = {
        {"source_id", range.sourceId}, {"source_kind", "replay"},
        {"path", sourcePath.string()}, {"source_hash", hash},
        {"source_tick_rate", tickRate}, {"source_total_ticks", totalTicks}};
    return true;
}

bool sourceHashCurrent(const json& source, bool& exists, std::string& actual,
                       std::string& error)
{
    const std::string path = source.value("path", std::string());
    std::error_code ec;
    exists = fs::is_regular_file(path, ec) && !ec;
    if (!exists) return true;
    actual = MimitaWorldProject::sha256File(path, &error);
    return isSha256(actual);
}

std::uint64_t tickToMs(std::uint64_t tick, std::uint64_t tickRate)
{
    if (tickRate == 0) return 0;
    return (tick * 1000 + tickRate / 2) / tickRate;
}

} // namespace

namespace VideoProjectStore {

bool queueCreate(const std::string& projectId, std::string& jobId,
                 std::string& error)
{
    if (!validId(projectId)) {
        error = "project ID must use 1-64 lowercase letters, digits, '_' or '-'";
        reportRejected(projectId, "create", "", error);
        return false;
    }
    return enqueueProjectJob(projectId, "create", false,
        [projectId]() {
            JobResult result;
            result.previousRevisionActive = false;
            const fs::path directory = projectDirectory(projectId);
            std::error_code ec;
            if (fs::exists(directory, ec) && !ec) {
                result.previousRevisionActive = true;
                result.reason = "video project ID already exists";
                return result;
            }
            json document = {
                {"schema_version", 1}, {"project_id", projectId},
                {"revision", 0}, {"timebase", {
                    {"unit", "microsecond"}, {"per_second", kProjectTimebase}}},
                {"sources", json::array()}, {"tracks", json::array()},
                {"clips", json::array()}};
            std::string error;
            if (!saveRevision(projectId, document, 1, newJobId(),
                              result.contentHash, error)) {
                result.reason = error;
                return result;
            }
            result.succeeded = true;
            result.revision = 1;
            writeEvent("video_editor.project.saved", projectId,
                       {{"project_id", projectId}, {"revision", 1},
                        {"content_hash", result.contentHash},
                        {"clip_count", 0}, {"track_count", 0},
                        {"result", "created"}});
            return result;
        }, jobId, error);
}

bool queueAddReplays(const std::string& projectId,
                     const std::string& trackId,
                     const std::vector<ReplayRange>& ranges,
                     std::string& jobId, std::string& error)
{
    if (!validId(projectId) || !validId(trackId) || ranges.empty() ||
        ranges.size() > kMaxProjectClips) {
        error = "invalid project, track, or replay range list";
        reportRejected(projectId, "add_replays", "", error);
        return false;
    }
    std::unordered_set<std::string> requestedClipIds;
    for (const auto& range : ranges) {
        if (!validId(range.clipId) || !validId(range.sourceId) ||
            !validId(range.trackId) || range.trackId != trackId ||
            range.replayPath.empty() || range.sourceInTick >= range.sourceOutTick ||
            !requestedClipIds.insert(range.clipId).second) {
            error = "replay range contains an invalid or duplicate ID or range";
            reportRejected(projectId, "add_replays", range.clipId, error);
            return false;
        }
    }
    const std::vector<ReplayRange> ownedRanges = ranges;
    return enqueueProjectJob(projectId, "add_replays", true,
        [projectId, trackId, ownedRanges]() {
            JobResult result;
            LoadedProject loaded;
            std::string error;
            if (!loadRevision(projectId, std::nullopt, loaded, error)) {
                result.reason = error;
                return result;
            }
            json document = loaded.document;
            auto& sources = document["sources"];
            auto& tracks = document["tracks"];
            auto& clips = document["clips"];
            std::unordered_set<std::string> existingClipIds;
            std::unordered_map<std::string, json> sourceById;
            std::unordered_set<std::string> trackIds;
            std::unordered_map<std::string, std::string> trackKinds;
            for (const auto& clip : clips)
                existingClipIds.insert(clip.value("clip_id", std::string()));
            for (const auto& source : sources)
                sourceById.emplace(source.value("source_id", std::string()), source);
            for (const auto& track : tracks) {
                const std::string id = track.value("track_id", std::string());
                trackIds.insert(id);
                trackKinds.emplace(id, track.value("kind", std::string()));
            }

            std::vector<json> addedClips;
            std::vector<std::uint64_t> tickRates;
            for (const auto& range : ownedRanges) {
                if (existingClipIds.count(range.clipId)) {
                    result.reason = "clip ID already exists in the project";
                    reportRejected(projectId, "add_replays", range.clipId,
                                   result.reason);
                    return result;
                }
                json source;
                if (!readReplayMetadata(range, source, error)) {
                    result.reason = error;
                    reportRejected(projectId, "add_replays", range.clipId,
                                   error);
                    if (error.find("tick range") == std::string::npos) {
                        writeEvent("video_editor.media.missing", projectId,
                                   {{"project_id", projectId},
                                    {"clip_id", range.clipId},
                                    {"source_id", range.sourceId},
                                    {"source_hash", ""}, {"reason", error}});
                    }
                    return result;
                }
                const std::string sourceId = source["source_id"].get<std::string>();
                auto existingSource = sourceById.find(sourceId);
                if (existingSource == sourceById.end()) {
                    sources.push_back(source);
                    sourceById.emplace(sourceId, source);
                } else if (existingSource->second.value("source_hash", "") !=
                               source.value("source_hash", "") ||
                           existingSource->second.value("path", "") !=
                               source.value("path", "")) {
                    result.reason = "source ID already refers to a different replay";
                    reportRejected(projectId, "add_replays", range.clipId,
                                   result.reason);
                    return result;
                }
                if (!trackIds.count(trackId)) {
                    tracks.push_back({{"track_id", trackId}, {"kind", "video"},
                                      {"order", tracks.size()}});
                    trackIds.insert(trackId);
                    trackKinds.emplace(trackId, "video");
                } else if (trackKinds[trackId] != "video") {
                    result.reason = "replay clips require a video track";
                    reportRejected(projectId, "add_replays", range.clipId,
                                   result.reason);
                    return result;
                }
                const std::uint64_t tickRate = source["source_tick_rate"].get<std::uint64_t>();
                const std::uint64_t tickSpan = range.sourceOutTick - range.sourceInTick;
                if (tickSpan >
                    (std::numeric_limits<std::uint64_t>::max() - tickRate / 2) /
                        kProjectTimebase) {
                    result.reason = "replay clip duration overflows";
                    reportRejected(projectId, "add_replays", range.clipId,
                                   result.reason);
                    return result;
                }
                const std::uint64_t durationUs =
                    (tickSpan * kProjectTimebase + tickRate / 2) / tickRate;
                if (durationUs == 0 || range.startUs >
                    std::numeric_limits<std::uint64_t>::max() - durationUs) {
                    result.reason = "replay clip timeline range overflows";
                    reportRejected(projectId, "add_replays", range.clipId,
                                   result.reason);
                    return result;
                }
                json clip = {
                    {"clip_id", range.clipId}, {"source_id", range.sourceId},
                    {"track_id", trackId}, {"source_in_tick", range.sourceInTick},
                    {"source_out_tick", range.sourceOutTick},
                    {"start_us", range.startUs}, {"duration_us", durationUs},
                    {"playback_speed", {{"numerator", 1}, {"denominator", 1}}},
                    {"camera_keyframes", json::array()}};
                clips.push_back(clip);
                existingClipIds.insert(range.clipId);
                addedClips.push_back(std::move(clip));
                tickRates.push_back(tickRate);
            }
            if (sources.size() > kMaxProjectSources ||
                tracks.size() > kMaxProjectTracks ||
                clips.size() > kMaxProjectClips) {
                result.reason = "video project source, track, or clip limit exceeded";
                reportRejected(projectId, "add_replays", "", result.reason);
                return result;
            }
            const std::uint64_t nextRevision =
                document.value("revision", 0ull) + 1;
            if (nextRevision == 0 || !saveRevision(projectId, document,
                    nextRevision, newJobId(), result.contentHash, error)) {
                result.reason = error.empty() ? "project revision overflow" : error;
                return result;
            }
            result.succeeded = true;
            result.revision = nextRevision;
            for (std::size_t i = 0; i < addedClips.size(); ++i) {
                const auto& clip = addedClips[i];
                const auto& range = ownedRanges[i];
                const auto source = sourceById.at(range.sourceId);
                const std::uint64_t tickRate = tickRates[i];
                writeEvent("video_editor.clip.added", projectId,
                           {{"project_id", projectId},
                            {"clip_id", range.clipId},
                            {"source_kind", "replay"},
                            {"source_id", range.sourceId},
                            {"source_hash", source.value("source_hash", "")},
                            {"in_ms", tickToMs(range.sourceInTick, tickRate)},
                            {"out_ms", tickToMs(range.sourceOutTick, tickRate)},
                            {"track_id", trackId},
                            {"start_us", clip.value("start_us", 0ull)}});
            }
            writeEvent("video_editor.project.saved", projectId,
                       {{"project_id", projectId}, {"revision", nextRevision},
                        {"content_hash", result.contentHash},
                        {"clip_count", clips.size()},
                        {"track_count", tracks.size()}, {"result", "saved"}});
            return result;
        }, jobId, error);
}

bool queueOpen(const std::string& projectId,
               std::optional<std::uint64_t> revision,
               std::string& jobId, std::string& error)
{
    if (!validId(projectId) || (revision && *revision == 0)) {
        error = "invalid video project ID or revision";
        reportRejected(projectId, "open", "", error);
        return false;
    }
    return enqueueProjectJob(projectId, "open", true,
        [projectId, revision]() {
            JobResult result;
            LoadedProject loaded;
            std::string error;
            if (!loadRevision(projectId, revision, loaded, error)) {
                result.reason = error;
                return result;
            }
            std::unordered_map<std::string, json> sources;
            for (const auto& source : loaded.document["sources"])
                sources.emplace(source.value("source_id", std::string()), source);
            std::unordered_set<std::string> missingSources;
            for (const auto& entry : sources) {
                bool exists = false;
                std::string actualHash;
                std::string hashError;
                if (!sourceHashCurrent(entry.second, exists, actualHash, hashError)) {
                    result.reason = hashError.empty() ? "cannot verify replay source" : hashError;
                    std::string clipId;
                    for (const auto& clip : loaded.document["clips"]) {
                        if (clip.value("source_id", std::string()) == entry.first) {
                            clipId = clip.value("clip_id", std::string());
                            break;
                        }
                    }
                    writeEvent("video_editor.media.missing", projectId,
                               {{"project_id", projectId}, {"clip_id", clipId},
                                {"source_id", entry.first},
                                {"source_hash", entry.second.value("source_hash", "")},
                                {"reason", result.reason}});
                    return result;
                }
                if (!exists || actualHash !=
                    entry.second.value("source_hash", std::string())) {
                    missingSources.insert(entry.first);
                    std::string clipId;
                    for (const auto& clip : loaded.document["clips"]) {
                        if (clip.value("source_id", std::string()) == entry.first) {
                            clipId = clip.value("clip_id", std::string());
                            break;
                        }
                    }
                    writeEvent("video_editor.media.missing", projectId,
                               {{"project_id", projectId}, {"clip_id", clipId},
                                {"source_id", entry.first},
                                {"source_hash", entry.second.value("source_hash", "")},
                                {"reason", exists ? "source_hash_mismatch" : "source_missing"}});
                }
            }
            result.succeeded = true;
            result.revision = loaded.document.value("revision", 0ull);
            result.contentHash = loaded.document.value("content_hash", std::string());
            result.missingSources = missingSources.size();
            writeEvent("video_editor.project.opened", projectId,
                       {{"project_id", projectId}, {"revision", result.revision},
                        {"content_hash", result.contentHash},
                        {"clip_count", loaded.document["clips"].size()},
                        {"track_count", loaded.document["tracks"].size()},
                        {"missing_sources", result.missingSources},
                        {"result", "opened"}});
            return result;
        }, jobId, error);
}

void rejectEdit(const std::string& projectId, const std::string& operation,
                const std::string& clipId, const std::string& reason)
{
    reportRejected(projectId, operation, clipId, reason);
}

bool createProjectSync(const std::string& projectId,
                       std::string& contentHash,
                       std::uint64_t& revision,
                       std::string& error)
{
    if (!validId(projectId)) {
        error = "project ID must use 1-64 lowercase letters, digits, '_' or '-'";
        return false;
    }
    const fs::path directory = projectDirectory(projectId);
    std::error_code ec;
    if (fs::exists(directory, ec) && !ec) {
        error = "video project ID already exists";
        return false;
    }
    json document = {
        {"schema_version", 1}, {"project_id", projectId},
        {"revision", 0}, {"timebase", {
            {"unit", "microsecond"}, {"per_second", kProjectTimebase}}},
        {"sources", json::array()}, {"tracks", json::array()},
        {"clips", json::array()}};
    if (!saveRevision(projectId, document, 1, newJobId(), contentHash, error))
        return false;
    revision = 1;
    return true;
}

bool prepareReplayImportSync(const ReplayRange& range,
                             std::string& sourceJson,
                             std::string& clipJson,
                             std::string& error)
{
    if (!validId(range.clipId) || !validId(range.sourceId) ||
        !validId(range.trackId) || range.replayPath.empty() ||
        range.sourceInTick >= range.sourceOutTick) {
        error = "replay range contains an invalid ID or range";
        return false;
    }
    json source;
    if (!readReplayMetadata(range, source, error))
        return false;
    const std::uint64_t tickRate = source.value("source_tick_rate", 0ull);
    const std::uint64_t tickSpan = range.sourceOutTick - range.sourceInTick;
    if (tickRate == 0 ||
        tickSpan > (std::numeric_limits<std::uint64_t>::max() - tickRate / 2) /
                       kProjectTimebase) {
        error = "replay clip duration overflows";
        return false;
    }
    const std::uint64_t durationUs =
        (tickSpan * kProjectTimebase + tickRate / 2) / tickRate;
    if (durationUs == 0 ||
        range.startUs > std::numeric_limits<std::uint64_t>::max() - durationUs) {
        error = "replay clip timeline range overflows";
        return false;
    }
    json clip = {
        {"clip_id", range.clipId}, {"source_id", range.sourceId},
        {"track_id", range.trackId}, {"source_in_tick", range.sourceInTick},
        {"source_out_tick", range.sourceOutTick},
        {"start_us", range.startUs}, {"duration_us", durationUs},
        {"playback_speed", {{"numerator", 1}, {"denominator", 1}}},
        {"camera_keyframes", json::array()}};
    sourceJson = source.dump();
    clipJson = clip.dump();
    return true;
}

bool validateDocumentSync(const std::string& projectId,
                          const std::string& documentJson,
                          std::string& contentHash,
                          std::string& error)
{
    json document;
    try {
        document = json::parse(documentJson);
    } catch (const std::exception& exception) {
        error = std::string("cannot parse video project document: ") +
                exception.what();
        return false;
    }
    if (!validateProject(document, projectId, error))
        return false;
    contentHash = document.value("content_hash", std::string());
    return true;
}

bool saveDocumentSync(const std::string& projectId,
                      const std::string& documentJson,
                      std::uint64_t revision,
                      std::string& contentHash,
                      std::string& documentJsonOut,
                      std::string& error)
{
    if (!validId(projectId) || revision == 0) {
        error = "invalid video project ID or revision";
        return false;
    }
    json document;
    try {
        document = json::parse(documentJson);
    } catch (const std::exception& exception) {
        error = std::string("cannot parse video project document: ") +
                exception.what();
        return false;
    }
    if (!saveRevision(projectId, document, revision, newJobId(),
                      contentHash, error))
        return false;
    documentJsonOut = document.dump();
    return true;
}

bool loadDocumentSync(const std::string& projectId,
                      std::optional<std::uint64_t> revision,
                      std::string& documentJson,
                      std::uint64_t& revisionOut,
                      std::string& contentHash,
                      std::string& error)
{
    if (!validId(projectId) || (revision && *revision == 0)) {
        error = "invalid video project ID or revision";
        return false;
    }
    LoadedProject loaded;
    if (!loadRevision(projectId, revision, loaded, error))
        return false;
    revisionOut = loaded.document.value("revision", 0ull);
    contentHash = loaded.document.value("content_hash", std::string());
    documentJson = loaded.document.dump();
    return true;
}

} // namespace VideoProjectStore
