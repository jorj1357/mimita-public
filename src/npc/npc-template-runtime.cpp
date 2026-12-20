#include "npc/npc-template-runtime.h"

#include <mutex>
#include <unordered_map>

namespace MimitaNpcTemplate {
namespace {

std::mutex gMutex;
std::unordered_map<std::string, TemplateData> gTemplates;
std::unordered_map<std::uint32_t, Binding> gBindings;

TemplateData fromPreset(const NpcPreset& preset)
{
    TemplateData out;
    out.id = preset.id;
    out.roleId = preset.roleId;
    out.movementProfile = preset.movementProfile;
    out.weaponSet = preset.weaponSet;
    out.appearance = preset.appearance;
    out.animation = preset.animation;
    out.updateMode = preset.updateMode == "existing" ? "existing" : "future";
    out.revision = preset.revision < 1 ? 1 : preset.revision;
    out.rewardGold = preset.rewardGold;
    out.rewardXp = preset.rewardXp;
    out.enabled = preset.enabled;
    return out;
}

} // namespace

void syncFromRegistry(const std::vector<NpcPreset>& presets)
{
    std::lock_guard<std::mutex> lock(gMutex);
    gTemplates.clear();
    gBindings.clear();
    for (const NpcPreset& preset : presets)
        if (!preset.id.empty())
            gTemplates[preset.id] = fromPreset(preset);
}

void upsertTemplate(const NpcPreset& preset)
{
    if (preset.id.empty())
        return;
    std::lock_guard<std::mutex> lock(gMutex);
    gTemplates[preset.id] = fromPreset(preset);
}

bool findTemplate(const std::string& id, TemplateData& out)
{
    std::lock_guard<std::mutex> lock(gMutex);
    const auto it = gTemplates.find(id);
    if (it == gTemplates.end())
        return false;
    out = it->second;
    return true;
}

bool getBinding(std::uint32_t actorId, Binding& out)
{
    std::lock_guard<std::mutex> lock(gMutex);
    const auto it = gBindings.find(actorId);
    if (it == gBindings.end())
        return false;
    out = it->second;
    return true;
}

void bindActor(const Binding& binding)
{
    if (binding.actorId == 0 || binding.templateId.empty())
        return;
    std::lock_guard<std::mutex> lock(gMutex);
    gBindings[binding.actorId] = binding;
}

void updateBinding(const Binding& binding)
{
    if (binding.actorId == 0)
        return;
    std::lock_guard<std::mutex> lock(gMutex);
    gBindings[binding.actorId] = binding;
}

void unbindActor(std::uint32_t actorId)
{
    std::lock_guard<std::mutex> lock(gMutex);
    gBindings.erase(actorId);
}

std::vector<Binding> bindings()
{
    std::lock_guard<std::mutex> lock(gMutex);
    std::vector<Binding> out;
    out.reserve(gBindings.size());
    for (const auto& kv : gBindings)
        out.push_back(kv.second);
    return out;
}

std::vector<TemplateData> templates()
{
    std::lock_guard<std::mutex> lock(gMutex);
    std::vector<TemplateData> out;
    out.reserve(gTemplates.size());
    for (const auto& kv : gTemplates)
        out.push_back(kv.second);
    return out;
}

void reset()
{
    std::lock_guard<std::mutex> lock(gMutex);
    gTemplates.clear();
    gBindings.clear();
}

} // namespace MimitaNpcTemplate
