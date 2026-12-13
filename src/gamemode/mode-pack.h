// Generic JSON-defined gamemode runtime - community mode-pack manifest.
//
// A mode pack is pure data: identity, capabilities, disasters, and the
// references (maps/weapons/actors/assets/HUD/audio) the runtime needs. Adding
// a new mode or disaster is adding a validated manifest, never a new
// mode-name branch in server code.
//
// This file does NOT load files, execute behavior, or own match state.
// The loader lives in mode-pack-registry.{h,cpp}.

#pragma once

#include <string>
#include <vector>

namespace MimitaGamemode {

// One compiled primitive a disaster may request. This is the catalog wrapper
// only; execution and parameter interpretation belong to the primitive runtime.
struct DisasterPrimitive
{
    std::string type;
    int count = 1;
    float startSeconds = 0.0f;
    float intervalSeconds = 0.0f;
    float durationSeconds = 0.0f;
    std::string region;
    std::string cleanup;
};

// Declared caps for one disaster. The loader rejects entries over the caps so
// content can never stall or overload a round.
struct DisasterBudget
{
    int maxPrimitives = 0;
    int maxPhysicalBodies = 0;
    int maxNpcs = 0;
    int maxParticles = 0;
};

// One disaster a mode can run. `durationSeconds` bounds the disaster; the mode's
// generic win condition decides what happens at the end. `weaponPool` is
// optional: a survival disaster may declare no weapons at all.
struct DisasterDefinition
{
    std::string id;
    std::string name;
    std::string description;
    float durationSeconds = 0.0f;
    std::vector<std::string> weaponPool;
    std::string winPolicy;  // legacy; the mode win condition is authoritative
    std::vector<DisasterPrimitive> primitives;
    std::vector<std::string> tags;
    DisasterBudget budget;
    int rewardSurvivePoints = 100;
    // True when the definition came from a project Luau file rather than a
    // mode-pack JSON or a config/disasters package. The registry uses this to
    // replace only script-owned entries on a live registry change.
    bool fromScript = false;
};

struct ModePack
{
    int schemaVersion = 0;
    std::string id;
    std::string name;
    std::string description;
    // Bridge to config/gamemodes/<gamemode_id>.json (the shared lifecycle
    // values). Empty means the pack id is the gamemode id.
    std::string gamemodeId;
    bool enabled = true;

    int intermissionSeconds = 0;
    int countdownSeconds = 0;
    int resultsSeconds = 0;

    // Presentation references resolved by the client HUD/audio owners.
    std::string hudLayoutId;
    std::string bannerAudio;

    // Stable capability ids (see capability-registry.h).
    std::vector<std::string> capabilities;
    // Optional folder catalog under config/disasters/<catalog-id>/.
    std::string disasterCatalog;
    std::vector<DisasterDefinition> disasters;

    // Declared references. The loader only requires that they are well-formed;
    // the runtime resolves them lazily so a missing map does not fail a load.
    std::vector<std::string> referencedMaps;
    std::vector<std::string> referencedWeapons;
    std::vector<std::string> referencedActors;
    std::vector<std::string> referencedAssets;
};

} // namespace MimitaGamemode
