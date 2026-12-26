// 2026-11-12
// Purpose: versioned C ABI between the resident host (currently mimita.exe) and
// one replaceable whole-game game.dll generation.
//
// Rules:
// - Plain data, fixed-width values, and stable handles only.
// - No STL containers, exceptions, RTTI-dependent objects, allocator-owned
//   objects, or pointers into short-lived game-DLL memory cross this boundary.
// - The host owns persistent state; the game generation owns behavior.
// - Every structure starts with a version and a byte size so a mismatch is a
//   clean rejection, never an out-of-bounds read.
//
// This header declares the boundary only. It is not wired into the EXE yet.

#pragma once

#include <cstddef>
#include <cstdint>

#include "host/abi/effects-capability.h"

namespace mimita::host {

inline constexpr std::uint32_t kGameHostAbiVersion = 2u;
inline constexpr std::uint32_t kHostServicesVersion = 2u;
inline constexpr std::uint32_t kGameModuleVersion = 1u;

// Capability ids returned by HostServicesV1::get_capability.
enum class HostCapabilityId : std::uint32_t {
    Log = 1,
    Transport = 2,
    Modules = 3,
    Audio = 4,
    Effects = 5,
    Entity = 6,
    Render = 7,
    Jobs = 8,
    Callbacks = 9,
    Resources = 10,
    Gamemode = 11,
    Persistence = 12,
    Globals = 13,
    RenderDevice = 14,
    Diagnostics = 15,
    Ice = 16,
    TransportSession = 17,
    AuthoredRebuild = 18,
    Files = 19,
    Socket = 20,
    GlResource = 21,
    World = 22,
    SessionIdentity = 23,
    SessionEvents = 24,
    State = 25,
    EntityDomain = 26,
    Window = 27,
    EditorServices = 28,
    Vr = 30,
};

// Stable entity identity. The low bits are generation-specific; the host owns
// the mapping from handle to live record and revalidates it on every access.
using EntityHandle = std::uint64_t;
inline constexpr EntityHandle kInvalidEntity = 0u;

inline constexpr std::uint32_t kCodeHashHexLength = 65u;  // 64 hex chars + NUL
inline constexpr std::uint32_t kModuleNameLength = 64u;

enum class HostResult : std::int32_t {
    Ok = 0,
    Busy = 1,
    InvalidArgument = 2,
    Unsupported = 3,
    NotFound = 4,
    MigrationFailed = 5,
    QuiesceFailed = 6,
    InternalError = 7,
};

enum class QuiesceMode : std::int32_t {
    Swap = 0,      // generation may continue in a new module
    Shutdown = 1,  // process or module is stopping
};

// A bounded, generation-neutral view of one entity record. The host fills this
// from its resident store; the game generation reads it and requests changes by
// writing back through the same structure. Fields are intentionally small and
// additive: new fields are appended and the structSize is bumped.
struct EntitySnapshotV1 {
    std::uint32_t structSize;
    std::uint32_t schemaVersion;
    EntityHandle handle;
    std::int32_t kind;
    std::int32_t team;
    float position[3];
    float velocity[3];
    float health;
    float radius;
    std::uint64_t flags;
    std::uint32_t playerFlags;
    std::uint32_t maxHealth;
    char displayName[64];
    float yaw;
    std::uint32_t onGround;
    std::uint32_t transformEpoch;
    std::uint32_t accountId;
    std::uint32_t pingMs;
    float difficulty;

    // Session identity/continuity fields. Fixed-width buffers; never a
    // std::string or game-owned pointer.
    char avatarName[32];
    char joinToken[64];
    char reconnectToken[64];
    char previousReconnectToken[64];
    std::uint64_t previousReconnectTokenValidUntilMs;
    std::uint32_t spawnGeneration;
    std::int32_t kills;
    std::int32_t deaths;
    std::uint32_t reliableEventSessionId;
    std::uint32_t joinTokenValidated;
    std::uint32_t spawned;
    std::uint64_t lastHeardMs;

