// Luau-facing model/session/job service implementation.
#include "ai/model-service.h"
#include "perf/vehicle-ai-tick-profiler.h"

#include "ai/model-runtime.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstdlib>
#include <deque>
#include <filesystem>
#include <mutex>
#include <thread>
#include <unordered_map>

namespace {

using json = nlohmann::json;

std::string repoPath(const std::string& relative)
{
    if (const char* root = std::getenv("MIMITA_REPO_ROOT"); root && *root) {
        const std::filesystem::path candidate =
            std::filesystem::path(root) / relative;
        if (std::filesystem::exists(candidate))
            return candidate.string();
    }
    std::error_code ec;
    if (std::filesystem::exists(relative, ec))
        return relative;
    std::filesystem::path dir = std::filesystem::current_path(ec);
    for (int i = 0; i < 8 && !dir.empty(); ++i) {
        const std::filesystem::path candidate = dir / relative;
        if (std::filesystem::exists(candidate, ec))
            return candidate.string();
        const std::filesystem::path parent = dir.parent_path();
        if (parent == dir)
            break;
        dir = parent;
    }
    return relative;
}

std::string defaultRuntimeDll()
{
    if (const char* env = std::getenv("MIMITA_ONNXRUNTIME_DLL"); env && *env)
        return env;
    const char* candidates[] = {
        "models/onnxruntime/1.24.3/onnxruntime.dll",
        "build/deps/onnxruntime/1.24.3/onnxruntime.dll",
        "third_party/onnxruntime/windows-x64/onnxruntime.dll",
    };
    for (const char* candidate : candidates)
        if (std::filesystem::exists(repoPath(candidate)))
            return repoPath(candidate);
    return repoPath(candidates[1]);
}

std::atomic<ModelService::EventSink> gEventSink{nullptr};

void emitEvent(const char* name, const std::string& reason, uint32_t tick,
               const json& fields)
{
    if (ModelService::EventSink sink = gEventSink.load(std::memory_order_acquire))
        sink(name, reason.c_str(), tick, fields);
}

} // namespace

struct ModelService::Impl {
    mutable std::mutex mutex;
    std::condition_variable cv;
    std::thread worker;
    bool stopping = false;

    struct ModelEntry {
        uint64_t handle = 0;
        ModelManifest manifest;
        std::string manifestPath;
    };
    std::unordered_map<uint64_t, ModelEntry> models;
    std::unordered_map<std::string, uint64_t> modelKeys;
    uint64_t nextModelHandle = 1;

    struct SessionEntry {
        uint64_t handle = 0;
        uint64_t modelHandle = 0;
        int batch = 1;
    };
    std::unordered_map<uint64_t, SessionEntry> sessions;
    uint64_t nextSessionHandle = 1;

    struct Job {
        uint64_t handle = 0;
        uint64_t sessionHandle = 0;
        uint64_t modelHandle = 0;
        int batch = 1;
        uint32_t tick = 0;
        std::chrono::steady_clock::time_point enqueuedAt;
        std::vector<float> input;
        std::string modelId;
    };
    std::deque<Job> queue;
    struct JobResult {
        std::string status; // ready | failed
        uint32_t tick = 0;
        uint32_t observationTick = 0;
        int batch = 0;
        std::string modelId;
        std::string error;
        double durationMs = 0.0;
        double queueAgeMs = 0.0;
        std::vector<float> logits;
    };
    std::unordered_map<uint64_t, JobResult> results;
    uint64_t nextJobHandle = 1;

    Impl()
    {
        worker = std::thread([this]() { workerLoop(); });
    }

    ~Impl()
    {
        stopWorker();
    }

    void stopWorker()
    {
        {
            std::lock_guard<std::mutex> lock(mutex);
            stopping = true;
            cv.notify_all();
        }
        if (worker.joinable())
            worker.join();
    }

