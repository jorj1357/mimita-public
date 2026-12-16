// Luau-facing model/session/job service above the native ModelRuntime.
// Weights load once per model; sessions hold independent state; inference runs
// on a background worker so the authoritative tick never blocks on it.
#pragma once

#include <nlohmann/json.hpp>

#include <cstdint>
#include <string>
#include <vector>

class ModelService {
public:
    using EventSink = void (*)(const char* event, const char* reason, uint32_t tick,
                               const nlohmann::json& fields);
    static ModelService& instance();
    void setEventSink(EventSink sink);

    nlohmann::json loadModel(const std::string& manifestId, std::string* error);
    nlohmann::json createSession(uint64_t modelHandle, const nlohmann::json& shape,
                                 std::string* error);
    bool destroySession(uint64_t sessionHandle);
    nlohmann::json infer(uint64_t sessionHandle, const std::vector<float>& tensor,
                         uint32_t tick, std::string* error);
    nlohmann::json poll(uint64_t jobHandle);
    nlohmann::json runForTest(uint64_t sessionHandle, const std::vector<float>& tensor,
                              uint32_t tick, std::string* error);
    void shutdown();

private:
    struct Impl;
    ModelService();
    ~ModelService();
    ModelService(const ModelService&) = delete;
    ModelService& operator=(const ModelService&) = delete;
    Impl* mImpl;
};
