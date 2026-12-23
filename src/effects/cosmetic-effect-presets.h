// Reusable presentation-only cosmetic effect presets for authored zones and
// Luau effect.spawn. One owner for both paths; no gameplay authority.
#pragma once

#include <string>

struct EffectPart;
class EffectPartSystem;

namespace MimitaEffects {

bool isCosmeticEffectPreset(const std::string& name);
// Spawns one bounded preset composite through the existing EffectPartSystem
// pool. Returns the number of effect parts spawned (0 when unsupported/capped).
int spawnCosmeticEffectPreset(EffectPartSystem& system, const std::string& name,
                              const EffectPart& base);
// Reconstructs the shared preset appearance (box flag, end color/alpha, drag)
// for a recorded cosmetic_* replay effect. Live and replay both go through the
// same EffectPartSystem renderer.
void applyCosmeticReplayStyle(const std::string& replayType, EffectPart& part);

}  // namespace MimitaEffects
