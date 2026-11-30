// 2026-11-30
/* purpose
* Own authored monster/weapon attack timelines for the in-game editor:
* windup/active/recovery/return phase ticks and active sphere tracks.
* Parse, validate, atomically save, and load config/attacks/<avatar>/<id>.json.
* This file DOES NOT deal damage, run the server action, or own hit detection;
* the shared combat owner consumes an attack definition later.
*/
#pragma once

#include <glm/glm.hpp>
#include <string>
#include <vector>

namespace MimitaAttack {

struct PhaseTicks {
    int windup = 6;
    int active = 8;
    int recovery = 12;
    int returnTicks = 8;
    int total() const { return windup + active + recovery + returnTicks; }
};

struct SphereTrack {
    std::string id;
    // Centre relative to the actor root in metres (x forward, y right, z up).
    glm::vec3 center{0.0f, 0.0f, 1.0f};
    float radius = 0.35f;
    // Active-phase-local tick window. activeEnd < 0 means the whole active phase.
    int activeStart = 0;
    int activeEnd = -1;
    bool ActiveAt(int activePhaseTick, int activeTicks) const {
        if (activeTicks <= 0) return false;
        const int start = std::max(0, activeStart);
        const int end = activeEnd < 0 ? activeTicks : std::min(activeEnd, activeTicks);
        return activePhaseTick >= start && activePhaseTick < end;
    }
};

struct Definition {
    int version = 1;
    std::string avatar;
    std::string id;
    PhaseTicks phases;
    std::vector<SphereTrack> spheres;
};

// config/attacks/<safe avatar>/<safe id>.json
std::string pathFor(const std::string& avatar, const std::string& id);

// Bounds and structure validation; a false return fills error.
bool validate(const Definition& def, std::string* error);

// Atomic save. Fills path and error. Returns false without writing on invalid.
bool save(const Definition& def, std::string* path, std::string* error);

// Loads an existing definition. Missing or invalid files return false.
bool load(const std::string& avatar, const std::string& id,
          Definition& out, std::string* error);

}  // namespace MimitaAttack
