// Native ONNX Runtime CPU inference service (dynamic C API loading).
#include "ai/model-runtime.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <mutex>
#include <unordered_map>

#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

#include "third_party/onnxruntime/include/onnxruntime_c_api.h"

namespace {

std::string lowerAscii(std::string s)
{
    for (char& c : s)
        if (c >= 'A' && c <= 'Z')
            c = static_cast<char>(c - 'A' + 'a');
    return s;
}

std::string statusText(const OrtApi* api, OrtStatus* status)
{
    if (!status || !api)
        return "unknown onnxruntime error";
    std::string msg = api->GetErrorMessage(status);
    api->ReleaseStatus(status);
    return msg;
}

} // namespace

struct ModelRuntime::Impl {
    mutable std::mutex mutex;
    HMODULE dll = nullptr;
    const OrtApi* api = nullptr;
    OrtEnv* env = nullptr;
    uint64_t nextHandle = 1;

    struct SessionEntry {
        uint64_t handle = 0;
        std::string key;
        ModelManifest manifest;
        std::string resolvedModelFile;
        OrtSession* session = nullptr;
    };
    std::unordered_map<uint64_t, SessionEntry> sessions;
    std::unordered_map<std::string, uint64_t> sessionKeys;

    void releaseAllLocked()
    {
        if (api) {
            for (auto& kv : sessions)
                if (kv.second.session)
                    api->ReleaseSession(kv.second.session);
        }
        sessions.clear();
        sessionKeys.clear();
        if (api && env) {
            api->ReleaseEnv(env);
            env = nullptr;
        }
        api = nullptr;
        if (dll) {
            FreeLibrary(dll);
            dll = nullptr;
        }
        nextHandle = 1;
    }
};

ModelRuntime::ModelRuntime() : mImpl(new Impl()) {}

ModelRuntime::~ModelRuntime()
{
    shutdown();
    delete mImpl;
}

ModelRuntime& ModelRuntime::shared()
{
    static ModelRuntime instance;
    return instance;
}

bool ModelRuntime::initialize(const std::string& runtimeDllPath, std::string* error)
{
    std::lock_guard<std::mutex> lock(mImpl->mutex);
    if (mImpl->api && mImpl->env)
        return true;
    HMODULE dll = LoadLibraryA(runtimeDllPath.c_str());
    if (!dll) {
        if (error)
            *error = "failed to load onnxruntime dll (error " +
                     std::to_string(GetLastError()) + "): " + runtimeDllPath;
        return false;
    }
    using GetApiBaseFn = const OrtApiBase*(ORT_API_CALL*)();
    auto getApiBase = reinterpret_cast<GetApiBaseFn>(
        reinterpret_cast<void*>(GetProcAddress(dll, "OrtGetApiBase")));
    if (!getApiBase) {
        FreeLibrary(dll);
        if (error) *error = "onnxruntime dll missing OrtGetApiBase: " + runtimeDllPath;
        return false;
    }
    const OrtApiBase* base = getApiBase();
    const OrtApi* api = base ? base->GetApi(ORT_API_VERSION) : nullptr;
    if (!api) {
        FreeLibrary(dll);
        if (error) *error = "onnxruntime dll does not provide API version " +
                            std::to_string(ORT_API_VERSION);
        return false;
    }
    OrtEnv* env = nullptr;
    OrtStatus* status = api->CreateEnv(ORT_LOGGING_LEVEL_WARNING, "mimita-ai", &env);
    if (status != nullptr) {
        if (error) *error = "onnxruntime CreateEnv failed: " + statusText(api, status);
        FreeLibrary(dll);
        return false;
    }
    mImpl->dll = dll;
    mImpl->api = api;
    mImpl->env = env;
    return true;
}

bool ModelRuntime::isInitialized() const
{
    std::lock_guard<std::mutex> lock(mImpl->mutex);
    return mImpl->api != nullptr && mImpl->env != nullptr;
}

void ModelRuntime::shutdown()
{
    std::lock_guard<std::mutex> lock(mImpl->mutex);
    mImpl->releaseAllLocked();
}

