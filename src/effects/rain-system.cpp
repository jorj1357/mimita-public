#include "effects/rain-system.h"

#include <algorithm>
#include <random>

#include "camera.h"
#include "debug/debug-visuals.h"
#include "debug/structured-log.h"

namespace {
constexpr int kDropCount = 420;
constexpr float kRadius = 22.0f;
constexpr float kHeight = 26.0f;
}

RainSystem& RainSystem::instance()
{
    static RainSystem rain;
    return rain;
}

void RainSystem::setEnabled(bool enabled)
{
    if (mEnabled != enabled) mReport = true;
    mEnabled = enabled;
}

void RainSystem::setSettings(float intensity, float speed, float windX, float windY, float streakLength)
{
    intensity = std::clamp(intensity, 0.0f, 1.0f);
    speed = std::clamp(speed, 0.1f, 5.0f);
    windX = std::clamp(windX, -30.0f, 30.0f);
    windY = std::clamp(windY, -30.0f, 30.0f);
    streakLength = std::clamp(streakLength, 0.05f, 5.0f);
    if (mIntensity != intensity || mSpeed != speed || mWindX != windX ||
        mWindY != windY || mStreakLength != streakLength) mReport = true;
    mIntensity = intensity; mSpeed = speed; mWindX = windX;
    mWindY = windY; mStreakLength = streakLength;
}

void RainSystem::updateAndRender(const Camera& camera, float dt)
{
    if (!mEnabled) return;
    static std::mt19937 rng(std::random_device{}());
    std::uniform_real_distribution<float> rx(-kRadius, kRadius);
    std::uniform_real_distribution<float> ry(-kRadius, kRadius);
    std::uniform_real_distribution<float> rz(0.0f, kHeight);
    std::uniform_real_distribution<float> rs(18.0f, 34.0f);

    const int count = (int)(kDropCount * mIntensity + 0.5f);
    if (!mSeeded || (int)mDrops.size() != count) {
        const std::size_t first = mSeeded ? mDrops.size() : 0;
        mDrops.resize(count);
        for (std::size_t i = first; i < mDrops.size(); ++i) {
            auto& drop = mDrops[i];
            drop.position = camera.pos + glm::vec3(rx(rng), ry(rng), rz(rng));
            drop.speed = rs(rng);
        }
        mSeeded = true;
    }

    const float step = std::max(0.0f, dt);
    for (auto& drop : mDrops) {
        drop.position += glm::vec3(mWindX, mWindY, -drop.speed * mSpeed) * step;
        const glm::vec2 horizontal = glm::vec2(drop.position - camera.pos);
        if (drop.position.z < camera.pos.z - 6.0f || glm::length(horizontal) > kRadius * 1.5f) {
            drop.position = camera.pos + glm::vec3(rx(rng), ry(rng), kHeight);
            drop.speed = rs(rng);
        }
        const glm::vec3 tip = drop.position + glm::vec3(mWindX * 0.03f, mWindY * 0.03f, -mStreakLength);
        DebugVis::drawLine(camera, drop.position, tip, glm::vec4(0.55f, 0.62f, 0.72f, 0.5f));
    }
    if (mReport) {
        StructuredLogger::instance().writeEvent(
            StructuredCategory::Rendering, StructuredLevel::Important,
            "rain.render.submitted", "R-ENVIRONMENT-AUTHORING-PROOF-01",
            "rain streaks submitted to the render queue", 0,
            {{"count", count}, {"intensity", mIntensity}, {"speed", mSpeed},
             {"wind", {mWindX, mWindY}}, {"streak_length", mStreakLength}},
            __FILE__, __LINE__, __FUNCTION__);
        mReport = false;
    }
}