    // Chat v2 rate/retry state.
    float chatTokens;
    std::uint64_t chatLastUpdateTick;
    std::uint32_t lastChatRequestId;
    std::uint32_t hasCachedChatEvent;
    std::uint32_t cachedChatEventId;
    std::uint32_t cachedChatRequestId;
    std::uint64_t cachedChatMessageId;
    std::uint64_t cachedChatServerTick;
    std::int64_t cachedChatUtcMs;
    std::uint32_t cachedChatSenderAccountId;
    char cachedChatText[256];
    char cachedChatSenderName[32];

    // VIP/account state.
    std::int32_t vipAccountId;
    char accountRole[32];
    std::uint8_t vipTier;
    std::uint8_t vipStyleKind;
    std::uint8_t vipColorR;
    std::uint8_t vipColorG;
    std::uint8_t vipColorB;
    std::uint8_t vipFlags;
    std::uint32_t vipStyleEpoch;
    std::uint8_t vipDetailStyleKind;
    std::uint8_t vipDetailAnimation;
    std::uint8_t vipDetailDirection;
    float vipRainbowSpeed;
    float vipSolidColor[4];
    std::uint32_t vipColorCount;
    float vipColors[32][4];
    char progressionTicket[256];

    // Godball relay state.
    float godballX;
    float godballY;
    float godballZ;
    float godballVx;
    float godballVy;
    float godballVz;
    std::uint32_t godballActive;
};

// Resident services the game generation may call. Functions are synchronous and
// must be safe to call from the owning simulation thread. A generation that
// needs a different thread must submit through the host job facility.
struct HostServicesV1 {
    std::uint32_t version;
    std::uint32_t structSize;
    void* hostUserData;

    void (*log)(void* hostUserData, std::int32_t level, const char* message);

    // Read/write one entity snapshot. Returns NotFound for a stale handle.
    HostResult (*entity_read)(void* hostUserData, EntityHandle handle,
                              EntitySnapshotV1* out);
    HostResult (*entity_write)(void* hostUserData, EntityHandle handle,
                               const EntitySnapshotV1* in);

    // Authoritative fixed tick and wall clock, owned by the host.
    std::uint64_t (*tick)(void* hostUserData);
    double (*time_seconds)(void* hostUserData);

    // Generation-scoped scratch allocation owned by the host. The host frees
    // every block tagged with the generation at unload, even if the generation
    // forgot to release it. Alignment must be a power of two.
    void* (*reserve)(void* hostUserData, std::size_t bytes, std::size_t alignment,
                     const char* tag);
    void (*release)(void* hostUserData, void* pointer, const char* tag);

