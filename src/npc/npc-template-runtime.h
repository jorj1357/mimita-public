#pragma once

// Runtime bindings for authored NPC templates (map-config NpcPreset).
// The map document stays the authored owner; this module only mirrors the
// template values for the server simulation thread and tracks which live NPC
// instances were spawned from which template revision.
// Rule R-NPC-TEMPLATE-UPDATE-01 / R-NPC-IDLE-ANIM-01.

#include <cstdint>
#include <string>
#include <vector>

#include "gamemode/map-config.h"

namespace MimitaNpcTemplate {

struct TemplateData {
    std::string id;
    std::string roleId;
    std::string movementProfile;
    std::string weaponSet;
    std::string appearance;
    std::string animation;
    std::string updateMode = "future";
    int revision = 1;
    int rewardGold = 0;
    int rewardXp = 0;
    bool enabled = true;
};

struct Binding {
    std::uint32_t actorId = 0;
    std::string templateId;
    int revision = 0;
    std::string avatar;
    std::string animation;
};

void syncFromRegistry(const std::vector<NpcPreset>& presets);
void upsertTemplate(const NpcPreset& preset);
bool findTemplate(const std::string& id, TemplateData& out);
bool getBinding(std::uint32_t actorId, Binding& out);
void bindActor(const Binding& binding);
void updateBinding(const Binding& binding);
void unbindActor(std::uint32_t actorId);
std::vector<Binding> bindings();
std::vector<TemplateData> templates();
void reset();

} // namespace MimitaNpcTemplate
