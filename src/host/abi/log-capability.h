// 2026-11-12
// Purpose: bounded logging capability for one game.dll generation.
//
// The host owns the canonical StructuredLogger and events.jsonl sink. The game
// generation sends plain values and a bounded UTF-8 JSON fields string; it does
// not link the resident logger implementation or write a second journal file.

#pragma once

#include <cstdint>

namespace mimita::host {

inline constexpr std::uint32_t kLogCapabilityVersion = 1u;
inline constexpr std::uint32_t kMaxLogPayloadBytes = 16u * 1024u;

enum class LogCategory : std::int32_t {
    General = 0,
    Glb,
    Replay,
    Camera,
    Audio,
    Physics,
    Performance,
    Collision,
    NpcCombat,
    NpcMovement,
    Ragdoll,
    Weapons,
    Animation,
    Gui,
    Avatar,
    Network,
    World,
    Duel,
    Auth,
    Chat,
    Vip,
    Rendering,
    GlbModels,
    Executable,
    GrenadeLauncher,
    Healthbar,
    Skybox,
    ChatLayout,
    Count,
};

enum class LogLevel : std::int32_t {
    Off = 0,
    Errors,
    Important,
    Verbose,
    Trace,
};

struct LogCapabilityV1 {
    std::uint32_t version;
    std::uint32_t structSize;

    // Free-form text at a category/level.
    void (*text)(void* hostUserData, std::int32_t category, std::int32_t level,
                 const char* message);

    // One structured events.jsonl record. fieldsJson is a bounded UTF-8 JSON
    // object string; source fields may be null/zero.
    void (*event)(void* hostUserData, std::int32_t category, std::int32_t level,
                  const char* eventName, const char* correlationId,
                  const char* reason, std::uint32_t tick, const char* fieldsJson,
                  const char* sourceFile, std::int32_t sourceLine,
                  const char* functionName);

    // Host-side category/level filter.
    std::int32_t (*should_log)(void* hostUserData, std::int32_t category,
                               std::int32_t level);
};

// Optional journal rotation policy. The host samples `segment_bytes` once when
// a generation registers, copies `revision`, and never keeps the policy pointer
// or calls generation code from the resident write path. This is what makes the
// rotation policy hot while the file sink stays resident and crash-safe.
inline constexpr std::uint32_t kLogRotationPolicyCapabilityId = 29u;
inline constexpr std::uint32_t kLogRotationPolicyVersion = 1u;
inline constexpr std::uint64_t kMinLogSegmentBytes = 64u * 1024u;

struct LogRotationPolicyV1 {
    std::uint32_t version;
    std::uint32_t structSize;
    std::uint64_t generation;  // informational; the host stamps its own
    void* user;

    // Desired per-segment journal cap in bytes. 0 keeps the configured value.
    // Called once during generation registration; must be pure and bounded.
    std::uint64_t (*segment_bytes)(void* user);

    // Short stable label (for example "journal-policy-v2"); may be null.
    const char* (*revision)(void* user);
};

struct LogRotationPolicyCapabilityV1 {
    std::uint32_t version;
    std::uint32_t structSize;

    // Copies the sampled value and revision into the resident pending state.
    // The pointer is not retained and is not called again.
    void (*register_policy)(void* hostUserData,
                            const LogRotationPolicyV1* policy);
};

}  // namespace mimita::host
