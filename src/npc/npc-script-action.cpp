// 2026-12-28
/* purpose
 * Implements validation and edge normalization for scripted NPC tool actions.
 * See header.
 */
#include "npc/npc-script-action.h"

#include <cctype>

namespace MimitaNpc {

namespace {

bool validToolId(const std::string& value)
{
    if (value.empty() || value.size() > 64) return false;
    for (char c : value)
    {
        if (!std::isalnum(static_cast<unsigned char>(c)) && c != '_' &&
            c != '-' && c != '.')
            return false;
    }
    return true;
}

} // namespace

bool validateScriptAction(const ScriptActionInput& input, std::string* error)
{
    if (!validToolId(input.toolId))
    {
        if (error) *error = "tool_id must be 1..64 chars [a-zA-Z0-9_.-]";
        return false;
    }
    return true;
}

bool ScriptActionSystem::normalize(std::uint32_t actorId, std::uint32_t tick,
                                   const ScriptActionInput& input,
                                   ScriptActionOutput* out, std::string* error)
{
    ScriptActionOutput result;
    result.toolId = input.toolId;
    result.tick = tick;
    if (actorId == 0)
    {
        if (error) *error = "actor id required";
        result.reason = "invalid_actor";
        if (out) *out = result;
        return false;
    }
    if (!validateScriptAction(input, error))
    {
        result.reason = error ? *error : "invalid_action";
        if (out) *out = result;
        return false;
    }
    ActorEdges& prev = m_edges[actorId];
    const bool sameTool = prev.toolId == input.toolId;
    const bool prevFire = sameTool && prev.fireHeld;
    const bool prevScope = sameTool && prev.scopeHeld;
    const bool prevGrapple = sameTool && prev.grappleHeld;

    result.fireHeld = input.fireHeld;
    result.firePressed = input.hasFirePressed ? input.firePressed
                                              : (input.fireHeld && !prevFire);
    result.fireReleased = input.hasFireReleased ? input.fireReleased
                                                : (!input.fireHeld && prevFire);
    result.scopeHeld = input.scopeHeld;
    result.scopePressed = input.hasScopePressed ? input.scopePressed
                                                : (input.scopeHeld && !prevScope);
    result.scopeReleased = input.hasScopeReleased ? input.scopeReleased
                                                  : (!input.scopeHeld && prevScope);
    result.interactHeld = input.interactHeld;
    result.grappleHeld = input.grappleHeld;
    result.grapplePressed = input.grapplePressed ||
                            (input.grappleHeld && !prevGrapple);
    result.grappleReleased = input.grappleReleased ||
                             (!input.grappleHeld && prevGrapple);
    result.cancel = input.cancel;
    result.accepted = true;
    result.actionId = ++m_serials;
    if (input.cancel) result.action = "cancel";
    else if (input.firePressed) result.action = "fire_pressed";
    else if (input.fireReleased) result.action = "fire_released";
    else if (input.fireHeld) result.action = "fire_held";
    else if (input.scopePressed) result.action = "scope_pressed";
    else if (input.scopeReleased) result.action = "scope_released";
    else if (input.scopeHeld) result.action = "scope_held";
    else if (input.grapplePressed) result.action = "grapple_pressed";
    else if (input.grappleHeld) result.action = "grapple_held";
    else if (input.grappleReleased) result.action = "grapple_released";
    else if (input.interactHeld) result.action = "interact_held";
    else result.action = "idle";

    prev.toolId = input.toolId;
    prev.fireHeld = input.fireHeld && !input.cancel;
    prev.scopeHeld = input.scopeHeld && !input.cancel;
    prev.interactHeld = input.interactHeld && !input.cancel;
    prev.grappleHeld = input.grappleHeld && !input.cancel;
    if (out) *out = result;
    return true;
}

void ScriptActionSystem::clearActor(std::uint32_t actorId)
{
    m_edges.erase(actorId);
}

void ScriptActionSystem::clear() { m_edges.clear(); }

} // namespace MimitaNpc
