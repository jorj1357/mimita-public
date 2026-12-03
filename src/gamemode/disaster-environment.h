// 2026-12-03
/* purpose
* Client-side per-disaster environment override (fog start/end/colour/fade).
* Receives the authoritative DisasterEnvironmentPacket and exposes the current
* render values. The map/mode environment is untouched and resumes when the
* override clears.
* Does NOT change collision, damage, or gameplay. Does NOT own map config.
*/
#pragma once

#include <glm/glm.hpp>

namespace MimitaNet {
struct DisasterEnvironmentPacket;
}

class DisasterEnvironment
{
public:
    static DisasterEnvironment& instance();

    void onPacket(const MimitaNet::DisasterEnvironmentPacket& packet);
    // Advances fade timers. Called once per rendered frame.
    void update(float dt);
    void reset();

    bool overrideActive() const { return mActive || mClearRemaining > 0.0f; }
    float fogStartM() const { return mCurrentStart; }
    float fogEndM() const { return mCurrentEnd; }
    glm::vec3 fogColor() const { return mCurrentColor; }

private:
    DisasterEnvironment() = default;

    void recompute();

    bool mActive = false;
    bool mHasValue = false;
    float mFromStart = 0.0f;
    float mFromEnd = 0.0f;
    glm::vec3 mFromColor{0.0f};
    float mToStart = 0.0f;
    float mToEnd = 0.0f;
    glm::vec3 mToColor{0.0f};
    float mFadeIn = 0.0f;
    float mFadeOut = 0.0f;
    float mFadeRemaining = 0.0f;
    float mClearRemaining = 0.0f;
    float mCurrentStart = 0.0f;
    float mCurrentEnd = 0.0f;
    glm::vec3 mCurrentColor{0.0f};
};
