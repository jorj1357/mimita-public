// Resident OpenXR session/presentation/input owner.
// Owns the OpenXR instance/session/swapchains/action sets across game
// generations. Game code only sees plain per-frame snapshots through the
// versioned VrCapabilityV2 ABI.
#define XR_USE_PLATFORM_WIN32
#define XR_USE_GRAPHICS_API_OPENGL
#include "host/vr-openxr.h"
#include <windows.h>
#include <unknwn.h>
#include <GL/gl.h>

#include "host/abi/vr-capability.h"
#include "debug/structured-log.h"

#include <glad/glad.h>
#include <openxr/openxr.h>
#include <openxr/openxr_platform.h>

#include <nlohmann/json.hpp>

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <map>
#include <sstream>
#include <string>
#include <vector>

namespace mimita::host::vr {
namespace {

using Clock = std::chrono::steady_clock;

double nowMs() {
    return std::chrono::duration<double, std::milli>(
        Clock::now().time_since_epoch()).count();
}

double processElapsedMs() {
    FILETIME creation{}, exitTime{}, kernel{}, user{};
    if (!GetProcessTimes(GetCurrentProcess(), &creation, &exitTime, &kernel, &user))
        return 0.0;
    FILETIME nowFile{};
    GetSystemTimeAsFileTime(&nowFile);
    ULARGE_INTEGER c{}, n{};
    c.LowPart = creation.dwLowDateTime; c.HighPart = creation.dwHighDateTime;
    n.LowPart = nowFile.dwLowDateTime; n.HighPart = nowFile.dwHighDateTime;
    if (n.QuadPart <= c.QuadPart) return 0.0;
    return static_cast<double>(n.QuadPart - c.QuadPart) / 10000.0;
}

const char* xrResultName(XrResult r) {
    switch (r) {
        case XR_SUCCESS: return "XR_SUCCESS";
        case XR_TIMEOUT_EXPIRED: return "XR_TIMEOUT_EXPIRED";
        case XR_SESSION_LOSS_PENDING: return "XR_SESSION_LOSS_PENDING";
        case XR_EVENT_UNAVAILABLE: return "XR_EVENT_UNAVAILABLE";
        case XR_ERROR_VALIDATION_FAILURE: return "XR_ERROR_VALIDATION_FAILURE";
        case XR_ERROR_RUNTIME_FAILURE: return "XR_ERROR_RUNTIME_FAILURE";
        case XR_ERROR_OUT_OF_MEMORY: return "XR_ERROR_OUT_OF_MEMORY";
        case XR_ERROR_API_VERSION_UNSUPPORTED: return "XR_ERROR_API_VERSION_UNSUPPORTED";
        case XR_ERROR_INITIALIZATION_FAILED: return "XR_ERROR_INITIALIZATION_FAILED";
        case XR_ERROR_FUNCTION_UNSUPPORTED: return "XR_ERROR_FUNCTION_UNSUPPORTED";
        case XR_ERROR_EXTENSION_NOT_PRESENT: return "XR_ERROR_EXTENSION_NOT_PRESENT";
        case XR_ERROR_RUNTIME_UNAVAILABLE: return "XR_ERROR_RUNTIME_UNAVAILABLE";
        case XR_ERROR_FORM_FACTOR_UNAVAILABLE: return "XR_ERROR_FORM_FACTOR_UNAVAILABLE";
        case XR_ERROR_GRAPHICS_DEVICE_INVALID: return "XR_ERROR_GRAPHICS_DEVICE_INVALID";
        case XR_ERROR_GRAPHICS_REQUIREMENTS_CALL_MISSING: return "XR_ERROR_GRAPHICS_REQUIREMENTS_CALL_MISSING";
        case XR_ERROR_SESSION_NOT_RUNNING: return "XR_ERROR_SESSION_NOT_RUNNING";
        case XR_ERROR_SESSION_LOST: return "XR_ERROR_SESSION_LOST";
        case XR_ERROR_SWAPCHAIN_FORMAT_UNSUPPORTED: return "XR_ERROR_SWAPCHAIN_FORMAT_UNSUPPORTED";
        case XR_ERROR_PATH_UNSUPPORTED: return "XR_ERROR_PATH_UNSUPPORTED";
        case XR_ERROR_PATH_FORMAT_INVALID: return "XR_ERROR_PATH_FORMAT_INVALID";
        default: return "XR_RESULT";
    }
}

const char* xrStateName(XrSessionState s) {
    switch (s) {
        case XR_SESSION_STATE_IDLE: return "idle";
        case XR_SESSION_STATE_READY: return "ready";
        case XR_SESSION_STATE_SYNCHRONIZED: return "synchronized";
        case XR_SESSION_STATE_VISIBLE: return "visible";
        case XR_SESSION_STATE_FOCUSED: return "focused";
        case XR_SESSION_STATE_STOPPING: return "stopping";
        case XR_SESSION_STATE_LOSS_PENDING: return "loss_pending";
        case XR_SESSION_STATE_EXITING: return "exiting";
        default: return "unknown";
    }
}

const char* appStateName(VrAppStateV1 s) {
    switch (s) {
        case VrAppStateV1::Desktop: return "desktop";
        case VrAppStateV1::Starting: return "starting";
        case VrAppStateV1::Running: return "running";
        case VrAppStateV1::Suspended: return "suspended";
        case VrAppStateV1::Stopping: return "stopping";
        default: return "desktop";
    }
}

StructuredCategory logCategory() { return StructuredCategory::Rendering; }

void logEvent(const char* event, const nlohmann::json& fields) {
    StructuredLogger::instance().writeEvent(
        logCategory(), StructuredLevel::Important, event, "vr",
        fields.value("reason", std::string("vr event")), 0, fields,
        __FILE__, __LINE__, __FUNCTION__);
}

std::string executableDir() {
    char path[MAX_PATH]{};
    if (GetModuleFileNameA(nullptr, path, MAX_PATH) != 0) {
        std::filesystem::path p(path);
        return p.parent_path().string();
    }
    return ".";
}

std::string profileDir() {
    const char* explicitProfile = std::getenv("MIMITA_PROFILE");
    std::string profile = explicitProfile && *explicitProfile ? explicitProfile : "";
    if (profile.empty()) {
        // Mirrors runtimeProfileId() in src/config/runtime-paths.cpp.
        std::string exe = executableDir() + "\\mimita.exe";
        std::transform(exe.begin(), exe.end(), exe.begin(),
                       [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
        std::uint64_t h = 1469598103934665603ULL;
        for (unsigned char c : exe) { h ^= c; h *= 1099511628211ULL; }
        char suffix[24]{};
        std::snprintf(suffix, sizeof(suffix), "exe-%012llx",
                      static_cast<unsigned long long>(h & 0xffffffffffffULL));
        profile = suffix;
    }
    const char* local = std::getenv("LOCALAPPDATA");
    std::string root = (local && *local) ? local : ".";
    return (std::filesystem::path(root) / "Mimita" / "profiles" / profile).string();
}

std::string readPreferenceFile() {
    std::ifstream in((std::filesystem::path(profileDir()) / "vr-settings.json").string());
    if (!in.is_open()) return "auto";
    try {
        nlohmann::json j;
        in >> j;
        const std::string p = j.value("launch_preference", std::string("auto"));
        return p == "desktop" ? "desktop" : "auto";
    } catch (...) {
        return "auto";
    }
}

bool writePreferenceFile(const std::string& value) {
    const std::filesystem::path dir(profileDir());
    std::error_code ec;
    std::filesystem::create_directories(dir, ec);
    const std::filesystem::path path = dir / "vr-settings.json";
    nlohmann::json j;
    j["launch_preference"] = value == "desktop" ? "desktop" : "auto";
    std::ofstream out(path, std::ios::binary | std::ios::trunc);
    if (!out.is_open()) return false;
    out << j.dump(2) << "\n";
    return out.good();
}

std::filesystem::path findConfigFile() {
    const std::vector<std::filesystem::path> candidates = {
        std::filesystem::path("config") / "vr.json",
        std::filesystem::path(executableDir()) / "config" / "vr.json",
        std::filesystem::path(executableDir()) / ".." / ".." / "config" / "vr.json",
    };
    for (const auto& c : candidates) {
        std::error_code ec;
        if (std::filesystem::exists(c, ec)) return c;
    }
    return {};
}

struct VrConfig {
    double auto_entry_timeout_ms = 5000.0;
    double session_begin_timeout_ms = 5000.0;
    double exit_to_desktop_timeout_ms = 1000.0;
    double hot_reload_resume_timeout_ms = 5000.0;
    float trigger_press = 0.55f;
    float trigger_release = 0.45f;
    float stick_deadzone = 0.15f;
    float stick_saturation = 0.95f;
    float pose_position_tolerance_m = 0.001f;
    float pose_orientation_tolerance_deg = 0.1f;
    float render_scale = 1.0f;
    float panel_distance_m = 1.8f;
    float panel_width_m = 2.0f;
    int sample_summary_interval_ms = 1000;
    float frame_over_budget_factor = 1.1f;
    float frame_missed_factor = 1.5f;
    float max_missed_frame_percent = 1.0f;
    std::string launch_preference = "auto";
};

VrConfig loadConfig() {
    VrConfig cfg;
    const auto path = findConfigFile();
    if (path.empty()) return cfg;
    try {
        std::ifstream in(path);
        nlohmann::json j;
        in >> j;
        cfg.auto_entry_timeout_ms = j.value("auto_entry_timeout_ms", cfg.auto_entry_timeout_ms);
        cfg.session_begin_timeout_ms = j.value("session_begin_timeout_ms", cfg.session_begin_timeout_ms);
        cfg.exit_to_desktop_timeout_ms = j.value("exit_to_desktop_timeout_ms", cfg.exit_to_desktop_timeout_ms);
        cfg.hot_reload_resume_timeout_ms = j.value("hot_reload_resume_timeout_ms", cfg.hot_reload_resume_timeout_ms);
        cfg.trigger_press = j.value("trigger_press", cfg.trigger_press);
        cfg.trigger_release = j.value("trigger_release", cfg.trigger_release);
        cfg.stick_deadzone = j.value("stick_deadzone", cfg.stick_deadzone);
        cfg.stick_saturation = j.value("stick_saturation", cfg.stick_saturation);
        cfg.pose_position_tolerance_m = j.value("pose_position_tolerance_m", cfg.pose_position_tolerance_m);
        cfg.pose_orientation_tolerance_deg = j.value("pose_orientation_tolerance_deg", cfg.pose_orientation_tolerance_deg);
        cfg.render_scale = j.value("render_scale", cfg.render_scale);
        cfg.panel_distance_m = j.value("panel_distance_m", cfg.panel_distance_m);
        cfg.panel_width_m = j.value("panel_width_m", cfg.panel_width_m);
        cfg.sample_summary_interval_ms = std::max(100, j.value("sample_summary_interval_ms", cfg.sample_summary_interval_ms));
        cfg.frame_over_budget_factor = j.value("frame_over_budget_factor", cfg.frame_over_budget_factor);
        cfg.frame_missed_factor = j.value("frame_missed_factor", cfg.frame_missed_factor);
        cfg.max_missed_frame_percent = j.value("max_missed_frame_percent", cfg.max_missed_frame_percent);
        cfg.launch_preference = j.value("launch_preference", cfg.launch_preference);
    } catch (...) {
        // Keep defaults; config errors must not prevent desktop fallback.
    }
    if (cfg.exit_to_desktop_timeout_ms < 100.0) cfg.exit_to_desktop_timeout_ms = 100.0;
    if (cfg.session_begin_timeout_ms < 100.0) cfg.session_begin_timeout_ms = 100.0;
    if (cfg.auto_entry_timeout_ms < 100.0) cfg.auto_entry_timeout_ms = 100.0;
    if (cfg.panel_width_m < 0.2f) cfg.panel_width_m = 0.2f;
    if (cfg.panel_distance_m < 0.2f) cfg.panel_distance_m = 0.2f;
    if (cfg.render_scale < 0.25f) cfg.render_scale = 0.25f;
    return cfg;
}

// ---- Small math helpers (no glm dependency in the resident host) ----
struct Quat { float x, y, z, w; };
Quat qMul(const Quat& a, const Quat& b) {
    return {
        a.w * b.x + a.x * b.w + a.y * b.z - a.z * b.y,
        a.w * b.y - a.x * b.z + a.y * b.w + a.z * b.x,
        a.w * b.z + a.x * b.y - a.y * b.x + a.z * b.w,
        a.w * b.w - a.x * b.x - a.y * b.y - a.z * b.z
    };
}
Quat qConj(const Quat& q) { return {-q.x, -q.y, -q.z, q.w}; }
Quat qNormalize(const Quat& q) {
    const float n = std::sqrt(q.x * q.x + q.y * q.y + q.z * q.z + q.w * q.w);
    if (n < 1e-8f) return {0, 0, 0, 1};
    return {q.x / n, q.y / n, q.z / n, q.w / n};
}
void xrPoseToMimita(const XrPosef& pose, VrPoseV1& out) {
    // Tracking basis: X right, Y up, -Z forward. Game local basis: X right,
    // Y forward, Z up. The change of basis is +90 degrees about X.
    out.position[0] = pose.position.x;
    out.position[1] = -pose.position.z;
    out.position[2] = pose.position.y;
    const Quat basis{0.7071067811865476f, 0.0f, 0.0f, 0.7071067811865476f};
    const Quat xr{pose.orientation.x, pose.orientation.y, pose.orientation.z, pose.orientation.w};
    const Quat q = qNormalize(qMul(qMul(basis, xr), qConj(basis)));
    out.orientation[0] = q.x;
    out.orientation[1] = q.y;
    out.orientation[2] = q.z;
    out.orientation[3] = q.w;
}

void projectionFromFov(const XrFovf& fov, float* m, float nearZ = 0.01f, float farZ = 5000.0f) {
    const float l = std::tan(fov.angleLeft);
    const float r = std::tan(fov.angleRight);
    const float d = std::tan(fov.angleDown);
    const float u = std::tan(fov.angleUp);
    for (int i = 0; i < 16; ++i) m[i] = 0.0f;
    const float rl = r - l;
    const float ud = u - d;
    if (std::fabs(rl) < 1e-6f || std::fabs(ud) < 1e-6f || farZ <= nearZ) return;
    m[0] = 2.0f / rl;
    m[5] = 2.0f / ud;
    m[8] = (r + l) / rl;
    m[9] = (u + d) / ud;
    m[10] = -(farZ + nearZ) / (farZ - nearZ);
    m[11] = -1.0f;
    m[14] = -(2.0f * farZ * nearZ) / (farZ - nearZ);
}

}  // namespace

struct OpenXrRuntime::Impl {
    VrConfig cfg;
    volatile bool glReady = false;
    bool loaderTried = false;
    bool launched = false;
    bool shutdownDone = false;

    std::atomic<bool> pendingEnter{false};
    std::atomic<bool> pendingExit{false};
    std::atomic<bool> pendingRecenter{false};
    std::atomic<bool> pendingClearInput{false};

    HMODULE loader = nullptr;
    PFN_xrGetInstanceProcAddr getInstanceProc = nullptr;
    PFN_xrCreateInstance createInstance = nullptr;
    PFN_xrDestroyInstance destroyInstance = nullptr;
    PFN_xrEnumerateInstanceExtensionProperties enumerateInstanceExtensions = nullptr;
    PFN_xrGetInstanceProperties getInstanceProperties = nullptr;
    PFN_xrGetSystem getSystem = nullptr;
    PFN_xrGetSystemProperties getSystemProperties = nullptr;
    PFN_xrGetOpenGLGraphicsRequirementsKHR getOpenGLGraphicsRequirements = nullptr;
    PFN_xrEnumerateViewConfigurations enumerateViewConfigurations = nullptr;
    PFN_xrEnumerateViewConfigurationViews enumerateViewConfigurationViews = nullptr;
    PFN_xrCreateSession createSession = nullptr;
    PFN_xrDestroySession destroySession = nullptr;
    PFN_xrBeginSession beginSession = nullptr;
    PFN_xrEndSession endSession = nullptr;
    PFN_xrPollEvent pollEvent = nullptr;
    PFN_xrWaitFrame waitFrame = nullptr;
    PFN_xrBeginFrame beginFrame = nullptr;
    PFN_xrEndFrame endFrame = nullptr;
    PFN_xrLocateViews locateViews = nullptr;
    PFN_xrLocateSpace locateSpace = nullptr;
    PFN_xrCreateReferenceSpace createReferenceSpace = nullptr;
    PFN_xrDestroySpace destroySpace = nullptr;
    PFN_xrEnumerateSwapchainFormats enumerateSwapchainFormats = nullptr;
    PFN_xrCreateSwapchain createSwapchain = nullptr;
    PFN_xrDestroySwapchain destroySwapchain = nullptr;
    PFN_xrEnumerateSwapchainImages enumerateSwapchainImages = nullptr;
    PFN_xrAcquireSwapchainImage acquireSwapchainImage = nullptr;
    PFN_xrWaitSwapchainImage waitSwapchainImage = nullptr;
    PFN_xrReleaseSwapchainImage releaseSwapchainImage = nullptr;
    PFN_xrCreateActionSet createActionSet = nullptr;
    PFN_xrDestroyActionSet destroyActionSet = nullptr;
    PFN_xrCreateAction createAction = nullptr;
    PFN_xrSuggestInteractionProfileBindings suggestInteractionProfileBindings = nullptr;
    PFN_xrAttachSessionActionSets attachSessionActionSets = nullptr;
    PFN_xrCreateActionSpace createActionSpace = nullptr;
    PFN_xrSyncActions syncActions = nullptr;
    PFN_xrGetActionStateBoolean getActionStateBoolean = nullptr;
    PFN_xrGetActionStateFloat getActionStateFloat = nullptr;
    PFN_xrGetActionStateVector2f getActionStateVector2f = nullptr;
    PFN_xrGetActionStatePose getActionStatePose = nullptr;
    PFN_xrGetCurrentInteractionProfile getCurrentInteractionProfile = nullptr;

    XrInstance instance = XR_NULL_HANDLE;
    XrSystemId systemId = XR_NULL_SYSTEM_ID;
    XrSession session = XR_NULL_HANDLE;
    XrSpace referenceSpace = XR_NULL_HANDLE;
    XrSpace viewSpace = XR_NULL_HANDLE;
    XrSessionState xrState = XR_SESSION_STATE_UNKNOWN;
    bool sessionBegun = false;
    bool exitRequested = false;
    bool lossPending = false;
    bool launchResolvedEmitted = false;
    bool autoLaunchPending = false;
    bool sessionRunningSeen = false;
    std::string launchPreference = "auto";
    std::string pendingStartReason = "launch_auto";
    std::string stopReason = "manual_exit";
    std::string appState = "desktop";
    VrAppStateV1 appStateEnum = VrAppStateV1::Desktop;

    std::string runtimeName;
    std::string runtimeVersion;
    std::string systemName;
    std::string glRenderer;
    std::string graphicsBinding = "opengl";
    std::string lastReason;
    std::string lastFailureStage;
    std::string interactionProfile = "unbound";
    std::uint32_t vendorId = 0;
    double probeMs = 0.0;
    int sessionGen = 0;
    bool runtimeReady = false;
    std::uint64_t frameGen = 0;
    double createdSessionMs = 0.0;
    double launchStartMs = 0.0;
    double stopRequestedMs = 0.0;

    // Failure rate accounting.
    struct FailureWindow { double lastMs = 0.0; int count = 0; int suppressed = 0; };
    std::map<std::string, FailureWindow> failureWindows;

    struct Eye {
        XrSwapchain swapchain = XR_NULL_HANDLE;
        std::int32_t width = 0;
        std::int32_t height = 0;
        std::int32_t recommendedWidth = 0;
        std::int32_t recommendedHeight = 0;
        std::int32_t maxWidth = 0;
        std::int32_t maxHeight = 0;
        std::int64_t format = 0;
        std::vector<XrSwapchainImageOpenGLKHR> images;
        GLuint fbo = 0;
        GLuint depthRb = 0;
        bool acquired = false;
        std::uint32_t acquiredIndex = 0;
    };
    std::array<Eye, 2> eyes;
    XrViewState viewState{};
    std::array<XrView, 2> views{};
    XrPosef headPose{};
    VrFrameV1 currentFrame;

    // Action set + actions/spaces.
    XrActionSet actionSet = XR_NULL_HANDLE;
    XrAction leftTrigger = XR_NULL_HANDLE;
    XrAction rightTrigger = XR_NULL_HANDLE;
    XrAction leftGrip = XR_NULL_HANDLE;
    XrAction rightGrip = XR_NULL_HANDLE;
    XrAction leftStick = XR_NULL_HANDLE;
    XrAction rightStick = XR_NULL_HANDLE;
    XrAction leftPrimary = XR_NULL_HANDLE;
    XrAction rightPrimary = XR_NULL_HANDLE;
    XrAction leftSecondary = XR_NULL_HANDLE;
    XrAction rightSecondary = XR_NULL_HANDLE;
    XrAction leftMenu = XR_NULL_HANDLE;
    XrAction rightMenu = XR_NULL_HANDLE;
    XrAction leftStickClick = XR_NULL_HANDLE;
    XrAction rightStickClick = XR_NULL_HANDLE;
    XrAction leftSelect = XR_NULL_HANDLE;
    XrAction rightSelect = XR_NULL_HANDLE;
    XrAction leftAimPose = XR_NULL_HANDLE;
    XrAction rightAimPose = XR_NULL_HANDLE;
    XrAction leftGripPose = XR_NULL_HANDLE;
    XrAction rightGripPose = XR_NULL_HANDLE;
    XrSpace leftAimSpace = XR_NULL_HANDLE;
    XrSpace rightAimSpace = XR_NULL_HANDLE;
    XrSpace leftGripSpace = XR_NULL_HANDLE;
    XrSpace rightGripSpace = XR_NULL_HANDLE;

    // Frame bracket state.
    bool frameActive = false;
    bool frameBegun = false;
    bool shouldRender = false;
    bool viewsValid = false;
    bool gameRendered = false;
    int gameEyeMask = 0;
    int gameEye0WorldDraws = 0;
    int gameEye1WorldDraws = 0;
    int gameUiDraws = 0;

    // Summary accounting.
    double lastSummaryMs = 0.0;
    int summaryFramesAttempted = 0;
    int summaryFramesSubmitted = 0;
    int summarySkippedShouldRender = 0;
    int summarySkippedInvalidViews = 0;
    int summarySkippedNoGen = 0;
    int summaryViewsSubmitted = 0;
    int summaryViewsValid = 0;
    int summaryFramesWithWorld = 0;
    int summaryFramesWithUi = 0;
    int summaryWorldEye0Draws = 0;
    int summaryWorldEye1Draws = 0;
    int summaryUiDraws = 0;
    int summaryEndFrameFailures = 0;
    std::vector<double> summaryIntervalsMs;
    double lastFrameTimeMs = 0.0;
    double lastPredictedNs = 0.0;
    std::int64_t firstPredictedNs = 0;
    std::int64_t lastPredictedWindowNs = 0;
    double displayPeriodMs = 0.0;
    int framesOverBudget = 0;
    int missedFrames = 0;
    double frameIntervalP50 = 0.0;
    double frameIntervalP95 = 0.0;
    double frameIntervalP99 = 0.0;
    bool hadFocus = false;

    struct PoseSummary {
        const char* source = "";
        int samples = 0;
        int valid = 0;
        int tracked = 0;
        float lastPos[3] = {0, 0, 0};
        float lastQuat[4] = {0, 0, 0, 1};
        float previous[3] = {0, 0, 0};
        bool hasPrevious = false;
        float maxDisplacement = 0.0f;
        bool lastValid = false;
    };
    std::array<PoseSummary, 5> poseSummaries{{
        {"head"}, {"left_grip"}, {"left_aim"}, {"right_grip"}, {"right_aim"}
    }};

    template <typename T>
    bool loadProc(const char* name, T& out) {
        out = nullptr;
        if (!getInstanceProc) return false;
        PFN_xrVoidFunction fn = nullptr;
        XrResult r = getInstanceProc(instance, name, &fn);
        if (XR_FAILED(r) || !fn) return false;
        out = reinterpret_cast<T>(fn);
        return true;
    }

    bool loadLoader() {
        if (loaderTried) return loader != nullptr;
        loaderTried = true;
        std::vector<std::string> candidates = {
            "openxr_loader.dll",
            (std::filesystem::path(executableDir()) / "openxr_loader.dll").string(),
            "external/openxr/bin/x64/openxr_loader.dll",
            (std::filesystem::path(executableDir()) / ".." / ".." / "external" / "openxr" / "bin" / "x64" / "openxr_loader.dll").string(),
        };
        for (const auto& c : candidates) {
            loader = LoadLibraryA(c.c_str());
            if (loader) break;
        }
        if (!loader) return false;
        getInstanceProc = reinterpret_cast<PFN_xrGetInstanceProcAddr>(
            reinterpret_cast<void*>(GetProcAddress(loader, "xrGetInstanceProcAddr")));
        createInstance = reinterpret_cast<PFN_xrCreateInstance>(
            reinterpret_cast<void*>(GetProcAddress(loader, "xrCreateInstance")));
        enumerateInstanceExtensions = reinterpret_cast<PFN_xrEnumerateInstanceExtensionProperties>(
            reinterpret_cast<void*>(GetProcAddress(loader, "xrEnumerateInstanceExtensionProperties")));
        if (!getInstanceProc || !createInstance) return false;
        return true;
    }

    std::string stateString() const { return appState; }

    void emitChanged(const std::string& next, const std::string& reason) {
        if (appState == next) return;
        const bool visible = xrState == XR_SESSION_STATE_VISIBLE || xrState == XR_SESSION_STATE_FOCUSED;
        const bool focused = xrState == XR_SESSION_STATE_FOCUSED;
        nlohmann::json f = {
            {"previous", appState}, {"next", next}, {"reason", reason},
            {"runtime", runtimeName}, {"graphics_binding", graphicsBinding},
            {"session_gen", sessionGen}, {"xr_session_state", static_cast<int>(xrState)},
            {"xr_session_state_name", xrStateName(xrState)},
            {"reference_space", referenceSpace ? "stage_or_local" : "none"},
            {"focused", focused}, {"visible", visible},
            {"elapsed_since_launch_ms", processElapsedMs()}
        };
        appState = next;
        if (next == "desktop") appStateEnum = VrAppStateV1::Desktop;
        else if (next == "starting") appStateEnum = VrAppStateV1::Starting;
        else if (next == "running") appStateEnum = VrAppStateV1::Running;
        else if (next == "suspended") appStateEnum = VrAppStateV1::Suspended;
        else if (next == "stopping") appStateEnum = VrAppStateV1::Stopping;
        logEvent("vr.session.changed", f);
    }

    void emitFailed(const std::string& stage, XrResult result, const std::string& reason,
                    const std::string& fallback) {
        const std::string key = stage + "|" + reason;
        const double now = nowMs();
        auto& w = failureWindows[key];
        if (w.lastMs > 0.0 && now - w.lastMs < 1000.0) {
            ++w.suppressed;
            return;
        }
        if (w.lastMs > 0.0) ++w.count;
        else w.count = 1;
        const int suppressed = w.suppressed;
        w.suppressed = 0;
        w.lastMs = now;
        lastFailureStage = stage;
        lastReason = reason;
        nlohmann::json f = {
            {"stage", stage}, {"xr_result", static_cast<std::int64_t>(result)},
            {"xr_result_name", xrResultName(result)}, {"reason", reason},
            {"fallback_state", fallback}, {"session_gen", sessionGen},
            {"repeat_count", w.count}, {"suppressed_repeats", suppressed}
        };
        logEvent("vr.session.failed", f);
    }

    void emitLaunchResolved(const std::string& preference, const std::string& resolved,
                            const std::string& reason) {
        if (launchResolvedEmitted) return;
        launchResolvedEmitted = true;
        nlohmann::json f = {
            {"requested_preference", preference}, {"resolved_mode", resolved},
            {"reason", reason}, {"runtime", runtimeName}, {"runtime_version", runtimeVersion},
            {"graphics_binding", graphicsBinding},
            {"headset_count", runtimeReady ? 1 : 0},
            {"probe_ms", probeMs}, {"elapsed_since_launch_ms", processElapsedMs()}
        };
        logEvent("vr.launch.resolved", f);
    }

    void clearRawInput() {
        currentFrame.left = {};
        currentFrame.right = {};
        currentFrame.left_aim = {};
        currentFrame.left_grip = {};
        currentFrame.right_aim = {};
        currentFrame.right_grip = {};
    }

    void releaseEyeImages() {
        for (auto& eye : eyes) {
            if (eye.acquired && eye.swapchain && releaseSwapchainImage) {
                XrSwapchainImageReleaseInfo rel{XR_TYPE_SWAPCHAIN_IMAGE_RELEASE_INFO};
                releaseSwapchainImage(eye.swapchain, &rel);
            }
            eye.acquired = false;
            eye.acquiredIndex = 0;
        }
    }

    void destroyActionResources() {
        if (destroySpace) {
            if (leftAimSpace) destroySpace(leftAimSpace);
            if (rightAimSpace) destroySpace(rightAimSpace);
            if (leftGripSpace) destroySpace(leftGripSpace);
            if (rightGripSpace) destroySpace(rightGripSpace);
        }
        leftAimSpace = rightAimSpace = leftGripSpace = rightGripSpace = XR_NULL_HANDLE;
        if (actionSet && destroyActionSet) {
            destroyActionSet(actionSet);
        }
        actionSet = XR_NULL_HANDLE;
        leftTrigger = rightTrigger = leftGrip = rightGrip = XR_NULL_HANDLE;
        leftStick = rightStick = XR_NULL_HANDLE;
        leftPrimary = rightPrimary = leftSecondary = rightSecondary = XR_NULL_HANDLE;
        leftMenu = rightMenu = leftStickClick = rightStickClick = XR_NULL_HANDLE;
        leftSelect = rightSelect = leftAimPose = rightAimPose = XR_NULL_HANDLE;
        leftGripPose = rightGripPose = XR_NULL_HANDLE;
    }

    void releaseSessionResources() {
        if (frameBegun && endFrame && session) {
            // Caller must normally finish the frame first; best-effort zero layer.
            XrFrameEndInfo endInfo{XR_TYPE_FRAME_END_INFO};
            endInfo.displayTime = currentFrame.predicted_display_time;
            endInfo.environmentBlendMode = XR_ENVIRONMENT_BLEND_MODE_OPAQUE;
            endInfo.layerCount = 0;
            endInfo.layers = nullptr;
            endFrame(session, &endInfo);
        }
        frameBegun = false;
        frameActive = false;
        releaseEyeImages();
        destroyActionResources();
        if (viewSpace && destroySpace) destroySpace(viewSpace);
        viewSpace = XR_NULL_HANDLE;
        if (referenceSpace && destroySpace) destroySpace(referenceSpace);
        referenceSpace = XR_NULL_HANDLE;
        for (auto& eye : eyes) {
            if (eye.depthRb) { glDeleteRenderbuffers(1, &eye.depthRb); eye.depthRb = 0; }
            if (eye.fbo) { glDeleteFramebuffers(1, &eye.fbo); eye.fbo = 0; }
            if (eye.swapchain && destroySwapchain) destroySwapchain(eye.swapchain);
            eye.swapchain = XR_NULL_HANDLE;
            eye.images.clear();
            eye.acquired = false;
        }
        if (session && destroySession) destroySession(session);
        session = XR_NULL_HANDLE;
        if (instance && destroyInstance) destroyInstance(instance);
        instance = XR_NULL_HANDLE;
        systemId = XR_NULL_SYSTEM_ID;
        sessionBegun = false;
        xrState = XR_SESSION_STATE_UNKNOWN;
        runtimeReady = false;
        exitRequested = false;
        lossPending = false;
        shouldRender = false;
        viewsValid = false;
        gameRendered = false;
        gameEyeMask = 0;
        sessionRunningSeen = false;
        clearRawInput();
        interactionProfile = "unbound";
    }

    void resetSummaryWindow() {
        summaryFramesAttempted = 0;
        summaryFramesSubmitted = 0;
        summarySkippedShouldRender = 0;
        summarySkippedInvalidViews = 0;
        summarySkippedNoGen = 0;
        summaryViewsSubmitted = 0;
        summaryViewsValid = 0;
        summaryFramesWithWorld = 0;
        summaryFramesWithUi = 0;
        summaryWorldEye0Draws = 0;
        summaryWorldEye1Draws = 0;
        summaryUiDraws = 0;
        summaryEndFrameFailures = 0;
        summaryIntervalsMs.clear();
        framesOverBudget = 0;
        missedFrames = 0;
        firstPredictedNs = 0;
    }

    void recordPose(int index, const VrPoseV1& pose) {
        if (index < 0 || index >= static_cast<int>(poseSummaries.size())) return;
        auto& p = poseSummaries[index];
        ++p.samples;
        if (pose.valid) {
            ++p.valid;
            if (pose.tracked) ++p.tracked;
            if (p.hasPrevious) {
                const float dx = pose.position[0] - p.previous[0];
                const float dy = pose.position[1] - p.previous[1];
                const float dz = pose.position[2] - p.previous[2];
                const float d = std::sqrt(dx * dx + dy * dy + dz * dz);
                if (d > p.maxDisplacement) p.maxDisplacement = d;
            }
            p.previous[0] = pose.position[0];
            p.previous[1] = pose.position[1];
            p.previous[2] = pose.position[2];
            p.hasPrevious = true;
            std::memcpy(p.lastPos, pose.position, sizeof(p.lastPos));
            std::memcpy(p.lastQuat, pose.orientation, sizeof(p.lastQuat));
            p.lastValid = true;
        } else {
            if (p.lastValid) {
                nlohmann::json f = {
                    {"source", p.source}, {"space", "reference"},
                    {"invalid_flags", {"orientation_invalid", "position_invalid"}},
                    {"valid_flags", nlohmann::json::array()},
                    {"reason", "tracking_invalid"}, {"session_gen", sessionGen},
                    {"suppressed_count", 0}
                };
                logEvent("vr.pose.rejected", f);
            }
            p.lastValid = false;
        }
    }

    void emitPoseSummaries() {
        for (auto& p : poseSummaries) {
            if (p.samples <= 0) continue;
            nlohmann::json f = {
                {"source", p.source}, {"space", "reference"}, {"reference_space", "local_or_stage"},
                {"time_source", "predicted_display_time"},
                {"sample_count", p.samples}, {"valid_count", p.valid},
                {"invalid_count", p.samples - p.valid}, {"tracked_count", p.tracked},
                {"last_position_m", {p.lastPos[0], p.lastPos[1], p.lastPos[2]}},
                {"last_orientation_xyzw", {p.lastQuat[0], p.lastQuat[1], p.lastQuat[2], p.lastQuat[3]}},
                {"max_displacement_m", p.maxDisplacement},
                {"session_gen", sessionGen}
            };
            logEvent("vr.pose.sampled", f);
            p.samples = 0;
            p.valid = 0;
            p.tracked = 0;
            p.maxDisplacement = 0.0f;
        }
    }

    void emitSummary(double now) {
        if (summaryFramesAttempted <= 0) {
            emitPoseSummaries();
            return;
        }
        std::vector<double> sorted = summaryIntervalsMs;
        std::sort(sorted.begin(), sorted.end());
        auto pct = [&](double p) -> double {
            if (sorted.empty()) return 0.0;
            const size_t i = std::min(sorted.size() - 1,
                static_cast<size_t>(p * static_cast<double>(sorted.size() - 1)));
            return sorted[i];
        };
        frameIntervalP50 = pct(0.50);
        frameIntervalP95 = pct(0.95);
        frameIntervalP99 = pct(0.99);
        const double windowMs = lastSummaryMs > 0.0 ? now - lastSummaryMs : 0.0;
        nlohmann::json f = {
            {"window_ms", windowMs},
            {"frames_attempted", summaryFramesAttempted},
            {"frames_submitted", summaryFramesSubmitted},
            {"frames_skipped_should_render_false", summarySkippedShouldRender},
            {"frames_skipped_invalid_views", summarySkippedInvalidViews},
            {"frames_skipped_no_generation", summarySkippedNoGen},
            {"views_submitted", summaryViewsSubmitted},
            {"views_valid", summaryViewsValid},
            {"expected_views_per_frame", 2},
            {"predicted_display_time_first_ns", firstPredictedNs},
            {"predicted_display_time_last_ns", lastPredictedWindowNs},
            {"swapchain_width", eyes[0].width}, {"swapchain_height", eyes[0].height},
            {"display_refresh_hz", displayPeriodMs > 0.0 ? 1000.0 / displayPeriodMs : 0.0},
            {"frame_interval_p50_ms", frameIntervalP50},
            {"frame_interval_p95_ms", frameIntervalP95},
            {"frame_interval_p99_ms", frameIntervalP99},
            {"frames_over_budget", framesOverBudget},
            {"missed_frames", missedFrames},
            {"gpu_renderer", glRenderer},
            {"adapter_luid_match", false},
            {"gpu_luid_source", "unavailable"},
            {"session_gen", sessionGen},
            {"world_draws_eye0", summaryWorldEye0Draws},
            {"world_draws_eye1", summaryWorldEye1Draws},
            {"ui_draws", summaryUiDraws},
            {"frames_with_world", summaryFramesWithWorld},
            {"frames_with_ui", summaryFramesWithUi},
            {"xr_end_frame_failures", summaryEndFrameFailures}
        };
        logEvent("vr.views.submitted", f);
        if (summaryFramesSubmitted > 0 || summaryWorldEye0Draws > 0 || summaryFramesWithUi > 0) {
            nlohmann::json wf = {
                {"window_ms", windowMs},
                {"frames", summaryFramesSubmitted},
                {"eye0_world_draws", summaryWorldEye0Draws},
                {"eye1_world_draws", summaryWorldEye1Draws},
                {"ui_draws", summaryUiDraws},
                {"frames_with_world", summaryFramesWithWorld},
                {"frames_with_ui", summaryFramesWithUi},
                {"expected_views_per_frame", 2},
                {"session_gen", sessionGen},
                {"game_generation", 0},
                {"game_generation_known", false},
                {"scene", "game"}
            };
            logEvent("vr.render.world", wf);
        }
        resetSummaryWindow();
        lastSummaryMs = now;
        emitPoseSummaries();
    }

    void emitDeviceDetected() {
        nlohmann::json f = {
            {"runtime_name", runtimeName},
            {"runtime_version", runtimeVersion},
            {"system_name", systemName},
            {"vendor_id", vendorId},
            {"session_generation", sessionGen},
            {"model_id", nullptr},
            {"model_source", "unavailable"},
            {"serial", nullptr},
            {"serial_reason", "unavailable"}
        };
        logEvent("vr.device.detected", f);
    }

    bool probeAndInitialize() {
        const double probeStart = nowMs();
        if (!loadLoader()) {
            emitFailed("loader_load", XR_ERROR_RUNTIME_UNAVAILABLE, "loader_missing", "desktop");
            return false;
        }
        if (!getInstanceProc || !createInstance) {
            emitFailed("loader_load", XR_ERROR_RUNTIME_UNAVAILABLE, "loader_symbols", "desktop");
            return false;
        }
        if (enumerateInstanceExtensions) {
            std::uint32_t extCount = 0;
            XrResult er = enumerateInstanceExtensions(nullptr, 0, &extCount, nullptr);
            std::vector<XrExtensionProperties> props;
            bool hasGl = false;
            if (XR_SUCCEEDED(er) && extCount > 0) {
                props.resize(extCount);
                for (auto& p : props) p.type = XR_TYPE_EXTENSION_PROPERTIES;
                er = enumerateInstanceExtensions(nullptr, extCount, &extCount, props.data());
                if (XR_SUCCEEDED(er)) {
                    for (const auto& p : props) {
                        if (std::strcmp(p.extensionName, XR_KHR_OPENGL_ENABLE_EXTENSION_NAME) == 0) {
                            hasGl = true;
                            break;
                        }
                    }
                }
            }
            if (extCount > 0 && !hasGl) {
                emitFailed("extension_check", XR_ERROR_EXTENSION_NOT_PRESENT,
                           "opengl_extension_missing", "desktop");
                return false;
            }
        }
        XrApplicationInfo app{};
        std::snprintf(app.applicationName, sizeof(app.applicationName), "MiMITA");
        app.applicationVersion = 1;
        std::snprintf(app.engineName, sizeof(app.engineName), "MiMITA");
        app.engineVersion = 1;
        app.apiVersion = XR_API_VERSION_1_0;
        const char* extensions[] = { XR_KHR_OPENGL_ENABLE_EXTENSION_NAME };
        XrInstanceCreateInfo ici{XR_TYPE_INSTANCE_CREATE_INFO};
        ici.createFlags = 0;
        ici.applicationInfo = app;
        ici.enabledExtensionCount = 1;
        ici.enabledExtensionNames = extensions;
        XrResult r = createInstance(&ici, &instance);
        if (XR_FAILED(r)) {
            emitFailed("instance_create", r, "runtime_probe", "desktop");
            instance = XR_NULL_HANDLE;
            return false;
        }
        if (!loadProc("xrGetInstanceProperties", getInstanceProperties) ||
            !loadProc("xrGetSystem", getSystem) ||
            !loadProc("xrGetSystemProperties", getSystemProperties) ||
            !loadProc("xrGetOpenGLGraphicsRequirementsKHR", getOpenGLGraphicsRequirements) ||
            !loadProc("xrEnumerateViewConfigurations", enumerateViewConfigurations) ||
            !loadProc("xrEnumerateViewConfigurationViews", enumerateViewConfigurationViews) ||
            !loadProc("xrCreateSession", createSession) ||
            !loadProc("xrDestroySession", destroySession) ||
            !loadProc("xrBeginSession", beginSession) ||
            !loadProc("xrEndSession", endSession) ||
            !loadProc("xrPollEvent", pollEvent) ||
            !loadProc("xrWaitFrame", waitFrame) ||
            !loadProc("xrBeginFrame", beginFrame) ||
            !loadProc("xrEndFrame", endFrame) ||
            !loadProc("xrLocateViews", locateViews) ||
            !loadProc("xrLocateSpace", locateSpace) ||
            !loadProc("xrCreateReferenceSpace", createReferenceSpace) ||
            !loadProc("xrDestroySpace", destroySpace) ||
            !loadProc("xrEnumerateSwapchainFormats", enumerateSwapchainFormats) ||
            !loadProc("xrCreateSwapchain", createSwapchain) ||
            !loadProc("xrDestroySwapchain", destroySwapchain) ||
            !loadProc("xrEnumerateSwapchainImages", enumerateSwapchainImages) ||
            !loadProc("xrAcquireSwapchainImage", acquireSwapchainImage) ||
            !loadProc("xrWaitSwapchainImage", waitSwapchainImage) ||
            !loadProc("xrReleaseSwapchainImage", releaseSwapchainImage) ||
            !loadProc("xrCreateActionSet", createActionSet) ||
            !loadProc("xrDestroyActionSet", destroyActionSet) ||
            !loadProc("xrCreateAction", createAction) ||
            !loadProc("xrSuggestInteractionProfileBindings", suggestInteractionProfileBindings) ||
            !loadProc("xrAttachSessionActionSets", attachSessionActionSets) ||
            !loadProc("xrCreateActionSpace", createActionSpace) ||
            !loadProc("xrSyncActions", syncActions) ||
            !loadProc("xrGetActionStateBoolean", getActionStateBoolean) ||
            !loadProc("xrGetActionStateFloat", getActionStateFloat) ||
            !loadProc("xrGetActionStateVector2f", getActionStateVector2f) ||
            !loadProc("xrGetActionStatePose", getActionStatePose) ||
            !loadProc("xrGetCurrentInteractionProfile", getCurrentInteractionProfile) ||
            !loadProc("xrDestroyInstance", destroyInstance)) {
            emitFailed("runtime_probe", XR_ERROR_FUNCTION_UNSUPPORTED,
                       "missing_core_function", "desktop");
            releaseSessionResources();
            return false;
        }
        if (getInstanceProperties) {
            XrInstanceProperties ip{XR_TYPE_INSTANCE_PROPERTIES};
            if (XR_SUCCEEDED(getInstanceProperties(instance, &ip))) {
                runtimeName = ip.runtimeName;
                char ver[64]{};
                std::snprintf(ver, sizeof(ver), "%u.%u.%u",
                              XR_VERSION_MAJOR(ip.runtimeVersion),
                              XR_VERSION_MINOR(ip.runtimeVersion),
                              XR_VERSION_PATCH(ip.runtimeVersion));
                runtimeVersion = ver;
            }
        }
        XrSystemGetInfo systemGetInfo{XR_TYPE_SYSTEM_GET_INFO};
        systemGetInfo.formFactor = XR_FORM_FACTOR_HEAD_MOUNTED_DISPLAY;
        r = getSystem(instance, &systemGetInfo, &systemId);
        if (XR_FAILED(r)) {
            const char* reason = (r == XR_ERROR_FORM_FACTOR_UNAVAILABLE) ? "hmd_unavailable"
                : (r == XR_ERROR_RUNTIME_UNAVAILABLE ? "runtime_unavailable" : "system_unavailable");
            emitFailed("system_get", r, reason, "desktop");
            releaseSessionResources();
            return false;
        }
        XrSystemProperties props{XR_TYPE_SYSTEM_PROPERTIES};
        if (XR_SUCCEEDED(getSystemProperties(instance, systemId, &props))) {
            systemName = props.systemName;
            vendorId = props.vendorId;
            if (runtimeName.empty()) runtimeName = props.systemName;
        }
        XrGraphicsRequirementsOpenGLKHR req{XR_TYPE_GRAPHICS_REQUIREMENTS_OPENGL_KHR};
        r = getOpenGLGraphicsRequirements(instance, systemId, &req);
        if (XR_FAILED(r)) {
            emitFailed("graphics_requirements", r, "opengl_requirements_failed", "desktop");
            releaseSessionResources();
            return false;
        }
        // R-VR-PC-01: Check the current context against the runtime minimum.
        GLint major = 0, minor = 0;
        glGetIntegerv(GL_MAJOR_VERSION, &major);
        glGetIntegerv(GL_MINOR_VERSION, &minor);
        const XrVersion glVersion = XR_MAKE_VERSION(major > 0 ? major : 0, minor > 0 ? minor : 0, 0);
        const bool validVersion = major > 0 && minor >= 0;
        const bool meetsMinimum = validVersion && glVersion >= req.minApiVersionSupported;
        const bool newerThanTested = req.maxApiVersionSupported != 0 && glVersion > req.maxApiVersionSupported;
        const auto versionString = [](XrVersion v) {
            return std::to_string(XR_VERSION_MAJOR(v)) + "." + std::to_string(XR_VERSION_MINOR(v));
        };
        logEvent("vr.graphics.checked", {
            {"actual_gl", versionString(glVersion)},
            {"minimum_gl", versionString(req.minApiVersionSupported)},
            {"maximum_tested_gl", versionString(req.maxApiVersionSupported)},
            {"valid_version", validVersion}, {"meets_minimum", meetsMinimum},
            {"newer_than_tested", newerThanTested}
        });
        if (!meetsMinimum) {
            emitFailed("graphics_requirements", XR_ERROR_GRAPHICS_DEVICE_INVALID,
                       "opengl_version_unsupported", "desktop");
            releaseSessionResources();
            return false;
        }
        const char* renderer = reinterpret_cast<const char*>(glGetString(GL_RENDERER));
        glRenderer = renderer ? renderer : "unknown";
        probeMs = nowMs() - probeStart;
        runtimeReady = true;
        emitDeviceDetected();
        return true;
    }

    bool createActionSetResources() {
        if (!actionSet) {
            XrActionSetCreateInfo asci{XR_TYPE_ACTION_SET_CREATE_INFO};
            std::snprintf(asci.actionSetName, sizeof(asci.actionSetName), "mimita");
            std::snprintf(asci.localizedActionSetName, sizeof(asci.localizedActionSetName), "MiMITA");
            asci.priority = 0;
            XrResult r = createActionSet(instance, &asci, &actionSet);
            if (XR_FAILED(r)) {
                emitFailed("action_set_create", r, "action_set_create_failed", "desktop");
                actionSet = XR_NULL_HANDLE;
                return false;
            }
        }
        auto makeAction = [&](const char* name, const char* localized, XrActionType type,
                              XrAction& out) -> bool {
            if (out) return true;
            XrActionCreateInfo aci{XR_TYPE_ACTION_CREATE_INFO};
            std::snprintf(aci.actionName, sizeof(aci.actionName), "%s", name);
            std::snprintf(aci.localizedActionName, sizeof(aci.localizedActionName), "%s", localized);
            aci.actionType = type;
            aci.countSubactionPaths = 0;
            XrResult r = createAction(actionSet, &aci, &out);
            if (XR_FAILED(r)) {
                emitFailed("action_set_create", r, "action_create_failed", "desktop");
                out = XR_NULL_HANDLE;
                return false;
            }
            return true;
        };
        if (!makeAction("trigger_left", "Left trigger", XR_ACTION_TYPE_FLOAT_INPUT, leftTrigger) ||
            !makeAction("trigger_right", "Right trigger", XR_ACTION_TYPE_FLOAT_INPUT, rightTrigger) ||
            !makeAction("grip_left", "Left grip", XR_ACTION_TYPE_FLOAT_INPUT, leftGrip) ||
            !makeAction("grip_right", "Right grip", XR_ACTION_TYPE_FLOAT_INPUT, rightGrip) ||
            !makeAction("stick_left", "Left stick", XR_ACTION_TYPE_VECTOR2F_INPUT, leftStick) ||
            !makeAction("stick_right", "Right stick", XR_ACTION_TYPE_VECTOR2F_INPUT, rightStick) ||
            !makeAction("primary_left", "Left primary", XR_ACTION_TYPE_BOOLEAN_INPUT, leftPrimary) ||
            !makeAction("primary_right", "Right primary", XR_ACTION_TYPE_BOOLEAN_INPUT, rightPrimary) ||
            !makeAction("secondary_left", "Left secondary", XR_ACTION_TYPE_BOOLEAN_INPUT, leftSecondary) ||
            !makeAction("secondary_right", "Right secondary", XR_ACTION_TYPE_BOOLEAN_INPUT, rightSecondary) ||
            !makeAction("menu_left", "Left menu", XR_ACTION_TYPE_BOOLEAN_INPUT, leftMenu) ||
            !makeAction("menu_right", "Right menu", XR_ACTION_TYPE_BOOLEAN_INPUT, rightMenu) ||
            !makeAction("stick_click_left", "Left stick click", XR_ACTION_TYPE_BOOLEAN_INPUT, leftStickClick) ||
            !makeAction("stick_click_right", "Right stick click", XR_ACTION_TYPE_BOOLEAN_INPUT, rightStickClick) ||
            !makeAction("select_left", "Left select", XR_ACTION_TYPE_BOOLEAN_INPUT, leftSelect) ||
            !makeAction("select_right", "Right select", XR_ACTION_TYPE_BOOLEAN_INPUT, rightSelect) ||
            !makeAction("aim_left", "Left aim pose", XR_ACTION_TYPE_POSE_INPUT, leftAimPose) ||
            !makeAction("aim_right", "Right aim pose", XR_ACTION_TYPE_POSE_INPUT, rightAimPose) ||
            !makeAction("grip_pose_left", "Left grip pose", XR_ACTION_TYPE_POSE_INPUT, leftGripPose) ||
            !makeAction("grip_pose_right", "Right grip pose", XR_ACTION_TYPE_POSE_INPUT, rightGripPose)) {
            return false;
        }

        const char* leftHand = "/user/hand/left";
        const char* rightHand = "/user/hand/right";
        auto path = [&](const char* p, XrPath& out) -> bool {
            // xrStringToPath is loaded as an instance proc.
            static PFN_xrStringToPath stringToPath = nullptr;
            if (!stringToPath) loadProc("xrStringToPath", stringToPath);
            if (!stringToPath) return false;
            return XR_SUCCEEDED(stringToPath(instance, p, &out));
        };
        auto suggest = [&](const std::string& profile,
                           const std::vector<std::pair<XrAction, std::string>>& entries) {
            std::vector<XrActionSuggestedBinding> bindings;
            for (const auto& [action, p] : entries) {
                XrPath xp = XR_NULL_PATH;
                if (!path(p.c_str(), xp)) continue;
                bindings.push_back(XrActionSuggestedBinding{action, xp});
            }
            if (bindings.empty()) return;
            XrInteractionProfileSuggestedBinding s{XR_TYPE_INTERACTION_PROFILE_SUGGESTED_BINDING};
            XrPath profilePath = XR_NULL_PATH;
            if (!path(profile.c_str(), profilePath)) return;
            s.interactionProfile = profilePath;
            s.countSuggestedBindings = static_cast<std::uint32_t>(bindings.size());
            s.suggestedBindings = bindings.data();
            // Some runtimes reject unknown vendor profiles. This is advisory;
            // the runtime keeps the profiles it understands.
            suggestInteractionProfileBindings(instance, &s);
        };
        const std::string L = leftHand;
        const std::string R = rightHand;
        suggest("/interaction_profiles/khr/simple_controller", {
            {leftSelect, L + "/input/select/click"},
            {rightSelect, R + "/input/select/click"},
            {leftMenu, L + "/input/menu/click"},
            {leftAimPose, L + "/input/aim/pose"},
            {rightAimPose, R + "/input/aim/pose"},
            {leftGripPose, L + "/input/grip/pose"},
            {rightGripPose, R + "/input/grip/pose"},
        });
        suggest("/interaction_profiles/oculus/touch_controller", {
            {leftTrigger, L + "/input/trigger/value"},
            {rightTrigger, R + "/input/trigger/value"},
            {leftGrip, L + "/input/squeeze/value"},
            {rightGrip, R + "/input/squeeze/value"},
            {leftStick, L + "/input/thumbstick"},
            {rightStick, R + "/input/thumbstick"},
            {leftPrimary, L + "/input/x/click"},
            {leftSecondary, L + "/input/y/click"},
            {rightPrimary, R + "/input/a/click"},
            {rightSecondary, R + "/input/b/click"},
            {leftMenu, L + "/input/menu/click"},
            {leftStickClick, L + "/input/thumbstick/click"},
            {rightStickClick, R + "/input/thumbstick/click"},
            {leftAimPose, L + "/input/aim/pose"},
            {rightAimPose, R + "/input/aim/pose"},
            {leftGripPose, L + "/input/grip/pose"},
            {rightGripPose, R + "/input/grip/pose"},
        });
        suggest("/interaction_profiles/meta/touch_controller_plus", {
            {leftTrigger, L + "/input/trigger/value"},
            {rightTrigger, R + "/input/trigger/value"},
            {leftGrip, L + "/input/squeeze/value"},
            {rightGrip, R + "/input/squeeze/value"},
            {leftStick, L + "/input/thumbstick"},
            {rightStick, R + "/input/thumbstick"},
            {leftPrimary, L + "/input/x/click"},
            {leftSecondary, L + "/input/y/click"},
            {rightPrimary, R + "/input/a/click"},
            {rightSecondary, R + "/input/b/click"},
            {leftMenu, L + "/input/menu/click"},
            {leftStickClick, L + "/input/thumbstick/click"},
            {rightStickClick, R + "/input/thumbstick/click"},
            {leftAimPose, L + "/input/aim/pose"},
            {rightAimPose, R + "/input/aim/pose"},
            {leftGripPose, L + "/input/grip/pose"},
            {rightGripPose, R + "/input/grip/pose"},
        });

        if (attachSessionActionSets) {
            XrSessionActionSetsAttachInfo attach{XR_TYPE_SESSION_ACTION_SETS_ATTACH_INFO};
            attach.countActionSets = 1;
            attach.actionSets = &actionSet;
            if (XR_FAILED(attachSessionActionSets(session, &attach))) {
                emitFailed("action_set_create", XR_ERROR_RUNTIME_FAILURE,
                           "action_set_attach_failed", "desktop");
                return false;
            }
        }
        auto createSpace = [&](XrAction action, XrSpace& out) {
            // Each action is bound to one hand path, so no subaction path is
            // needed on the action or its space.
            XrActionSpaceCreateInfo ci{XR_TYPE_ACTION_SPACE_CREATE_INFO};
            ci.action = action;
            ci.subactionPath = XR_NULL_PATH;
            ci.poseInActionSpace.orientation = {0, 0, 0, 1};
            ci.poseInActionSpace.position = {0, 0, 0};
            if (XR_FAILED(createActionSpace(session, &ci, &out))) {
                out = XR_NULL_HANDLE;
                return false;
            }
            return true;
        };
        if (!createSpace(leftAimPose, leftAimSpace) ||
            !createSpace(rightAimPose, rightAimSpace) ||
            !createSpace(leftGripPose, leftGripSpace) ||
            !createSpace(rightGripPose, rightGripSpace)) {
            emitFailed("action_set_create", XR_ERROR_RUNTIME_FAILURE,
                       "action_space_create_failed", "desktop");
            return false;
        }
        return true;
    }

    bool createSessionResources() {
        if (!runtimeReady && !probeAndInitialize()) return false;
        using WglGetCurrentDCFn = HDC (WINAPI*)();
        using WglGetCurrentContextFn = HGLRC (WINAPI*)();
        HMODULE gl = GetModuleHandleA("opengl32.dll");
        auto getDC = gl ? reinterpret_cast<WglGetCurrentDCFn>(
            reinterpret_cast<void*>(GetProcAddress(gl, "wglGetCurrentDC"))) : nullptr;
        auto getRC = gl ? reinterpret_cast<WglGetCurrentContextFn>(
            reinterpret_cast<void*>(GetProcAddress(gl, "wglGetCurrentContext"))) : nullptr;
        HDC hdc = getDC ? getDC() : nullptr;
        HGLRC hglrc = getRC ? getRC() : nullptr;
        if (!hdc || !hglrc) {
            emitFailed("graphics_binding", XR_ERROR_GRAPHICS_DEVICE_INVALID,
                       "no_current_wgl_context", "desktop");
            return false;
        }
        XrGraphicsBindingOpenGLWin32KHR binding{XR_TYPE_GRAPHICS_BINDING_OPENGL_WIN32_KHR};
        binding.hDC = hdc;
        binding.hGLRC = hglrc;
        XrSessionCreateInfo sci{XR_TYPE_SESSION_CREATE_INFO};
        sci.next = &binding;
        sci.createFlags = 0;
        sci.systemId = systemId;
        XrResult r = createSession(instance, &sci, &session);
        if (XR_FAILED(r)) {
            emitFailed("session_create", r, "session_create_failed", "desktop");
            session = XR_NULL_HANDLE;
            releaseSessionResources();
            return false;
        }
        createdSessionMs = nowMs();
        XrReferenceSpaceCreateInfo rsci{XR_TYPE_REFERENCE_SPACE_CREATE_INFO};
        rsci.referenceSpaceType = XR_REFERENCE_SPACE_TYPE_STAGE;
        rsci.poseInReferenceSpace.orientation = {0, 0, 0, 1};
        rsci.poseInReferenceSpace.position = {0, 0, 0};
        r = createReferenceSpace(session, &rsci, &referenceSpace);
        if (XR_FAILED(r)) {
            rsci.referenceSpaceType = XR_REFERENCE_SPACE_TYPE_LOCAL;
            r = createReferenceSpace(session, &rsci, &referenceSpace);
        }
        if (XR_FAILED(r)) {
            emitFailed("session_create", r, "reference_space_failed", "desktop");
            releaseSessionResources();
            return false;
        }
        rsci.referenceSpaceType = XR_REFERENCE_SPACE_TYPE_VIEW;
        if (XR_FAILED(createReferenceSpace(session, &rsci, &viewSpace))) viewSpace = XR_NULL_HANDLE;

        XrViewConfigurationType viewConfig = XR_VIEW_CONFIGURATION_TYPE_PRIMARY_STEREO;
        std::uint32_t viewCount = 0;
        r = enumerateViewConfigurationViews(instance, systemId, viewConfig, 0, &viewCount, nullptr);
        if (XR_FAILED(r) || viewCount == 0 || viewCount > 2) {
            emitFailed("view_config", r, "stereo_views_unavailable", "desktop");
            releaseSessionResources();
            return false;
        }
        std::vector<XrViewConfigurationView> configViews(viewCount);
        for (auto& v : configViews) v.type = XR_TYPE_VIEW_CONFIGURATION_VIEW;
        r = enumerateViewConfigurationViews(instance, systemId, viewConfig, viewCount, &viewCount, configViews.data());
        if (XR_FAILED(r) || viewCount != 2) {
            emitFailed("view_config", r, "stereo_views_unavailable", "desktop");
            releaseSessionResources();
            return false;
        }
        std::uint32_t formatCount = 0;
        r = enumerateSwapchainFormats(session, 0, &formatCount, nullptr);
        if (XR_FAILED(r) || formatCount == 0) {
            emitFailed("swapchain_create", r, "swapchain_formats_unavailable", "desktop");
            releaseSessionResources();
            return false;
        }
        std::vector<std::int64_t> formats(formatCount);
        enumerateSwapchainFormats(session, formatCount, &formatCount, formats.data());
        std::int64_t chosen = 0;
        for (std::int64_t fmt : formats) {
            if (fmt == static_cast<std::int64_t>(GL_SRGB8_ALPHA8) ||
                fmt == static_cast<std::int64_t>(GL_RGBA8)) { chosen = fmt; break; }
        }
        if (chosen == 0 && !formats.empty()) chosen = formats[0];
        for (int eye = 0; eye < 2; ++eye) {
            Eye& e = eyes[eye];
            e.recommendedWidth = static_cast<std::int32_t>(configViews[eye].recommendedImageRectWidth);
            e.recommendedHeight = static_cast<std::int32_t>(configViews[eye].recommendedImageRectHeight);
            e.maxWidth = static_cast<std::int32_t>(configViews[eye].maxImageRectWidth);
            e.maxHeight = static_cast<std::int32_t>(configViews[eye].maxImageRectHeight);
            e.width = std::max(1, static_cast<std::int32_t>(std::lround(e.recommendedWidth * cfg.render_scale)));
            e.height = std::max(1, static_cast<std::int32_t>(std::lround(e.recommendedHeight * cfg.render_scale)));
            if (e.maxWidth > 0) e.width = std::min(e.width, e.maxWidth);
            if (e.maxHeight > 0) e.height = std::min(e.height, e.maxHeight);
            e.format = chosen;
            XrSwapchainCreateInfo ci{XR_TYPE_SWAPCHAIN_CREATE_INFO};
            ci.createFlags = 0;
            ci.usageFlags = XR_SWAPCHAIN_USAGE_COLOR_ATTACHMENT_BIT | XR_SWAPCHAIN_USAGE_SAMPLED_BIT;
            ci.format = chosen;
            ci.sampleCount = 1;
            ci.width = static_cast<std::uint32_t>(e.width);
            ci.height = static_cast<std::uint32_t>(e.height);
            ci.faceCount = 1;
            ci.arraySize = 1;
            ci.mipCount = 1;
            r = createSwapchain(session, &ci, &e.swapchain);
            if (XR_FAILED(r)) {
                emitFailed("swapchain_create", r, "swapchain_create_failed", "desktop");
                releaseSessionResources();
                return false;
            }
            std::uint32_t imageCount = 0;
            enumerateSwapchainImages(e.swapchain, 0, &imageCount, nullptr);
            e.images.resize(imageCount);
            for (auto& img : e.images) img.type = XR_TYPE_SWAPCHAIN_IMAGE_OPENGL_KHR;
            enumerateSwapchainImages(e.swapchain, imageCount, &imageCount,
                reinterpret_cast<XrSwapchainImageBaseHeader*>(e.images.data()));
            glGenFramebuffers(1, &e.fbo);
            glGenRenderbuffers(1, &e.depthRb);
            glBindRenderbuffer(GL_RENDERBUFFER, e.depthRb);
            glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH_COMPONENT24,
                                  e.width, e.height);
            glBindFramebuffer(GL_FRAMEBUFFER, e.fbo);
            glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT,
                                      GL_RENDERBUFFER, e.depthRb);
            glBindFramebuffer(GL_FRAMEBUFFER, 0);
            glBindRenderbuffer(GL_RENDERBUFFER, 0);
            nlohmann::json sf = {
                {"view_index", eye}, {"recommended_width", e.recommendedWidth},
                {"recommended_height", e.recommendedHeight},
                {"max_width", e.maxWidth}, {"max_height", e.maxHeight},
                {"actual_width", e.width}, {"actual_height", e.height},
                {"format", static_cast<std::int64_t>(chosen)}, {"sample_count", 1},
                {"session_gen", sessionGen + 1}
            };
            logEvent("vr.swapchain.ready", sf);
        }
        ++sessionGen;
        if (!createActionSetResources()) {
            releaseSessionResources();
            return false;
        }
        resetSummaryWindow();
        lastSummaryMs = 0.0;
        lastPredictedNs = 0.0;
        lastFrameTimeMs = 0.0;
        return true;
    }