    void workerLoop()
    {
        for (;;) {
            Job job;
            {
                std::unique_lock<std::mutex> lock(mutex);
                cv.wait(lock, [this]() { return stopping || !queue.empty(); });
                if (stopping && queue.empty())
                    return;
                job = std::move(queue.front());
                queue.pop_front();
            }
            const auto start = std::chrono::steady_clock::now();
            const double queueAgeMs = std::chrono::duration<double, std::milli>(
                start - job.enqueuedAt).count();
            std::vector<float> logits;
            std::string error;
            const bool ok = ModelRuntime::shared().infer(
                job.modelHandle, job.input.data(), job.batch, &logits, &error);
            const double durationMs = std::chrono::duration<double, std::milli>(
                std::chrono::steady_clock::now() - start).count();
            JobResult result;
            result.status = ok ? "ready" : "failed";
            result.tick = job.tick;
            result.observationTick = job.tick;
            result.batch = job.batch;
            result.modelId = job.modelId;
            result.error = error;
            result.durationMs = durationMs;
            result.queueAgeMs = queueAgeMs;
            if (ok)
                result.logits = std::move(logits);
            emitEvent("vehicle.ai.inference", ok ? "ready" : "failed", job.tick,
                      json{{"tick", job.tick}, {"job_id", job.handle}, {"bot_id", 0},
                           {"duration_ms", durationMs},
                           {"queue_age_ms", queueAgeMs}, {"batch", job.batch},
                           {"status", result.status}, {"model_id", job.modelId},
                           {"session_id", job.sessionHandle}});
            {
                std::lock_guard<std::mutex> lock(mutex);
                results.emplace(job.handle, std::move(result));
            }
        }
    }
};

ModelService::ModelService() : mImpl(new Impl()) {}

ModelService::~ModelService()
{
    shutdown();
    delete mImpl;
}

ModelService& ModelService::instance()
{
    static ModelService service;
    return service;
}

void ModelService::setEventSink(EventSink sink)
{
    gEventSink.store(sink, std::memory_order_release);
}

void ModelService::shutdown()
{
    // Stop the background worker; the runtime's own static teardown releases
    // sessions and unloads the DLL after worker threads are gone.
    mImpl->stopWorker();
}

json ModelService::loadModel(const std::string& manifestId, std::string* error)
{
    if (manifestId.empty() || manifestId.find('/') != std::string::npos ||
        manifestId.find('\\') != std::string::npos ||
        manifestId.find("..") != std::string::npos) {
        if (error) *error = "invalid manifest id";
        emitEvent("vehicle.ai.model_loaded", "invalid id", 0,
                  json{{"model_id", manifestId}, {"hashes_ok", false},
                       {"duration_ms", 0.0}, {"team_sizes", json::array()}});
        return json();
    }
    std::lock_guard<std::mutex> lock(mImpl->mutex);
    const std::string manifestPath =
        repoPath("config/models/" + manifestId + ".json");
    ModelRuntime& runtime = ModelRuntime::shared();
    if (!runtime.isInitialized()) {
        std::string initError;
        if (!runtime.initialize(defaultRuntimeDll(), &initError)) {
            if (error) *error = initError;
            emitEvent("vehicle.ai.model_loaded", initError, 0,
                      json{{"model_id", manifestId}, {"hashes_ok", false},
                           {"duration_ms", 0.0}, {"team_sizes", json::array()}});
            return json();
        }
    }
    auto existing = mImpl->modelKeys.find(manifestId);
    if (existing != mImpl->modelKeys.end()) {
        const auto& entry = mImpl->models.at(existing->second);
        json out = json{{"model", entry.handle}, {"id", entry.manifest.id},
                        {"version", entry.manifest.version},
                        {"team_sizes", entry.manifest.declaredTeamSizes},
                        {"decision_interval_ticks", entry.manifest.decisionIntervalTicks},
                        {"cached", true}};
        return out;
    }
    const auto start = std::chrono::steady_clock::now();
    std::string loadError;
    const uint64_t handle = runtime.loadModel(manifestPath, &loadError);
    const double durationMs = std::chrono::duration<double, std::milli>(
        std::chrono::steady_clock::now() - start).count();
    if (handle == 0) {
        if (error) *error = loadError;
        json fields{{"model_id", manifestId}, {"hashes_ok", false},
                    {"duration_ms", durationMs}, {"team_sizes", json::array()},
                    {"error", loadError}};
        emitEvent("vehicle.ai.model_loaded", loadError, 0, fields);
        return json();
    }
    const ModelManifest* manifest = runtime.modelManifest(handle);
    Impl::ModelEntry entry;
    entry.handle = handle;
    entry.manifest = *manifest;
    entry.manifestPath = manifestPath;
    mImpl->modelKeys[manifestId] = handle;
    mImpl->models.emplace(handle, entry);
    if (mImpl->nextModelHandle <= handle)
        mImpl->nextModelHandle = handle + 1;
    json fields{{"model_id", manifest->id}, {"version", manifest->version},
                {"hashes_ok", true}, {"duration_ms", durationMs},
                {"team_sizes", manifest->declaredTeamSizes}};
    emitEvent("vehicle.ai.model_loaded", "model loaded and verified", 0, fields);
    return json{{"model", handle}, {"id", manifest->id},
                {"version", manifest->version},
                {"attribution", manifest->attribution},
                {"license", manifest->licenseSpdx},
                {"team_sizes", manifest->declaredTeamSizes},
                {"decision_interval_ticks", manifest->decisionIntervalTicks},
                {"cached", false}};
}