uint64_t ModelRuntime::loadModel(const std::string& manifestPath, std::string* error)
{
    std::lock_guard<std::mutex> lock(mImpl->mutex);
    if (!mImpl->api || !mImpl->env) {
        if (error) *error = "model runtime is not initialized";
        return 0;
    }
    ModelManifest manifest;
    std::string parseError;
    if (!loadModelManifest(manifestPath, manifest, &parseError)) {
        if (error) *error = parseError;
        return 0;
    }
    if (manifest.runtime != "onnxruntime_cpu") {
        if (error) *error = "unsupported model runtime: " + manifest.runtime;
        return 0;
    }
    if (manifest.inputShape.size() != 2 || manifest.inputShape[0] != -1 ||
        manifest.inputShape[1] <= 0 ||
        manifest.outputShape.size() != 2 || manifest.outputShape[0] != -1 ||
        manifest.outputShape[1] <= 0) {
        if (error) *error = "manifest shapes must be [batch, fixed] for input and output";
        return 0;
    }
    if (manifest.inputDtype != "float32" || manifest.outputDtype != "float32") {
        if (error) *error = "only float32 tensors are supported";
        return 0;
    }
    const std::string resolved = resolveModelFile(manifestPath, manifest.modelFile);
    if (resolved.empty()) {
        if (error) *error = "model file not found: " + manifest.modelFile;
        return 0;
    }
    std::vector<uint8_t> bytes;
    if (!readFileBytes(resolved, bytes, error))
        return 0;
    const std::string actualHash = sha256BytesHex(bytes);
    if (lowerAscii(actualHash) != lowerAscii(manifest.modelSha256)) {
        if (error)
            *error = "model sha256 mismatch for " + manifest.id +
                     ": expected " + manifest.modelSha256 + ", got " + actualHash;
        return 0;
    }
    const std::string key = manifest.id + "|" + manifest.version + "|" +
                            lowerAscii(manifest.modelSha256);
    auto existing = mImpl->sessionKeys.find(key);
    if (existing != mImpl->sessionKeys.end())
        return existing->second;

    const OrtApi* api = mImpl->api;
    OrtSessionOptions* options = nullptr;
    OrtStatus* status = api->CreateSessionOptions(&options);
    if (status) {
        if (error) *error = "CreateSessionOptions failed: " + statusText(api, status);
        return 0;
    }
    api->SetIntraOpNumThreads(options, manifest.intraOpThreads);
    api->SetInterOpNumThreads(options, 1);
    OrtSession* session = nullptr;
    status = api->CreateSessionFromArray(mImpl->env, bytes.data(), bytes.size(),
                                         options, &session);
    api->ReleaseSessionOptions(options);
    if (status) {
        if (error) *error = "CreateSession failed: " + statusText(api, status);
        return 0;
    }
    size_t inputCount = 0, outputCount = 0;
    bool ok = true;
    if ((status = api->SessionGetInputCount(session, &inputCount)) != nullptr) {
        if (error) *error = "SessionGetInputCount failed: " + statusText(api, status);
        ok = false;
    } else if ((status = api->SessionGetOutputCount(session, &outputCount)) != nullptr) {
        if (error) *error = "SessionGetOutputCount failed: " + statusText(api, status);
        ok = false;
    } else if (inputCount != 1 || outputCount != 1) {
        if (error)
            *error = "model must have exactly one input and one output, got " +
                     std::to_string(inputCount) + "/" + std::to_string(outputCount);
        ok = false;
    }
    if (ok) {
        OrtAllocator* allocator = nullptr;
        if ((status = api->GetAllocatorWithDefaultOptions(&allocator)) != nullptr) {
            if (error) *error = "GetAllocatorWithDefaultOptions failed: " +
                                statusText(api, status);
            ok = false;
        } else {
            char* inName = nullptr;
            char* outName = nullptr;
            if ((status = api->SessionGetInputName(session, 0, allocator, &inName)) != nullptr) {
                if (error) *error = "SessionGetInputName failed: " + statusText(api, status);
                ok = false;
            } else {
                if (manifest.inputName != (inName ? inName : "")) {
                    if (error)
                        *error = "model input name mismatch: manifest " +
                                 manifest.inputName + ", model " +
                                 (inName ? inName : "(null)");
                    ok = false;
                }
                allocator->Free(allocator, inName);
            }
            if (ok) {
                if ((status = api->SessionGetOutputName(session, 0, allocator, &outName)) !=
                    nullptr) {
                    if (error)
                        *error = "SessionGetOutputName failed: " + statusText(api, status);
                    ok = false;
                } else {
                    if (manifest.outputName != (outName ? outName : "")) {
                        if (error)
                            *error = "model output name mismatch: manifest " +
                                     manifest.outputName + ", model " +
                                     (outName ? outName : "(null)");
                        ok = false;
                    }
                    allocator->Free(allocator, outName);
                }
            }
        }
    }
    if (!ok) {
        api->ReleaseSession(session);
        return 0;
    }
    Impl::SessionEntry entry;
    entry.handle = mImpl->nextHandle++;
    const uint64_t handle = entry.handle;
    entry.key = key;
    entry.manifest = std::move(manifest);
    entry.resolvedModelFile = resolved;
    entry.session = session;
    mImpl->sessionKeys[key] = handle;
    mImpl->sessions.emplace(handle, std::move(entry));
    return handle;
}

bool ModelRuntime::unloadModel(uint64_t handle)
{
    std::lock_guard<std::mutex> lock(mImpl->mutex);
    auto it = mImpl->sessions.find(handle);
    if (it == mImpl->sessions.end())
        return false;
    if (it->second.session && mImpl->api)
        mImpl->api->ReleaseSession(it->second.session);
    mImpl->sessionKeys.erase(it->second.key);
    mImpl->sessions.erase(it);
    return true;
}

bool ModelRuntime::hasModel(uint64_t handle) const
{
    std::lock_guard<std::mutex> lock(mImpl->mutex);
    return mImpl->sessions.find(handle) != mImpl->sessions.end();
}