    void requestExitInternal(const std::string& reason) {
        if (!session) return;
        if (!exitRequested) stopRequestedMs = nowMs();
        exitRequested = true;
        stopReason = reason;
        if (appState != "stopping") emitChanged("stopping", reason);
        if (sessionBegun && endSession) {
            const XrResult r = endSession(session);
            if (XR_FAILED(r) && r != XR_ERROR_SESSION_NOT_RUNNING) {
                emitFailed("session_stopping", r, "end_session_failed", "desktop");
            }
        } else if (!sessionBegun) {
            // No frame loop can run before READY; return to desktop now.
            if (appState == "stopping") {
                emitChanged("desktop", reason);
                releaseSessionResources();
            }
        }
    }

    void requestFocusLoss() {
        if (appState == "running") {
            emitChanged("suspended", "focus_lost");
            clearRawInput();
            hadFocus = false;
        }
        clearRawInput();
    }

    void handleStateEvent(XrSessionState next) {
        xrState = next;
        switch (next) {
            case XR_SESSION_STATE_READY:
                if (session && !sessionBegun && appState == "starting" && !exitRequested) {
                    XrSessionBeginInfo begin{XR_TYPE_SESSION_BEGIN_INFO};
                    begin.primaryViewConfigurationType = XR_VIEW_CONFIGURATION_TYPE_PRIMARY_STEREO;
                    const XrResult r = beginSession(session, &begin);
                    if (XR_FAILED(r)) {
                        emitFailed("session_begin", r, "session_begin_failed", "desktop");
                        if (autoLaunchPending && !launchResolvedEmitted)
                            emitLaunchResolved(launchPreference, "desktop", "session_failed");
                        autoLaunchPending = false;
                        requestExitInternal("init_failed");
                    } else {
                        sessionBegun = true;
                        createdSessionMs = nowMs();
                    }
                }
                break;
            case XR_SESSION_STATE_SYNCHRONIZED:
                if (appState == "running") requestFocusLoss();
                break;
            case XR_SESSION_STATE_VISIBLE:
            case XR_SESSION_STATE_FOCUSED:
                if (appState == "starting") {
                    emitChanged("running", pendingStartReason);
                    sessionRunningSeen = true;
                    hadFocus = next == XR_SESSION_STATE_FOCUSED;
                    if (autoLaunchPending && !launchResolvedEmitted)
                        emitLaunchResolved(launchPreference, "vr", "vr_running");
                    autoLaunchPending = false;
                } else if (appState == "suspended") {
                    emitChanged("running", "focus_gained");
                    hadFocus = next == XR_SESSION_STATE_FOCUSED;
                } else if (appState == "running") {
                    hadFocus = next == XR_SESSION_STATE_FOCUSED;
                }
                break;
            case XR_SESSION_STATE_STOPPING:
                if (appState != "stopping") {
                    if (!exitRequested && !lossPending) {
                        lossPending = true;
                        exitRequested = true;
                        stopRequestedMs = nowMs();
                        emitFailed("session_loss", XR_ERROR_SESSION_LOST, "session_loss", "desktop");
                        emitChanged("stopping", "session_loss");
                        if (autoLaunchPending && !launchResolvedEmitted)
                            emitLaunchResolved(launchPreference, "desktop", "session_failed");
                        autoLaunchPending = false;
                        if (sessionBegun && endSession) endSession(session);
                    } else {
                        emitChanged("stopping", stopReason.empty() ? "manual_exit" : stopReason);
                    }
                }
                break;
            case XR_SESSION_STATE_LOSS_PENDING:
                lossPending = true;
                exitRequested = true;
                stopRequestedMs = nowMs();
                emitFailed("session_loss", XR_SESSION_LOSS_PENDING, "session_loss", "desktop");
                if (autoLaunchPending && !launchResolvedEmitted)
                    emitLaunchResolved(launchPreference, "desktop", "session_failed");
                autoLaunchPending = false;
                emitChanged("stopping", "session_loss");
                break;
            case XR_SESSION_STATE_IDLE: {
                if (appState == "stopping" || exitRequested) {
                    const std::string reason = lossPending ? "session_loss"
                        : (stopReason.empty() ? "manual_exit" : stopReason);
                    emitChanged("desktop", reason);
                    releaseSessionResources();
                }
                break;
            }
            case XR_SESSION_STATE_EXITING:
                exitRequested = true;
                if (appState != "stopping") {
                    stopReason = "shutdown";
                    emitChanged("stopping", "shutdown");
                }
                break;
            default: break;
        }
    }

