// 2026-12-13
/* purpose
 * Narrow mapping for server-authored presentation sounds carried by the
 * existing ImpactSoundPacket. The packet already carries a materialId and a
 * world position; this table reserves a high bit for script sound names so the
 * packet schema and its wide header fanout stay unchanged.
 */
#pragma once

#include <cstdint>
#include <string>

namespace MimitaNet {

constexpr std::uint32_t kScriptSoundMaterialFlag = 0x80000000u;

enum class ScriptSoundCode : std::uint32_t
{
    None = 0,
    WaspIdle = 1,
    WaspAttack = 2,
};

inline std::uint32_t scriptSoundMaterialId(const std::string& name)
{
    if (name == "entity/monster/mutantwasp/mutantwaspidle1")
        return kScriptSoundMaterialFlag |
               static_cast<std::uint32_t>(ScriptSoundCode::WaspIdle);
    if (name == "entity/monster/mutantwasp/mutantwaspattack")
        return kScriptSoundMaterialFlag |
               static_cast<std::uint32_t>(ScriptSoundCode::WaspAttack);
    return 0;
}

inline const char* scriptSoundName(std::uint32_t materialId)
{
    if ((materialId & kScriptSoundMaterialFlag) == 0)
        return nullptr;
    switch (static_cast<ScriptSoundCode>(
        materialId & ~kScriptSoundMaterialFlag))
    {
        case ScriptSoundCode::WaspIdle:
            return "entity/monster/mutantwasp/mutantwaspidle1";
        case ScriptSoundCode::WaspAttack:
            return "entity/monster/mutantwasp/mutantwaspattack";
        default:
            return nullptr;
    }
}

} // namespace MimitaNet
