// Resident OpenXR session/presentation/input owner.
// Owned by the resident EXE so it survives game-generation swaps.
#pragma once

#include <cstdint>
#include <string>

namespace mimita::host {
struct VrFrameV1;
}

namespace mimita::host::vr {

class OpenXrRuntime {
public:
    static OpenXrRuntime& instance();

    // Must be called on the GL-owning thread after the GL context is current.
    void onGlReady();
    // Resident frame bracket: beginFrame waits/begins and prepares view/input
    // snapshots and eye targets; finishFrame submits the layer (or zero layers)
    // after the active game render has had a chance to draw into the targets.
    void beginFrame();
    void finishFrame();
    // Legacy convenience: when the host has no game render bracket, finish any
    // started frame. Kept for compatibility with older hosts.
    void tickFrame();
    void shutdown();

    // Capability operations: request functions only queue intent; the resident
    // GL thread performs all XR/GL work.
    std::int32_t requestEnter();
    std::int32_t requestExit();
    bool isRunning() const;
    std::string statusText() const;
    std::string preference() const;
    bool setPreference(const std::string& value);

    bool currentFrameSnapshot(mimita::host::VrFrameV1* out) const;
    void reportRendered(std::int32_t eyeMask, std::int32_t eye0WorldDraws,
                        std::int32_t eye1WorldDraws, std::int32_t uiDraws);
    void requestRecenter();
    void clearInputRequest();

private:
    OpenXrRuntime();
    ~OpenXrRuntime();
    OpenXrRuntime(const OpenXrRuntime&) = delete;
    OpenXrRuntime& operator=(const OpenXrRuntime&) = delete;

    struct Impl;
    Impl* mImpl = nullptr;
};

}  // namespace mimita::host::vr

namespace mimita::host {
struct VrCapabilityV2;
const VrCapabilityV2* vrCapability();
}  // namespace mimita::host