    void pollEvents() {
        if (!session || !pollEvent) return;
        for (;;) {
            XrEventDataBuffer ev{};
            ev.type = XR_TYPE_EVENT_DATA_BUFFER;
            const XrResult r = pollEvent(instance, &ev);
            if (r == XR_EVENT_UNAVAILABLE) break;
            if (XR_FAILED(r)) break;
            if (ev.type == XR_TYPE_EVENT_DATA_SESSION_STATE_CHANGED) {
                auto* changed = reinterpret_cast<XrEventDataSessionStateChanged*>(&ev);
                handleStateEvent(changed->state);
                if (!session) break;
            } else if (ev.type == XR_TYPE_EVENT_DATA_INTERACTION_PROFILE_CHANGED) {
                if (getCurrentInteractionProfile && referenceSpace) {
                    PFN_xrStringToPath stringToPath = nullptr;
                    PFN_xrPathToString pathToString = nullptr;
                    if (loadProc("xrStringToPath", stringToPath) &&
                        loadProc("xrPathToString", pathToString)) {
                        XrPath leftPath = XR_NULL_PATH;
                        if (XR_SUCCEEDED(stringToPath(instance, "/user/hand/left", &leftPath))) {
                            XrInteractionProfileState ls{XR_TYPE_INTERACTION_PROFILE_STATE};
                            if (XR_SUCCEEDED(getCurrentInteractionProfile(session, leftPath, &ls)) &&
                                ls.interactionProfile != XR_NULL_PATH) {
                                char buf[256]{};
                                std::uint32_t len = 0;
                                if (XR_SUCCEEDED(pathToString(instance, ls.interactionProfile,
                                                                sizeof(buf), &len, buf))) {
                                    interactionProfile = buf;
                                    std::snprintf(currentFrame.interaction_profile,
                                                  sizeof(currentFrame.interaction_profile),
                                                  "%s", interactionProfile.c_str());
                                }
                            }
                        }
                    }
                }
            }
        }
    }