int ModelRuntime::loadedModelCount() const
{
    std::lock_guard<std::mutex> lock(mImpl->mutex);
    return static_cast<int>(mImpl->sessions.size());
}

const ModelManifest* ModelRuntime::modelManifest(uint64_t handle) const
{
    std::lock_guard<std::mutex> lock(mImpl->mutex);
    auto it = mImpl->sessions.find(handle);
    return it == mImpl->sessions.end() ? nullptr : &it->second.manifest;
}

bool ModelRuntime::infer(uint64_t handle, const float* observations, int batch,
                         std::vector<float>* logits, std::string* error)
{
    std::lock_guard<std::mutex> lock(mImpl->mutex);
    if (!mImpl->api || !mImpl->env) {
        if (error) *error = "model runtime is not initialized";
        return false;
    }
    auto it = mImpl->sessions.find(handle);
    if (it == mImpl->sessions.end()) {
        if (error) *error = "unknown model handle";
        return false;
    }
    if (!observations || batch <= 0) {
        if (error) *error = "invalid observation batch";
        return false;
    }
    if (!logits) {
        if (error) *error = "null logits output";
        return false;
    }
    const ModelManifest& manifest = it->second.manifest;
    const int inputDim = static_cast<int>(manifest.inputShape[1]);
    const int outputDim = static_cast<int>(manifest.outputShape[1]);
    if (batch > 64) {
        if (error) *error = "batch too large (max 64)";
        return false;
    }
    const size_t elementCount = static_cast<size_t>(batch) * inputDim;
    for (size_t i = 0; i < elementCount; ++i) {
        if (!std::isfinite(observations[i])) {
            if (error) *error = "non-finite observation value";
            return false;
        }
    }
    const OrtApi* api = mImpl->api;
    OrtMemoryInfo* memoryInfo = nullptr;
    OrtStatus* status = api->CreateCpuMemoryInfo(OrtArenaAllocator, OrtMemTypeDefault,
                                                 &memoryInfo);
    if (status) {
        if (error) *error = "CreateCpuMemoryInfo failed: " + statusText(api, status);
        return false;
    }
    int64_t inputShape[2] = {static_cast<int64_t>(batch), static_cast<int64_t>(inputDim)};
    OrtValue* inputTensor = nullptr;
    status = api->CreateTensorWithDataAsOrtValue(
        memoryInfo, const_cast<float*>(observations), elementCount * sizeof(float),
        inputShape, 2, ONNX_TENSOR_ELEMENT_DATA_TYPE_FLOAT, &inputTensor);
    if (status) {
        if (error) *error = "CreateTensorWithDataAsOrtValue failed: " +
                            statusText(api, status);
        api->ReleaseMemoryInfo(memoryInfo);
        return false;
    }
    const char* inputNames[1] = {manifest.inputName.c_str()};
    const char* outputNames[1] = {manifest.outputName.c_str()};
    const OrtValue* inputValues[1] = {inputTensor};
    OrtValue* outputTensor = nullptr;
    status = api->Run(it->second.session, nullptr, inputNames, inputValues, 1,
                      outputNames, 1, &outputTensor);
    if (status) {
        if (error) *error = "inference failed: " + statusText(api, status);
        api->ReleaseValue(inputTensor);
        api->ReleaseMemoryInfo(memoryInfo);
        return false;
    }
    OrtTensorTypeAndShapeInfo* info = nullptr;
    size_t count = 0;
    bool ok = true;
    if ((status = api->GetTensorTypeAndShape(outputTensor, &info)) != nullptr) {
        if (error) *error = "GetTensorTypeAndShape failed: " + statusText(api, status);
        ok = false;
    } else if ((status = api->GetTensorShapeElementCount(info, &count)) != nullptr) {
        if (error) *error = "GetTensorShapeElementCount failed: " + statusText(api, status);
        ok = false;
    }
    if (info)
        api->ReleaseTensorTypeAndShapeInfo(info);
    if (ok && count != static_cast<size_t>(batch) * outputDim) {
        if (error)
            *error = "unexpected output element count " + std::to_string(count) +
                     ", expected " + std::to_string(batch * outputDim);
        ok = false;
    }
    if (ok) {
        void* raw = nullptr;
        if ((status = api->GetTensorMutableData(outputTensor, &raw)) != nullptr) {
            if (error) *error = "GetTensorMutableData failed: " + statusText(api, status);
            ok = false;
        } else if (!raw) {
            if (error) *error = "null output tensor data";
            ok = false;
        } else {
            logits->resize(count);
            std::memcpy(logits->data(), raw, count * sizeof(float));
        }
    }
    api->ReleaseValue(outputTensor);
    api->ReleaseValue(inputTensor);
    api->ReleaseMemoryInfo(memoryInfo);
    return ok;
}

ModelInferenceResult ModelRuntime::inferResult(uint64_t handle, const float* observations,
                                               int batch)
{
    ModelInferenceResult result;
    result.ok = infer(handle, observations, batch, &result.logits, &result.error);
    if (!result.ok)
        result.logits.clear();
    return result;
}
