// Game-DLL side of the resident VR capability. Plain values only; no OpenXR
// headers or XR handles cross into the hot generation.
#include "game/vr-bridge-module.h"

#include "host/abi/game-host-abi.h"
#include "host/abi/vr-capability.h"
#include "debug/structured-log.h"
#include <nlohmann/json.hpp>

#include <array>
#include <cstdint>
#include <cstring>

namespace mimita::game {
namespace {
const mimita::host::VrCapabilityV2* gVr = nullptr;
void* gHostData = nullptr;
}

void initializeHostVr(const void* servicesPtr) {
    gVr = nullptr;
    const auto* services = static_cast<const mimita::host::HostServicesV1*>(servicesPtr);
    gHostData = services ? services->hostUserData : nullptr;
    if (!services || !services->get_capability) return;
    auto* cap = static_cast<const mimita::host::VrCapabilityV2*>(
        services->get_capability(
            services->hostUserData,
            static_cast<std::uint32_t>(mimita::host::HostCapabilityId::Vr),
            mimita::host::kVrCapabilityVersion));
    if (cap && cap->version == mimita::host::kVrCapabilityVersion &&
        cap->structSize >= sizeof(mimita::host::VrCapabilityV2)) {
        gVr = cap;
    }
}

bool hostVrAvailable() { return gVr != nullptr; }
bool hostVrRunning() { return gVr && gVr->is_running && gVr->is_running(gHostData) != 0; }
bool hostVrRequestEnter() {
    return gVr && gVr->request_enter && gVr->request_enter(gHostData) == 0;
}
bool hostVrRequestExit() {
    return gVr && gVr->request_exit && gVr->request_exit(gHostData) == 0;
}
std::string hostVrStatus() {
    std::array<char, 1024> buf{};
    if (!gVr || !gVr->status_text) return "vr capability unavailable";
    gVr->status_text(gHostData, buf.data(), static_cast<std::int32_t>(buf.size()));
    return std::string(buf.data());
}
std::string hostVrPreference() {
    std::array<char, 64> buf{};
    if (!gVr || !gVr->get_preference) return "auto";
    gVr->get_preference(gHostData, buf.data(), static_cast<std::int32_t>(buf.size()));
    return std::string(buf.data());
}
bool hostVrSetPreference(const std::string& value) {
    return gVr && gVr->set_preference && gVr->set_preference(gHostData, value.c_str()) != 0;
}
bool hostVrGetFrame(mimita::host::VrFrameV1* out) {
    if (!out || !gVr || !gVr->get_frame) return false;
    *out = mimita::host::VrFrameV1{};
    return gVr->get_frame(gHostData, out) != 0;
}
void hostVrReportRendered(int eyeMask, int eye0WorldDraws,
                          int eye1WorldDraws, int uiDraws) {
    if (gVr && gVr->report_rendered) {
        gVr->report_rendered(gHostData, eyeMask, eye0WorldDraws,
                             eye1WorldDraws, uiDraws);
    }
}
void hostVrRequestRecenter() {
    if (gVr && gVr->request_recenter) gVr->request_recenter(gHostData);
}
void hostVrClearInputRequest() {
    if (gVr && gVr->clear_input_request) gVr->clear_input_request(gHostData);
}
}  // namespace mimita::game