    void updateTimeouts() {
        const double now = nowMs();
        // The startup target is measured from process start for reporting, but
        // the failure budget for session begin must be measured from session
        // creation; otherwise a slow runtime probe can consume the whole
        // budget before the runtime has a chance to report READY.
        if (autoLaunchPending && !launchResolvedEmitted && appState == "starting" &&
            createdSessionMs > 0.0 &&
            now - createdSessionMs > cfg.session_begin_timeout_ms) {
            emitFailed("session_begin", XR_TIMEOUT_EXPIRED, "startup_timeout", "desktop");
            emitLaunchResolved(launchPreference, "desktop", "startup_timeout");
            autoLaunchPending = false;
            requestExitInternal("startup_timeout");
            return;
        }
        if (appState == "starting" && createdSessionMs > 0.0 &&
            now - createdSessionMs > cfg.session_begin_timeout_ms) {
            emitFailed("session_begin", XR_TIMEOUT_EXPIRED, "session_begin_timeout", "desktop");
            if (autoLaunchPending && !launchResolvedEmitted)
                emitLaunchResolved(launchPreference, "desktop", "startup_timeout");
            autoLaunchPending = false;
            requestExitInternal("init_failed");
        }
        if (appState == "stopping" && stopRequestedMs > 0.0 &&
            now - stopRequestedMs > cfg.exit_to_desktop_timeout_ms) {
            emitFailed("session_stopping", XR_TIMEOUT_EXPIRED, "exit_timeout", "desktop");
            emitChanged("desktop", lossPending ? "session_loss" : stopReason);
            releaseSessionResources();
        }
    }