json ModelService::createSession(uint64_t modelHandle, const json& shape,
                                 std::string* error)
{
    std::lock_guard<std::mutex> lock(mImpl->mutex);
    auto it = mImpl->models.find(modelHandle);
    if (it == mImpl->models.end()) {
        if (error) *error = "unknown model handle";
        return json();
    }
    const ModelManifest& manifest = it->second.manifest;
    int batch = 1;
    bool shapeOk = false;
    if (shape.is_array()) {
        if (shape.size() == 2 && shape[1] == manifest.inputShape[1]) {
            if (shape[0].is_string() && shape[0] == "batch") {
                shapeOk = true;
            } else if (shape[0].is_number_integer() &&
                       shape[0].get<int>() >= 1) {
                batch = shape[0].get<int>();
                shapeOk = true;
            }
        } else if (shape.size() == 1 && shape[0] == manifest.inputShape[1]) {
            shapeOk = true;
        }
    } else if (shape.is_null()) {
        shapeOk = true;
    }
    if (!shapeOk) {
        if (error) *error = "shape must match model input [batch, 462]";
        return json();
    }
    Impl::SessionEntry entry;
    entry.handle = mImpl->nextSessionHandle++;
    entry.modelHandle = modelHandle;
    entry.batch = batch;
    mImpl->sessions.emplace(entry.handle, entry);
    return json{{"session", entry.handle}, {"model", modelHandle},
                {"batch", batch}, {"input_dim", manifest.inputShape[1]},
                {"output_dim", manifest.outputShape[1]}};
}

bool ModelService::destroySession(uint64_t sessionHandle)
{
    std::lock_guard<std::mutex> lock(mImpl->mutex);
    return mImpl->sessions.erase(sessionHandle) != 0;
}

