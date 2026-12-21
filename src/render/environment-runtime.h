// 2026-11-30
/* purpose
* resolve one authored per-map environment profile into the values the existing
* skybox, lighting, fog, and rain owners already consume
* advance an optional day/night cycle from the shared world tick
* does NOT own authored map data, the skybox renderer, the lighting config, the
* fog shader, or rain particles; it only binds authored values to those owners
*/
#pragma once

#include <cstdint>
#include <string>

#include <glm/glm.hpp>

namespace mimita::game::render {

// Values for the current frame. Defaults match the shipped owners so a map with
// no authored environment renders exactly as before.
struct ResolvedEnvironment
{
    bool authored = false;
    bool sessionClock = false;

    bool skyboxEnabled = true;
    std::string skyboxFolder;
    float skyboxScaleX = 1.0f, skyboxScaleY = 1.0f;
    float skyboxOffsetX = 0.0f, skyboxOffsetY = 0.0f;

    bool fogEnabled = false;
    glm::vec3 fogColor{0.7f, 0.8f, 1.0f};
    float fogStartM = 0.0f;
    float fogEndM = 0.0f;
    float fogDensity = 0.002f;

    bool rainEnabled = false;
    float rainIntensity = 1.0f, rainSpeed = 1.0f;
    float rainWindX = 0.0f, rainWindY = 0.0f, rainStreakLength = 0.9f;

    // Ambient tint multiplied into the world shader; (1,1,1) leaves the shipped
    // look untouched.
    glm::vec3 ambientTint{1.0f};
    float ambientStrength = 0.72f;
    glm::vec3 lightDir{-0.35f, -0.1f, -1.0f};
    float diffuseStrength = 0.45f;

    bool dayNightEnabled = false;
    float timeOfDay = 12.0f;
    uint64_t worldTick = 0;
};

class EnvironmentRuntime
{
public:
    static EnvironmentRuntime& instance();

    // Read the active map environment, advance the cycle, and publish resolved
    // values to the skybox/lighting owners. Call once per rendered frame before
    // the skybox update and the world pass. No file I/O, no allocation.
    void update(float dt);

    const ResolvedEnvironment& resolved() const { return mResolved; }
    uint64_t appliedEnvironmentHash() const { return mAppliedHash; }

private:
    EnvironmentRuntime() = default;

    ResolvedEnvironment mResolved;
    uint64_t mAppliedHash = 0;
    bool mOverrideApplied = false;
    float mLocalSeconds = 0.0f;
    uint64_t mLastTimeEventTick = 0;
};

} // namespace mimita::game::render