    void handlePendingRequests(double now) {
        if (pendingRecenter.exchange(false)) {
            // The gameplay/presentation transform is applied by the game
            // camera adapter; host records the request completion.
            logEvent("vr.recenter.requested", {
                {"reason", "manual_recenter"}, {"session_gen", sessionGen},
                {"elapsed_since_launch_ms", processElapsedMs()}
            });
        }
        if (pendingClearInput.exchange(false)) clearRawInput();
        if (pendingExit.exchange(false)) {
            if (session) requestExitInternal("manual_exit");
        }
        if (pendingEnter.exchange(false)) {
            if (appState == "desktop" && !session) {
                pendingStartReason = "manual_enter";
                autoLaunchPending = false;
                if (probeAndInitialize() && createSessionResources()) {
                    emitChanged("starting", "manual_enter");
                } else if (!launchResolvedEmitted) {
                    emitLaunchResolved(launchPreference, "desktop", "session_failed");
                }
            }
        }
        if (appState == "starting" && now - createdSessionMs > cfg.session_begin_timeout_ms)
            updateTimeouts();
    }

    XrPosef locateSpacePose(XrSpace space, XrTime time, VrPoseV1& out) {
        out = VrPoseV1{};
        if (!space || !locateSpace || !referenceSpace) return {};
        XrSpaceLocation loc{XR_TYPE_SPACE_LOCATION};
        const XrResult r = locateSpace(space, referenceSpace, time, &loc);
        if (XR_FAILED(r)) return {};
        const bool valid =
            (loc.locationFlags & (XR_SPACE_LOCATION_POSITION_VALID_BIT | XR_SPACE_LOCATION_ORIENTATION_VALID_BIT)) ==
            (XR_SPACE_LOCATION_POSITION_VALID_BIT | XR_SPACE_LOCATION_ORIENTATION_VALID_BIT);
        const bool tracked =
            (loc.locationFlags & (XR_SPACE_LOCATION_POSITION_TRACKED_BIT | XR_SPACE_LOCATION_ORIENTATION_TRACKED_BIT)) ==
            (XR_SPACE_LOCATION_POSITION_TRACKED_BIT | XR_SPACE_LOCATION_ORIENTATION_TRACKED_BIT);
        out.valid = valid ? 1 : 0;
        out.tracked = tracked ? 1 : 0;
        if (valid) xrPoseToMimita(loc.pose, out);
        return loc.pose;
    }

