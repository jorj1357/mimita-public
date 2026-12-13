// 2026-12-13
/* purpose
* Implement the project-script disaster registry declared in
* disaster-script-registry.h. Pure data: it never executes a script.
*/
#include "gamemode/disaster-script-registry.h"

#include <algorithm>
#include <utility>

namespace MimitaGamemode {

namespace {

bool sameDefinition(const DisasterScriptDefinition& a,
                    const DisasterScriptDefinition& b)
{
    return a.id == b.id && a.name == b.name &&
           a.description == b.description &&
           a.durationSeconds == b.durationSeconds && a.weight == b.weight &&
           a.catalog == b.catalog && a.scriptId == b.scriptId &&
           a.sourceHash == b.sourceHash && a.path == b.path;
}

} // namespace

DisasterScriptRegistry& DisasterScriptRegistry::instance()
{
    static DisasterScriptRegistry registry;
    return registry;
}

void DisasterScriptRegistry::upsert(const DisasterScriptDefinition& definition)
{
    if (definition.id.empty())
        return;
    const auto existing = mDefinitions.find(definition.id);
    if (existing != mDefinitions.end() &&
        sameDefinition(existing->second, definition))
        return;
    mDefinitions[definition.id] = definition;
    ++mRevision;
}

bool DisasterScriptRegistry::remove(const std::string& id)
{
    const auto erased = mDefinitions.erase(id);
    if (erased != 0)
        ++mRevision;
    return erased != 0;
}

bool DisasterScriptRegistry::removeByScript(const std::string& scriptId)
{
    if (scriptId.empty())
        return false;
    bool erased = false;
    for (auto it = mDefinitions.begin(); it != mDefinitions.end();)
    {
        if (it->second.scriptId == scriptId)
        {
            it = mDefinitions.erase(it);
            erased = true;
        }
        else
        {
            ++it;
        }
    }
    if (erased)
        ++mRevision;
    return erased;
}

void DisasterScriptRegistry::clear()
{
    if (mDefinitions.empty())
        return;
    mDefinitions.clear();
    ++mRevision;
}

std::vector<DisasterScriptDefinition> DisasterScriptRegistry::list() const
{
    std::vector<DisasterScriptDefinition> out;
    out.reserve(mDefinitions.size());
    for (const auto& entry : mDefinitions)
        out.push_back(entry.second);
    return out;
}

bool DisasterScriptRegistry::find(const std::string& id,
                                  DisasterScriptDefinition* out) const
{
    const auto it = mDefinitions.find(id);
    if (it == mDefinitions.end())
        return false;
    if (out)
        *out = it->second;
    return true;
}

void DisasterScriptRegistry::appendDefinitions(
    const std::string& catalog, std::vector<DisasterDefinition>& out,
    std::vector<std::string>* warnings) const
{
    if (catalog.empty())
        return;
    for (const auto& entry : mDefinitions)
    {
        const DisasterScriptDefinition& script = entry.second;
        if (!script.catalog.empty() && script.catalog != catalog)
            continue;
        const auto duplicate = std::find_if(
            out.begin(), out.end(), [&](const DisasterDefinition& d) {
                return d.id == script.id;
            });
        if (duplicate != out.end())
        {
            if (warnings)
                warnings->push_back("duplicate disaster id \"" + script.id +
                                    "\" between catalog and project script");
            continue;
        }
        DisasterDefinition definition;
        definition.id = script.id;
        definition.name = script.name.empty() ? script.id : script.name;
        definition.description = script.description;
        definition.durationSeconds = script.durationSeconds;
        definition.winPolicy = "survive_duration";
        definition.tags = {"luau", "script"};
        definition.rewardSurvivePoints = 100;
        definition.fromScript = true;
        out.push_back(std::move(definition));
    }
}

} // namespace MimitaGamemode
