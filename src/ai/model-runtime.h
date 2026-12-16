// Native ONNX Runtime CPU inference service.
// Loads each manifest/model once (shared immutable session) and runs batches
// off the authoritative tick. No Python runtime dependency.
#pragma once

#include "ai/model-manifest.h"

#include <cstdint>
#include <string>
#include <vector>

struct ModelInferenceResult {
    bool ok = false;
    std::vector<float> logits;
    std::string error;
};

class ModelRuntime {
public:
    static ModelRuntime& shared();

    // Dynamically loads onnxruntime.dll from the given path (C API only).
    bool initialize(const std::string& runtimeDllPath, std::string* error);
    bool isInitialized() const;
    // Releases all sessions and unloads the runtime DLL. Safe to call repeatedly.
    void shutdown();

    // Validates manifest identity and model SHA-256, then creates or reuses one
    // shared immutable session per model id+version+hash. Returns handle 0 on
    // failure (error populated). Repeated loads of the same model return the
    // same handle and do not duplicate weights.
    uint64_t loadModel(const std::string& manifestPath, std::string* error);
    bool unloadModel(uint64_t handle);
    bool hasModel(uint64_t handle) const;
    int loadedModelCount() const;
    const ModelManifest* modelManifest(uint64_t handle) const;

    // observations: batch * inputDim float32 row-major. Returns logits
    // batch * outputDim on success. Rejects unknown handle, wrong batch and
    // non-finite inputs without invoking the session.
    bool infer(uint64_t handle, const float* observations, int batch,
               std::vector<float>* logits, std::string* error);
    ModelInferenceResult inferResult(uint64_t handle, const float* observations,
                                     int batch);

    ~ModelRuntime();

private:
    struct Impl;
    ModelRuntime();
    ModelRuntime(const ModelRuntime&) = delete;
    ModelRuntime& operator=(const ModelRuntime&) = delete;
    Impl* mImpl;
};