    void sampleActions(XrTime displayTime) {
        if (!actionSet || !syncActions || !getActionStateFloat || !getActionStateVector2f ||
            !getActionStateBoolean) return;
        XrActiveActionSet active{actionSet, XR_NULL_PATH};
        XrActionsSyncInfo sync{XR_TYPE_ACTIONS_SYNC_INFO};
        sync.countActiveActionSets = 1;
        sync.activeActionSets = &active;
        if (XR_FAILED(syncActions(session, &sync))) return;
        auto readFloat = [&](XrAction action, const char*, float& out) {
            out = 0.0f;
            if (!action) return;
            XrActionStateGetInfo gi{XR_TYPE_ACTION_STATE_GET_INFO};
            gi.action = action;
            gi.subactionPath = XR_NULL_PATH;
            XrActionStateFloat st{XR_TYPE_ACTION_STATE_FLOAT};
            if (XR_SUCCEEDED(getActionStateFloat(session, &gi, &st)) && st.isActive) out = st.currentState;
        };
        auto readVec2 = [&](XrAction action, const char*, float& x, float& y) {
            x = y = 0.0f;
            if (!action) return;
            XrActionStateGetInfo gi{XR_TYPE_ACTION_STATE_GET_INFO};
            gi.action = action;
            gi.subactionPath = XR_NULL_PATH;
            XrActionStateVector2f st{XR_TYPE_ACTION_STATE_VECTOR2F};
            if (XR_SUCCEEDED(getActionStateVector2f(session, &gi, &st)) && st.isActive) {
                x = st.currentState.x; y = st.currentState.y;
            }
        };
        auto readBool = [&](XrAction action, const char*) -> bool {
            if (!action) return false;
            XrActionStateGetInfo gi{XR_TYPE_ACTION_STATE_GET_INFO};
            gi.action = action;
            gi.subactionPath = XR_NULL_PATH;
            XrActionStateBoolean st{XR_TYPE_ACTION_STATE_BOOLEAN};
            return XR_SUCCEEDED(getActionStateBoolean(session, &gi, &st)) && st.isActive && st.currentState;
        };
        const char* L = "/user/hand/left";
        const char* R = "/user/hand/right";
        float lt = 0, rt = 0, lg = 0, rg = 0, lsx = 0, lsy = 0, rsx = 0, rsy = 0;
        readFloat(leftTrigger, L, lt); readFloat(rightTrigger, R, rt);
        readFloat(leftGrip, L, lg); readFloat(rightGrip, R, rg);
        readVec2(leftStick, L, lsx, lsy);
        readVec2(rightStick, R, rsx, rsy);
        auto normStick = [&](float& x, float& y) {
            const float dead = cfg.stick_deadzone;
            const float sat = std::max(dead + 0.01f, cfg.stick_saturation);
            auto n = [&](float v) {
                const float a = std::fabs(v);
                if (a <= dead) return 0.0f;
                const float t = std::min(1.0f, (a - dead) / (sat - dead));
                return (v < 0 ? -1.0f : 1.0f) * t;
            };
            x = n(x); y = n(y);
        };
        normStick(lsx, lsy); normStick(rsx, rsy);
        auto clamp01 = [](float v) { return std::clamp(v, 0.0f, 1.0f); };
        lt = clamp01(lt); rt = clamp01(rt); lg = clamp01(lg); rg = clamp01(rg);
        const bool lSel = readBool(leftSelect, L);
        const bool rSel = readBool(rightSelect, R);
        if (lSel) lt = std::max(lt, 1.0f);
        if (rSel) rt = std::max(rt, 1.0f);
        VrControllerV1 l{}, r{};
        l.trigger = lt; l.grip = lg; l.stick_x = lsx; l.stick_y = lsy;
        r.trigger = rt; r.grip = rg; r.stick_x = rsx; r.stick_y = rsy;
        auto setBit = [](std::uint32_t& bits, VrButtonBitsV1 bit, bool on) {
            if (on) bits |= static_cast<std::uint32_t>(bit);
        };
        setBit(l.buttons, VrButtonPrimary, readBool(leftPrimary, L));
        setBit(l.buttons, VrButtonSecondary, readBool(leftSecondary, L));
        setBit(l.buttons, VrButtonMenu, readBool(leftMenu, L));
        setBit(l.buttons, VrButtonStickClick, readBool(leftStickClick, L));
        setBit(l.buttons, VrButtonSelect, lSel);
        setBit(r.buttons, VrButtonPrimary, readBool(rightPrimary, R));
        setBit(r.buttons, VrButtonSecondary, readBool(rightSecondary, R));
        setBit(r.buttons, VrButtonMenu, readBool(rightMenu, R));
        setBit(r.buttons, VrButtonStickClick, readBool(rightStickClick, R));
        setBit(r.buttons, VrButtonSelect, rSel);
        const bool activeInput = appState == "running" || appState == "suspended";
        if (!activeInput) { clearRawInput(); return; }
        currentFrame.left = l;
        currentFrame.right = r;
        // Read action-space poses at the same predicted display time.
        auto readPose = [&](XrSpace space, VrPoseV1& out) {
            out = VrPoseV1{};
            if (!space || !locateSpace || !referenceSpace) return;
            XrSpaceLocation loc{XR_TYPE_SPACE_LOCATION};
            if (XR_FAILED(locateSpace(space, referenceSpace, displayTime, &loc))) return;
            const bool valid =
                (loc.locationFlags & (XR_SPACE_LOCATION_POSITION_VALID_BIT | XR_SPACE_LOCATION_ORIENTATION_VALID_BIT)) ==
                (XR_SPACE_LOCATION_POSITION_VALID_BIT | XR_SPACE_LOCATION_ORIENTATION_VALID_BIT);
            const bool tracked =
                (loc.locationFlags & (XR_SPACE_LOCATION_POSITION_TRACKED_BIT | XR_SPACE_LOCATION_ORIENTATION_TRACKED_BIT)) ==
                (XR_SPACE_LOCATION_POSITION_TRACKED_BIT | XR_SPACE_LOCATION_ORIENTATION_TRACKED_BIT);
            out.valid = valid ? 1 : 0;
            out.tracked = tracked ? 1 : 0;
            if (valid) xrPoseToMimita(loc.pose, out);
        };
        readPose(leftAimSpace, currentFrame.left_aim);
        readPose(leftGripSpace, currentFrame.left_grip);
        readPose(rightAimSpace, currentFrame.right_aim);
        readPose(rightGripSpace, currentFrame.right_grip);
        l.tracked = currentFrame.left_aim.valid || currentFrame.left_grip.valid;
        r.tracked = currentFrame.right_aim.valid || currentFrame.right_grip.valid;
        currentFrame.left.tracked = l.tracked;
        currentFrame.right.tracked = r.tracked;
    }

