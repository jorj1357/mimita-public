// 2026-12-13
/* purpose
* Hold disaster definitions authored as project Luau files.
* A server Luau script declares one definition in its header; the Luau host
* upserts it here and the mode-pack registry appends it to the active pack's
* DisasterDefinition list. The native director remains the selector and owner of
* when a round starts.
* This file does NOT execute scripts, spawn bodies, or own match state.
*/
#pragma once

#include <cstdint>
#include <map>
#include <string>
#include <vector>

#include "gamemode/mode-pack.h"

namespace MimitaGamemode {

// One disaster whose behavior is a project script. The source hash is the
// revision; a changed hash replaces the definition in place.
struct DisasterScriptDefinition
{
    std::string id;
    std::string name;
    std::string description;
    float durationSeconds = 45.0f;
    int weight = 10;               // advisory until the director honors weight
    std::string catalog;           // empty means "not bound to a catalog"
    std::string scriptId;
    std::string sourceHash;
    std::string path;
};

// One process-wide registry. Keyed by disaster id so two files cannot register
// the same id; the second registration is rejected by the caller's validation.
class DisasterScriptRegistry
{
public:
    static DisasterScriptRegistry& instance();

    // Replaces the entry with the same id. A no-op when every field matches, so
    // the 100 ms host poll does not churn the mode-pack catalog.
    void upsert(const DisasterScriptDefinition& definition);
    bool remove(const std::string& id);
    bool removeByScript(const std::string& scriptId);
    void clear();

    std::vector<DisasterScriptDefinition> list() const;
    bool find(const std::string& id, DisasterScriptDefinition* out) const;
    std::uint64_t revision() const { return mRevision; }

    // Appends definitions bound to `catalog` (or to every catalog when the
    // definition's catalog is empty) to `out`. A JSON package always wins:
    // an id already present in `out` is skipped. Appended entries carry
    // `fromScript = true`.
    void appendDefinitions(const std::string& catalog,
                           std::vector<DisasterDefinition>& out,
                           std::vector<std::string>* warnings = nullptr) const;

private:
    DisasterScriptRegistry() = default;

    std::map<std::string, DisasterScriptDefinition> mDefinitions;
    std::uint64_t mRevision = 0;
};

} // namespace MimitaGamemode
