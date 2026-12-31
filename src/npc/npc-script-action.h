// 2026-12-28
/* purpose
 * Validates and normalizes scripted NPC tool actions into the same held /
 * pressed / released edge shape used by scripted player actions, so NPCs and
 * players share the tool/combat owners without a separate damage path.
 * Does NOT simulate tools, projectiles or damage; callers forward the
 * normalized record to the shared tool runtime.
 */
#pragma once

#include <cstdint>
#include <string>
#include <unordered_map>

namespace MimitaNpc {

struct ScriptActionInput
{
    std::string toolId = "beam";
    bool fireHeld = false;
    bool scopeHeld = false;
    bool interactHeld = false;
    bool grappleHeld = false;
    bool grapplePressed = false;
    bool grappleReleased = false;
    bool cancel = false;
    // Optional explicit edges; when absent the helper derives them from the
    // previous normalized state for the same actor.
    bool hasFirePressed = false;
    bool firePressed = false;
    bool hasFireReleased = false;
    bool fireReleased = false;
    bool hasScopePressed = false;
    bool scopePressed = false;
    bool hasScopeReleased = false;
    bool scopeReleased = false;
};

struct ScriptActionOutput
{
    std::string toolId;
    std::string action = "none";
    bool fireHeld = false;
    bool firePressed = false;
    bool fireReleased = false;
    bool scopeHeld = false;
    bool scopePressed = false;
    bool scopeReleased = false;
    bool interactHeld = false;
    bool grappleHeld = false;
    bool grapplePressed = false;
    bool grappleReleased = false;
    bool cancel = false;
    std::uint32_t tick = 0;
    std::uint64_t actionId = 0;
    bool accepted = false;
    std::string reason;
};

bool validateScriptAction(const ScriptActionInput& input,
                          std::string* error = nullptr);

class ScriptActionSystem
{
public:
    bool normalize(std::uint32_t actorId, std::uint32_t tick,
                   const ScriptActionInput& input, ScriptActionOutput* out,
                   std::string* error = nullptr);
    void clearActor(std::uint32_t actorId);
    void clear();

private:
    struct ActorEdges
    {
        std::string toolId;
        bool fireHeld = false;
        bool scopeHeld = false;
        bool interactHeld = false;
        bool grappleHeld = false;
    };
    std::unordered_map<std::uint32_t, ActorEdges> m_edges;
    std::uint64_t m_serials = 0;
};

} // namespace MimitaNpc