    void beginFrameImpl() {
        if (shutdownDone) return;
        const double now = nowMs();
        handlePendingRequests(now);
        if (!session) return;
        if (frameActive) finishFrameImpl();
        pollEvents();
        if (!session) return;
        updateTimeouts();
        if (!session) return;
        // Before the runtime reports READY and xrBeginSession succeeds there is
        // no frame loop to wait/begin/end yet; desktop keeps running normally.
        if (!sessionBegun && (appState == "starting" || appState == "stopping")) return;

        currentFrame = VrFrameV1{};
        currentFrame.version = 1u;
        currentFrame.structSize = static_cast<std::uint32_t>(sizeof(VrFrameV1));
        currentFrame.app_state = static_cast<std::int32_t>(appStateEnum);
        currentFrame.session_generation = sessionGen;
        currentFrame.focused = xrState == XR_SESSION_STATE_FOCUSED ? 1 : 0;
        currentFrame.visible = (xrState == XR_SESSION_STATE_VISIBLE || xrState == XR_SESSION_STATE_FOCUSED) ? 1 : 0;
        currentFrame.panel_distance_m = cfg.panel_distance_m;
        currentFrame.panel_width_m = cfg.panel_width_m;
        currentFrame.render_scale = cfg.render_scale;
        currentFrame.eye_count = 2;
        std::snprintf(currentFrame.interaction_profile, sizeof(currentFrame.interaction_profile), "%s", interactionProfile.c_str());

        XrFrameWaitInfo wi{XR_TYPE_FRAME_WAIT_INFO};
        XrFrameState fs{XR_TYPE_FRAME_STATE};
        XrResult r = waitFrame(session, &wi, &fs);
        if (XR_FAILED(r)) {
            emitFailed("frame_wait", r, "xrWaitFrame_failed", "desktop");
            requestExitInternal("frame_wait_failed");
            return;
        }
        XrFrameBeginInfo bi{XR_TYPE_FRAME_BEGIN_INFO};
        r = beginFrame(session, &bi);
        if (XR_FAILED(r)) {
            emitFailed("frame_begin", r, "xrBeginFrame_failed", "desktop");
            requestExitInternal("frame_begin_failed");
            return;
        }
        frameActive = true;
        frameBegun = true;
        ++frameGen;
        ++summaryFramesAttempted;
        shouldRender = fs.shouldRender == XR_TRUE;
        currentFrame.frame_index = frameGen;
        currentFrame.predicted_display_time = fs.predictedDisplayTime;
        currentFrame.predicted_display_period = fs.predictedDisplayPeriod;
        currentFrame.should_render = shouldRender ? 1 : 0;
        if (fs.predictedDisplayPeriod > 0) {
            displayPeriodMs = static_cast<double>(fs.predictedDisplayPeriod) / 1e6;
        }
        const bool renderCapable = shouldRender && sessionBegun && !exitRequested &&
            (appState == "running" || appState == "suspended");
        viewsValid = false;
        gameRendered = false;
        gameEyeMask = 0;
        gameEye0WorldDraws = gameEye1WorldDraws = gameUiDraws = 0;
        if (renderCapable) {
            XrViewLocateInfo li{XR_TYPE_VIEW_LOCATE_INFO};
            li.viewConfigurationType = XR_VIEW_CONFIGURATION_TYPE_PRIMARY_STEREO;
            li.displayTime = fs.predictedDisplayTime;
            li.space = referenceSpace;
            viewState = XrViewState{XR_TYPE_VIEW_STATE};
            for (auto& v : views) v = XrView{XR_TYPE_VIEW};
            std::uint32_t viewCount = 0;
            r = locateViews(session, &li, &viewState, 0, &viewCount, nullptr);
            if (XR_SUCCEEDED(r)) {
                viewCount = std::min<std::uint32_t>(viewCount, 2);
                for (std::uint32_t i = 0; i < viewCount; ++i) views[i].type = XR_TYPE_VIEW;
                r = locateViews(session, &li, &viewState, viewCount, &viewCount, views.data());
                if (XR_SUCCEEDED(r) &&
                    (viewState.viewStateFlags & (XR_VIEW_STATE_POSITION_VALID_BIT | XR_VIEW_STATE_ORIENTATION_VALID_BIT)) ==
                    (XR_VIEW_STATE_POSITION_VALID_BIT | XR_VIEW_STATE_ORIENTATION_VALID_BIT) &&
                    viewCount == 2) {
                    viewsValid = true;
                }
            }
        }
        // Action poses and values are sampled every frame for UI/controller
        // responsiveness even when the compositor says not to render.
        if (sessionBegun && !exitRequested) sampleActions(fs.predictedDisplayTime);
        if (renderCapable && viewsValid) {
            // Head pose for stereo anchor / panel transform.
            if (viewSpace && locateSpace && referenceSpace) {
                XrSpaceLocation hl{XR_TYPE_SPACE_LOCATION};
                if (XR_SUCCEEDED(locateSpace(viewSpace, referenceSpace, fs.predictedDisplayTime, &hl)) &&
                    (hl.locationFlags & (XR_SPACE_LOCATION_POSITION_VALID_BIT | XR_SPACE_LOCATION_ORIENTATION_VALID_BIT)) ==
                    (XR_SPACE_LOCATION_POSITION_VALID_BIT | XR_SPACE_LOCATION_ORIENTATION_VALID_BIT)) {
                    xrPoseToMimita(hl.pose, currentFrame.head_pose);
                    currentFrame.head_pose.valid = 1;
                    currentFrame.head_pose.tracked =
                        (hl.locationFlags & (XR_SPACE_LOCATION_POSITION_TRACKED_BIT | XR_SPACE_LOCATION_ORIENTATION_TRACKED_BIT)) ==
                        (XR_SPACE_LOCATION_POSITION_TRACKED_BIT | XR_SPACE_LOCATION_ORIENTATION_TRACKED_BIT) ? 1 : 0;
                    headPose = hl.pose;
                }
            }
            if (!currentFrame.head_pose.valid) {
                xrPoseToMimita(views[0].pose, currentFrame.head_pose);
                currentFrame.head_pose.valid = 1;
                currentFrame.head_pose.tracked = 1;
            }
            for (int eye = 0; eye < 2; ++eye) {
                auto& eyeState = eyes[eye];
                auto& fv = currentFrame.eyes[eye];
                VrPoseV1 pose{};
                xrPoseToMimita(views[eye].pose, pose);
                std::memcpy(fv.position, pose.position, sizeof(fv.position));
                std::memcpy(fv.orientation, pose.orientation, sizeof(fv.orientation));
                fv.fov[0] = views[eye].fov.angleLeft;
                fv.fov[1] = views[eye].fov.angleRight;
                fv.fov[2] = views[eye].fov.angleUp;
                fv.fov[3] = views[eye].fov.angleDown;
                projectionFromFov(views[eye].fov, fv.projection);
                fv.target_fbo = static_cast<std::int32_t>(eyeState.fbo);
                fv.width = eyeState.width;
                fv.height = eyeState.height;
                XrSwapchainImageAcquireInfo acq{XR_TYPE_SWAPCHAIN_IMAGE_ACQUIRE_INFO};
                std::uint32_t imageIndex = 0;
                r = acquireSwapchainImage(eyeState.swapchain, &acq, &imageIndex);
                if (XR_SUCCEEDED(r) && imageIndex < eyeState.images.size()) {
                    XrSwapchainImageWaitInfo waitImg{XR_TYPE_SWAPCHAIN_IMAGE_WAIT_INFO};
                    waitImg.timeout = XR_INFINITE_DURATION;
                    r = waitSwapchainImage(eyeState.swapchain, &waitImg);
                    if (XR_SUCCEEDED(r)) {
                        const GLuint tex = eyeState.images[imageIndex].image;
                        glBindFramebuffer(GL_FRAMEBUFFER, eyeState.fbo);
                        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, tex, 0);
                        const bool fbOk = glCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE;
                        glBindFramebuffer(GL_FRAMEBUFFER, 0);
                        if (fbOk) {
                            eyeState.acquired = true;
                            eyeState.acquiredIndex = imageIndex;
                            fv.target_texture = static_cast<std::int32_t>(tex);
                            fv.valid = 1;
                        } else {
                            XrSwapchainImageReleaseInfo rel{XR_TYPE_SWAPCHAIN_IMAGE_RELEASE_INFO};
                            releaseSwapchainImage(eyeState.swapchain, &rel);
                            fv.valid = 0;
                        }
                    } else {
                        XrSwapchainImageReleaseInfo rel{XR_TYPE_SWAPCHAIN_IMAGE_RELEASE_INFO};
                        releaseSwapchainImage(eyeState.swapchain, &rel);
                        fv.valid = 0;
                    }
                } else {
                    fv.valid = 0;
                }
            }
            if (!(currentFrame.eyes[0].valid && currentFrame.eyes[1].valid)) {
                releaseEyeImages();
                viewsValid = false;
                for (auto& fv : currentFrame.eyes) fv.valid = 0;
            }
        }
        if (!shouldRender) ++summarySkippedShouldRender;
        else if (renderCapable && !viewsValid) ++summarySkippedInvalidViews;

        // Record pose sources for bounded summaries.
        if (currentFrame.head_pose.valid || currentFrame.head_pose.tracked)
            recordPose(0, currentFrame.head_pose);
        if (currentFrame.left_grip.valid || currentFrame.left_grip.tracked)
            recordPose(1, currentFrame.left_grip);
        if (currentFrame.left_aim.valid || currentFrame.left_aim.tracked)
            recordPose(2, currentFrame.left_aim);
        if (currentFrame.right_grip.valid || currentFrame.right_grip.tracked)
            recordPose(3, currentFrame.right_grip);
        if (currentFrame.right_aim.valid || currentFrame.right_aim.tracked)
            recordPose(4, currentFrame.right_aim);
    }