    // One generic lookup for broad versioned capability families. Returns a
    // pointer to a plain-data struct with version/structSize, or null.
    using GetCapabilityFn = void* (*)(void* hostUserData, std::uint32_t capability,
                                      std::uint32_t version);
    GetCapabilityFn get_capability;
};

inline constexpr std::uint32_t kEventGameInput = 723u;

enum class GameInputKind : std::uint32_t {
    Key = 1,
    Char = 2,
    Scroll = 3,
    Drop = 4,
    Cursor = 5,
    MouseButton = 6,
};

struct GameInputEventV1 {
    std::uint32_t version;
    std::uint32_t structSize;
    GameInputKind kind;
    std::int32_t key;
    std::int32_t scancode;
    std::int32_t action;
    std::int32_t mods;
    std::uint32_t codepoint;
    double scrollX;
    double scrollY;
    std::uint32_t pathCount;
    char paths[8][260];
    double cursorX;
    double cursorY;
};

struct GameStartupV1 {
    std::uint32_t version;
    std::uint32_t structSize;
    std::int32_t width;
    std::int32_t height;
    const char* title;
    char sessionToken[256];
    std::uint32_t unlockCursor = 0;
};

// Bootstrap -> DLL handoff for launcher auto-join. The resident EXE owns the
// launch options; the DLL owns the GUI/connect state that consumes them.
inline constexpr std::uint32_t kEventStartupConnect = 724u;
inline constexpr std::uint32_t kEventAgentCommand = 725u;
inline constexpr std::uint32_t kEventMapEditorHost = 726u;
inline constexpr std::uint32_t kMapEditorHostVersion = 1u;

enum class MapEditorHostOp : std::uint32_t {
    GetPrimarySelection = 1,
    ApplyPrimaryPosition = 2,
    Notify = 3,
    SelectObject = 4,
    SelectKind = 5,
    SelectAll = 6,
    ClearSelection = 7,
    CopySelection = 8,
    PasteClipboard = 9,
    CutSelection = 10,
    DuplicateSelection = 11,
    DeleteSelection = 12,
    Undo = 13,
    Redo = 14,
    Save = 15,
    Reload = 16,
    Autosave = 17,
    RebuildCollision = 18,
    SetFreezeWorld = 19,
    FocusSelection = 20,
    Nudge = 21,
    SetPosition = 22,
    SetRotation = 23,
    SetScale = 24,
    SetSize = 25,
    SetBombSiteRadius = 26,
    RenameSelection = 27,
    GetSelectionCount = 28,
    GetSelectionItem = 29,
    SetSelection = 30,
    GetWorldObjectCount = 31,
    GetWorldObjectInfo = 32,
    GetMapBounds = 33,
    CreateChunk = 34,
    CreateChunkPart = 35,
    CreateConnector = 36,
    PreviewConnections = 37,
};

struct MapEditorHostCallV1 {
    std::uint32_t version = kMapEditorHostVersion;
    std::uint32_t structSize = sizeof(MapEditorHostCallV1);
    MapEditorHostOp op = MapEditorHostOp::GetPrimarySelection;
    std::int32_t result = 0;
    std::uint32_t u0 = 0;
    std::uint32_t u1 = 0;
    std::uint32_t u2 = 0;
    float f0 = 0.0f;
    float f1 = 0.0f;
    float f2 = 0.0f;
    void* ptr0 = nullptr;
    void* ptr1 = nullptr;
    void* ptr2 = nullptr;
    char s0[256] = {};
    char s1[256] = {};
    char s2[256] = {};
    char s3[256] = {};
    std::uint64_t value = 0;
};

inline constexpr std::uint32_t kEventEffectsHost = 727u;
inline constexpr std::uint32_t kEffectsHostVersion = 1u;

struct EffectsHostCallV1 {
    std::uint32_t version = kEffectsHostVersion;
    std::uint32_t structSize = sizeof(EffectsHostCallV1);
    EffectsOp op = EffectsOp::Spawn;
    const void* input = nullptr;
    std::uint32_t inputSize = 0;
    void* output = nullptr;
    std::uint32_t outputSize = 0;
};

struct AgentCommandV1 {
    std::uint32_t version = 1;
    std::uint32_t structSize = sizeof(AgentCommandV1);
    char command[512] = {};
    char requestId[128] = {};
    char scenarioId[128] = {};
    std::uint32_t stepIndex = 0;
    std::uint32_t stepCount = 0;
    std::uint64_t notBeforeMs = 0;
};
inline constexpr std::uint32_t kStartupConnectVersion = 1u;

struct StartupConnectV1 {
    std::uint32_t version = kStartupConnectVersion;
    std::uint32_t structSize = sizeof(StartupConnectV1);
    std::uint32_t shouldConnect = 0;
    std::uint32_t passwordProtected = 0;
    char directAddress[256] = {};
    char roomCode[64] = {};
    char playerName[64] = {};
    char mapName[64] = {};
    char password[128] = {};
    char serverName[96] = {};
    std::uint32_t startupCommandCount = 0;
    char startupCommands[4][192] = {};
};

// The single export every game.dll generation must return. Validated before any
// function pointer is used:
//   name matches, abiVersion == kGameHostAbiVersion, structSize == sizeof.
struct GameModuleV1 {
    std::uint32_t abiVersion;
    std::uint32_t structSize;
    std::uint32_t version;       // candidate implementation version
    std::uint32_t stateSchema;
    std::uint64_t generation;
    char codeHash[kCodeHashHexLength];  // SHA-256 of the source revision
    char name[kModuleNameLength];       // "game"

