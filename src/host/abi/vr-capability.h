// Resident PC VR capability (OpenXR presentation/session/input owner).
// Self-contained C ABI: plain values and bounded buffers only. No OpenXR
// handles or game-owned pointers cross this boundary.
#pragma once
#include <cstdint>

namespace mimita::host {

inline constexpr std::uint32_t kVrCapabilityVersion = 2u;

enum class VrAppStateV1 : std::int32_t {
    Desktop = 0,
    Starting = 1,
    Running = 2,
    Suspended = 3,
    Stopping = 4,
};

struct VrPoseV1 {
    std::int32_t valid = 0;
    std::int32_t tracked = 0;
    float position[3] = {0.0f, 0.0f, 0.0f};  // metres, MiMITA local axes (X right, Y forward, Z up)
    float orientation[4] = {0.0f, 0.0f, 0.0f, 1.0f};  // xyzw
};

struct VrControllerV1 {
    float trigger = 0.0f;
    float grip = 0.0f;
    float stick_x = 0.0f;
    float stick_y = 0.0f;
    std::uint32_t buttons = 0;
    std::int32_t tracked = 0;
};

enum VrButtonBitsV1 : std::uint32_t {
    VrButtonPrimary = 1u << 0,
    VrButtonSecondary = 1u << 1,
    VrButtonMenu = 1u << 2,
    VrButtonStickClick = 1u << 3,
    VrButtonSelect = 1u << 4,
};

struct VrEyeViewV1 {
    std::int32_t valid = 0;
    float position[3] = {0.0f, 0.0f, 0.0f};
    float orientation[4] = {0.0f, 0.0f, 0.0f, 1.0f};
    float fov[4] = {0.0f, 0.0f, 0.0f, 0.0f};  // angleLeft, angleRight, angleUp, angleDown (radians)
    float projection[16] = {};  // column-major OpenGL projection
    std::int32_t target_fbo = 0;
    std::int32_t target_texture = 0;
    std::int32_t width = 0;
    std::int32_t height = 0;
};

struct VrFrameV1 {
    std::uint32_t version = 1u;
    std::uint32_t structSize = 0u;
    std::uint64_t frame_index = 0;
    std::int64_t predicted_display_time = 0;
    std::int64_t predicted_display_period = 0;
    std::int32_t should_render = 0;
    std::int32_t app_state = 0;
    std::int32_t focused = 0;
    std::int32_t visible = 0;
    std::int32_t session_generation = 0;
    std::int32_t eye_count = 2;
    VrEyeViewV1 eyes[2];
    VrPoseV1 head_pose;
    VrPoseV1 left_aim;
    VrPoseV1 left_grip;
    VrPoseV1 right_aim;
    VrPoseV1 right_grip;
    VrControllerV1 left;
    VrControllerV1 right;
    char interaction_profile[64] = {};
    float panel_distance_m = 1.8f;
    float panel_width_m = 2.0f;
    float render_scale = 1.0f;
    std::int32_t ui_panel_ready = 0;
};

struct VrCapabilityV2 {
    std::uint32_t version;
    std::uint32_t structSize;

    // Session control. Requests are queued for the resident GL thread.
    std::int32_t (*is_running)(void* hostUserData);
    std::int32_t (*request_enter)(void* hostUserData);
    std::int32_t (*request_exit)(void* hostUserData);
    std::int32_t (*status_text)(void* hostUserData, char* out,
                                std::int32_t capacity);
    std::int32_t (*get_preference)(void* hostUserData, char* out,
                                   std::int32_t capacity);
    std::int32_t (*set_preference)(void* hostUserData, const char* value);

    // Current XR frame snapshot. Returns 1 when a frame snapshot is available
    // for this host frame, 0 otherwise. The snapshot is only read during the
    // active game render/input phase on the GL thread.
    std::int32_t (*get_frame)(void* hostUserData, VrFrameV1* out);
    // Game presentation reports which eyes rendered and how many world/UI
    // draw passes completed. Only a complete report permits a projection layer.
    void (*report_rendered)(void* hostUserData, std::int32_t eye_mask,
                            std::int32_t eye0_world_draws,
                            std::int32_t eye1_world_draws,
                            std::int32_t ui_draws);
    void (*request_recenter)(void* hostUserData);
    void (*clear_input_request)(void* hostUserData);
};

// Backward-compatible name used by host thunks during the v2 transition.
using VrCapabilityV1 = VrCapabilityV2;

}  // namespace mimita::host