    void finishFrameImpl() {
        if (!frameActive) return;
        const double now = nowMs();
        const bool sessionOk = session != XR_NULL_HANDLE && frameBegun;
        bool submitted = false;
        bool endFailed = false;
        if (sessionOk && shouldRender && viewsValid && gameRendered &&
            (gameEyeMask & 3) == 3 && !exitRequested && appState != "stopping") {
            XrCompositionLayerProjectionView projViews[2]{};
            for (int eye = 0; eye < 2; ++eye) {
                projViews[eye] = XrCompositionLayerProjectionView{XR_TYPE_COMPOSITION_LAYER_PROJECTION_VIEW};
                projViews[eye].pose = views[eye].pose;
                projViews[eye].fov = views[eye].fov;
                projViews[eye].subImage.swapchain = eyes[eye].swapchain;
                projViews[eye].subImage.imageRect.offset = {0, 0};
                projViews[eye].subImage.imageRect.extent = {eyes[eye].width, eyes[eye].height};
                projViews[eye].subImage.imageArrayIndex = 0;
            }
            XrCompositionLayerProjection projection{XR_TYPE_COMPOSITION_LAYER_PROJECTION};
            projection.space = referenceSpace;
            projection.viewCount = 2;
            projection.views = projViews;
            const XrCompositionLayerBaseHeader* layers[1] = {
                reinterpret_cast<const XrCompositionLayerBaseHeader*>(&projection)
            };
            XrFrameEndInfo ei{XR_TYPE_FRAME_END_INFO};
            ei.displayTime = currentFrame.predicted_display_time;
            ei.environmentBlendMode = XR_ENVIRONMENT_BLEND_MODE_OPAQUE;
            ei.layerCount = 1;
            ei.layers = layers;
            const XrResult endResult = endFrame(session, &ei);
            if (XR_SUCCEEDED(endResult)) {
                submitted = true;
            } else {
                endFailed = true;
                ++summaryEndFrameFailures;
                emitFailed("frame_end", endResult, "xrEndFrame_failed", "desktop");
                requestExitInternal("frame_end_failed");
            }
        } else if (sessionOk) {
            XrFrameEndInfo ei{XR_TYPE_FRAME_END_INFO};
            ei.displayTime = currentFrame.predicted_display_time;
            ei.environmentBlendMode = XR_ENVIRONMENT_BLEND_MODE_OPAQUE;
            ei.layerCount = 0;
            ei.layers = nullptr;
            const XrResult endResult = endFrame(session, &ei);
            if (XR_FAILED(endResult)) {
                endFailed = true;
                ++summaryEndFrameFailures;
                emitFailed("frame_end", endResult, "xrEndFrame_failed", "desktop");
                requestExitInternal("frame_end_failed");
            } else if (shouldRender && viewsValid && !gameRendered) {
                ++summarySkippedNoGen;
            }
        }
        releaseEyeImages();
        frameBegun = false;
        frameActive = false;
        if (submitted) {
            ++summaryFramesSubmitted;
            summaryViewsSubmitted += 2;
            summaryViewsValid += 2;
            if (gameEye0WorldDraws > 0 || gameEye1WorldDraws > 0) ++summaryFramesWithWorld;
            if (gameUiDraws > 0) ++summaryFramesWithUi;
            summaryWorldEye0Draws += gameEye0WorldDraws;
            summaryWorldEye1Draws += gameEye1WorldDraws;
            summaryUiDraws += gameUiDraws;
        }
        if (currentFrame.predicted_display_time > 0) {
            if (firstPredictedNs == 0) firstPredictedNs = currentFrame.predicted_display_time;
            if (lastPredictedNs > 0.0) {
                const double interval = (static_cast<double>(currentFrame.predicted_display_time) - lastPredictedNs) / 1e6;
                if (interval > 0.0 && interval < 10000.0) {
                    summaryIntervalsMs.push_back(interval);
                    if (displayPeriodMs > 0.0) {
                        if (interval > displayPeriodMs * cfg.frame_over_budget_factor) ++framesOverBudget;
                        if (interval > displayPeriodMs * cfg.frame_missed_factor) ++missedFrames;
                    }
                }
            }
            lastPredictedNs = static_cast<double>(currentFrame.predicted_display_time);
            lastPredictedWindowNs = currentFrame.predicted_display_time;
        }
        lastFrameTimeMs = now;
        if (lastSummaryMs == 0.0) lastSummaryMs = now;
        if (now - lastSummaryMs >= static_cast<double>(cfg.sample_summary_interval_ms) ||
            appState == "stopping" || appState == "desktop") {
            emitSummary(now);
        }
        (void)endFailed;
    }

    void onGlReady() {
        if (glReady) return;
        glReady = true;
        if (launched) return;
        launched = true;
        cfg = loadConfig();
        launchPreference = readPreferenceFile();
        if (launchPreference.empty()) launchPreference = cfg.launch_preference;
        launchStartMs = processElapsedMs();
        if (launchPreference == "desktop") {
            emitLaunchResolved("desktop", "desktop", "desktop_preference");
            return;
        }
        if (probeAndInitialize()) {
            if (createSessionResources()) {
                pendingStartReason = "launch_auto";
                autoLaunchPending = true;
                emitChanged("starting", "launch_auto");
            } else {
                emitLaunchResolved("auto", "desktop", "session_failed");
            }
        } else {
            std::string reason = "runtime_unavailable";
            if (lastReason == "hmd_unavailable" || lastReason == "loader_missing" ||
                lastReason == "graphics_unsupported" || lastReason == "runtime_unavailable" ||
                lastReason == "system_unavailable") {
                reason = lastReason;
            } else if (lastFailureStage == "graphics_requirements" ||
                       lastFailureStage == "extension_check") {
                reason = "graphics_unsupported";
            } else if (lastFailureStage == "loader_load") {
                reason = "loader_missing";
            }
            emitLaunchResolved("auto", "desktop", reason);
        }
    }

    void tickLegacy() {
        if (!session) return;
        beginFrameImpl();
        finishFrameImpl();
    }

    void shutdown() {
        if (shutdownDone) return;
        shutdownDone = true;
        if (session) {
            if (frameActive) finishFrameImpl();
            requestExitInternal("shutdown");
            // Poll once to process the runtime's IDLE transition; if it is
            // still alive, release resident resources deterministically.
            pollEvents();
            if (session) {
                emitChanged("desktop", "shutdown");
                releaseSessionResources();
            }
        }
        if (loader) { FreeLibrary(loader); loader = nullptr; }
    }
};

OpenXrRuntime::OpenXrRuntime() : mImpl(new Impl()) {}
OpenXrRuntime::~OpenXrRuntime() { delete mImpl; }

OpenXrRuntime& OpenXrRuntime::instance() {
    static OpenXrRuntime runtime;
    return runtime;
}

void OpenXrRuntime::onGlReady() { mImpl->onGlReady(); }
void OpenXrRuntime::beginFrame() { mImpl->beginFrameImpl(); }
void OpenXrRuntime::finishFrame() { mImpl->finishFrameImpl(); }
void OpenXrRuntime::tickFrame() { mImpl->tickLegacy(); }

void OpenXrRuntime::shutdown() { mImpl->shutdown(); }

std::int32_t OpenXrRuntime::requestEnter() {
    if (!mImpl->glReady) return -1;
    mImpl->pendingEnter.store(true);
    return 0;
}

std::int32_t OpenXrRuntime::requestExit() {
    mImpl->pendingExit.store(true);
    return 0;
}

bool OpenXrRuntime::isRunning() const {
    return mImpl && mImpl->session != XR_NULL_HANDLE && mImpl->appState != "desktop";
}

std::string OpenXrRuntime::statusText() const {
    if (!mImpl) return "vr unavailable";
    std::ostringstream out;
    out << "state=" << mImpl->appState
        << " session=" << (mImpl->session ? "yes" : "no")
        << " xr_state=" << xrStateName(mImpl->xrState)
        << " focused=" << ((mImpl->xrState == XR_SESSION_STATE_FOCUSED) ? "yes" : "no")
        << " runtime=" << (mImpl->runtimeName.empty() ? "none" : mImpl->runtimeName)
        << " runtime_version=" << (mImpl->runtimeVersion.empty() ? "unknown" : mImpl->runtimeVersion)
        << " system=" << (mImpl->systemName.empty() ? "none" : mImpl->systemName)
        << " binding=" << mImpl->graphicsBinding
        << " profile=" << mImpl->interactionProfile
        << " preference=" << readPreferenceFile()
        << " frames=" << mImpl->frameGen
        << " submitted=" << mImpl->summaryFramesSubmitted
        << " gpu=" << (mImpl->glRenderer.empty() ? "unknown" : mImpl->glRenderer)
        << " last_failure=" << (mImpl->lastFailureStage.empty() ? "none"
            : (mImpl->lastFailureStage + ":" + mImpl->lastReason));
    return out.str();
}

std::string OpenXrRuntime::preference() const { return readPreferenceFile(); }
bool OpenXrRuntime::setPreference(const std::string& value) {
    if (value != "auto" && value != "desktop") return false;
    return writePreferenceFile(value);
}
bool OpenXrRuntime::currentFrameSnapshot(VrFrameV1* out) const {
    if (!mImpl || !out) return false;
    if (!mImpl->frameActive || mImpl->appState == "desktop" || mImpl->appState == "stopping") {
        return false;
    }
    *out = mImpl->currentFrame;
    return true;
}
void OpenXrRuntime::reportRendered(std::int32_t eyeMask, std::int32_t eye0WorldDraws,
                                   std::int32_t eye1WorldDraws, std::int32_t uiDraws) {
    if (!mImpl || !mImpl->frameActive) return;
    mImpl->gameRendered = true;
    mImpl->gameEyeMask = eyeMask;
    mImpl->gameEye0WorldDraws = std::max(0, eye0WorldDraws);
    mImpl->gameEye1WorldDraws = std::max(0, eye1WorldDraws);
    mImpl->gameUiDraws = std::max(0, uiDraws);
}
void OpenXrRuntime::requestRecenter() {
    if (mImpl) mImpl->pendingRecenter.store(true);
}
void OpenXrRuntime::clearInputRequest() {
    if (mImpl) mImpl->pendingClearInput.store(true);
}

}  // namespace mimita::host::vr

// Host ABI thunks (plain C signatures declared in vr-capability.h).
namespace mimita::host {
namespace {
std::int32_t vrIsRunningThunk(void*) { return vr::OpenXrRuntime::instance().isRunning() ? 1 : 0; }
std::int32_t vrRequestEnterThunk(void*) { return vr::OpenXrRuntime::instance().requestEnter(); }
std::int32_t vrRequestExitThunk(void*) { return vr::OpenXrRuntime::instance().requestExit(); }
std::int32_t vrStatusTextThunk(void*, char* out, std::int32_t capacity) {
    if (!out || capacity <= 0) return -1;
    const std::string s = vr::OpenXrRuntime::instance().statusText();
    const std::int32_t n = static_cast<std::int32_t>(std::min<size_t>(s.size(), static_cast<size_t>(capacity - 1)));
    std::memcpy(out, s.data(), static_cast<size_t>(n));
    out[n] = '\0';
    return n;
}
std::int32_t vrGetPreferenceThunk(void*, char* out, std::int32_t capacity) {
    if (!out || capacity <= 0) return -1;
    const std::string s = vr::OpenXrRuntime::instance().preference();
    const std::int32_t n = static_cast<std::int32_t>(std::min<size_t>(s.size(), static_cast<size_t>(capacity - 1)));
    std::memcpy(out, s.data(), static_cast<size_t>(n));
    out[n] = '\0';
    return n;
}
std::int32_t vrSetPreferenceThunk(void*, const char* value) {
    return (value && vr::OpenXrRuntime::instance().setPreference(value)) ? 1 : 0;
}
std::int32_t vrGetFrameThunk(void*, VrFrameV1* out) {
    if (!out) return 0;
    return vr::OpenXrRuntime::instance().currentFrameSnapshot(out) ? 1 : 0;
}
void vrReportRenderedThunk(void*, std::int32_t eyeMask, std::int32_t eye0WorldDraws,
                          std::int32_t eye1WorldDraws, std::int32_t uiDraws) {
    vr::OpenXrRuntime::instance().reportRendered(eyeMask, eye0WorldDraws,
                                                 eye1WorldDraws, uiDraws);
}
void vrRequestRecenterThunk(void*) { vr::OpenXrRuntime::instance().requestRecenter(); }
void vrClearInputThunk(void*) { vr::OpenXrRuntime::instance().clearInputRequest(); }
}  // namespace

const VrCapabilityV2* vrCapability() {
    static VrCapabilityV2 cap{
        kVrCapabilityVersion,
        static_cast<std::uint32_t>(sizeof(VrCapabilityV2)),
        &vrIsRunningThunk,
        &vrRequestEnterThunk,
        &vrRequestExitThunk,
        &vrStatusTextThunk,
        &vrGetPreferenceThunk,
        &vrSetPreferenceThunk,
        &vrGetFrameThunk,
        &vrReportRenderedThunk,
        &vrRequestRecenterThunk,
        &vrClearInputThunk,
    };
    return &cap;
}

}  // namespace mimita::host