    // Must finish before the generation is dispatched to.
    HostResult (*initialize)(const HostServicesV1* services);

    // Must stop accepting new work and report BUSY while any call, callback, or
    // job can still re-enter this generation. The host refuses to unload on
    // anything other than Ok.
    HostResult (*quiesce)(QuiesceMode mode);

    // Release generation-owned resources that must be freed with the correct
    // context current. Called after quiesce returns Ok and before unload.
    HostResult (*shutdown)();

    HostResult (*tick)(double deltaSeconds);
    HostResult (*render)(void* renderContext);

    // Event payloads are plain, size-checked structures. The pointer is mutable
    // so an in/out request can carry the result back without a second call.
    HostResult (*on_event)(std::uint32_t eventId, void* payload,
                           std::size_t payloadSize, std::int32_t* handled);

    // State handoff is optional for the first code-only proof. export_state
    // returns the required byte count; if capacity is too small no bytes are
    // written. import_state must leave the previous state intact on failure.
    std::uint32_t (*export_state)(void* buffer, std::uint32_t capacity);
    HostResult (*import_state)(const void* buffer, std::uint32_t size);

    // Nonzero only when tick+render implement the real whole-game frame. The
    // host may take ownership of the legacy frame loop only when this is set.
    std::uint32_t frameCapable;
    HostResult (*bootstrap)(const GameStartupV1* startup);
    std::int32_t (*should_close)();
};

using GetGameModuleFn = const GameModuleV1* (*)(std::uint32_t abiVersion);

inline constexpr const char* kGetGameModuleSymbol = "GetMimitaGameModuleV1";

// Optional bounded replay-export entry for the resident export subprocess.
inline constexpr std::uint32_t kGameExportAbiVersion = 1;
inline constexpr char kGetGameExportSymbol[] = "GetMimitaGameExportV1";

struct GameExportV1 {
    std::uint32_t abiVersion = kGameExportAbiVersion;
    std::uint32_t structSize = sizeof(GameExportV1);
    int (*run_export)(const char* clipPath, const char* outputPath,
                      int width, int height, int visible, int verbose) = nullptr;
};

using GetGameExportFn = const GameExportV1* (*)(std::uint32_t abiVersion);

// Optional game-owned queries used by the resident ModuleHost bridge.
inline constexpr std::uint32_t kGameModuleHostQueryAbiVersion = 1;
inline constexpr char kGetGameModuleHostQuerySymbol[] =
    "GetMimitaGameModuleHostQueryV1";

struct GameModuleHostQueryV1 {
    std::uint32_t abiVersion = kGameModuleHostQueryAbiVersion;
    std::uint32_t structSize = sizeof(GameModuleHostQueryV1);
    std::uint64_t (*map_revision)() = nullptr;
    const void* (*map_objective_config)() = nullptr;
    int (*profile_footprint)(float outFootprint[3]) = nullptr;
    int (*npc_line_of_sight_blocked)(const float from[3],
                                     const float to[3]) = nullptr;
    int (*npc_raycast_blocked)(const float from[3],
                               const float direction[3], float maxDistance,
                               float* outDistance) = nullptr;
    void (*set_npc_world)(const void* world) = nullptr;
};

using GetGameModuleHostQueryFn =
    const GameModuleHostQueryV1* (*)(std::uint32_t abiVersion);

inline bool is_valid_host_result(HostResult result) {
    const auto value = static_cast<std::int32_t>(result);
    return value >= static_cast<std::int32_t>(HostResult::Ok) &&
           value <= static_cast<std::int32_t>(HostResult::InternalError);
}

}  // namespace mimita::host