json ModelService::infer(uint64_t sessionHandle, const std::vector<float>& tensor,
                         uint32_t tick, std::string* error)
{
    MimitaPerf::Scope scheduleScope(
        &MimitaPerf::counters().inferenceScheduleUs);
    std::lock_guard<std::mutex> lock(mImpl->mutex);
    auto it = mImpl->sessions.find(sessionHandle);
    if (it == mImpl->sessions.end()) {
        if (error) *error = "unknown session handle";
        return json();
    }
    auto modelIt = mImpl->models.find(it->second.modelHandle);
    if (modelIt == mImpl->models.end()) {
        if (error) *error = "session model missing";
        return json();
    }
    const int inputDim = static_cast<int>(modelIt->second.manifest.inputShape[1]);
    if (inputDim <= 0 || tensor.empty() ||
        tensor.size() % static_cast<size_t>(inputDim) != 0) {
        if (error) *error = "tensor length must be batch * model input dim";
        return json();
    }
    const int batch = static_cast<int>(tensor.size() / inputDim);
    if (batch <= 0 || batch > 64) {
        if (error) *error = "invalid batch size";
        return json();
    }
    if (mImpl->queue.size() >= 256) {
        if (error) *error = "inference queue full";
        return json();
    }
    Impl::Job job;
    job.handle = mImpl->nextJobHandle++;
    job.sessionHandle = sessionHandle;
    job.modelHandle = modelIt->second.handle;
    job.batch = batch;
    job.tick = tick;
    job.modelId = modelIt->second.manifest.id;
    job.enqueuedAt = std::chrono::steady_clock::now();
    job.input = tensor;
    const uint64_t handle = job.handle;
    mImpl->queue.push_back(std::move(job));
    mImpl->cv.notify_one();
    return json{{"job", handle}, {"status", "pending"}, {"observation_tick", tick},
                {"batch", batch}};
}

json ModelService::poll(uint64_t jobHandle)
{
    MimitaPerf::Scope scheduleScope(
        &MimitaPerf::counters().inferenceScheduleUs);
    std::lock_guard<std::mutex> lock(mImpl->mutex);
    auto it = mImpl->results.find(jobHandle);
    if (it == mImpl->results.end())
        return json{{"status", "pending"}, {"job", jobHandle}};
    Impl::JobResult result = std::move(it->second);
    mImpl->results.erase(it);
    json out{{"status", result.status}, {"job", jobHandle},
             {"observation_tick", result.observationTick}, {"batch", result.batch},
             {"duration_ms", result.durationMs},
             {"queue_age_ms", result.queueAgeMs}, {"model_id", result.modelId}};
    if (result.status == "ready") {
        out["tensor"] = result.logits;
    } else {
        out["error"] = result.error;
    }
    return out;
}

json ModelService::runForTest(uint64_t sessionHandle, const std::vector<float>& tensor,
                              uint32_t tick, std::string* error)
{
    uint64_t modelHandle = 0;
    int inputDim = 0;
    {
        std::lock_guard<std::mutex> lock(mImpl->mutex);
        auto it = mImpl->sessions.find(sessionHandle);
        if (it == mImpl->sessions.end()) {
            if (error) *error = "unknown session handle";
            return json();
        }
        auto modelIt = mImpl->models.find(it->second.modelHandle);
        if (modelIt == mImpl->models.end()) {
            if (error) *error = "session model missing";
            return json();
        }
        modelHandle = modelIt->second.handle;
        inputDim = static_cast<int>(modelIt->second.manifest.inputShape[1]);
    }
    if (inputDim <= 0 || tensor.empty() ||
        tensor.size() % static_cast<size_t>(inputDim) != 0) {
        if (error) *error = "tensor length must be batch * model input dim";
        return json();
    }
    const int batch = static_cast<int>(tensor.size() / inputDim);
    std::vector<float> logits;
    const auto start = std::chrono::steady_clock::now();
    const bool ok = ModelRuntime::shared().infer(modelHandle, tensor.data(), batch,
                                                 &logits, error);
    const double durationMs = std::chrono::duration<double, std::milli>(
        std::chrono::steady_clock::now() - start).count();
    if (!ok)
        return json();
    emitEvent("vehicle.ai.inference", "ready", tick,
              json{{"tick", tick}, {"job_id", 0}, {"bot_id", 0},
                   {"duration_ms", durationMs}, {"batch", batch},
                   {"status", "ready"}, {"model_id", ""}, {"run_for_test", true}});
    return json{{"tensor", logits}, {"batch", batch}, {"duration_ms", durationMs}};
}
