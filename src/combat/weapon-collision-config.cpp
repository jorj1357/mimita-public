#include "combat/player-weapon-collision-state.h"
#include "combat/weapon-collision-debug.h"
#include "weapon-collision-config.h"

#include <algorithm>
#include <cstdio>
#include <fstream>

#include <nlohmann/json.hpp>

#include "config.h"
#include "debug/debug-log.h"
#include "debug/structured-log.h"
#include "entities/player.h"
#include "combat/weapon-registry.h"

using json = nlohmann::json;

static const char* WEAPON_COLLISION_CONFIG_PATH = "config/weaponcollisions.json";

WeaponCollisionJsonConfig& WeaponCollisionJsonConfig::instance() {
    static WeaponCollisionJsonConfig cfg;
    return cfg;
}

const WeaponCollisionEntry* WeaponCollisionJsonConfig::get(const std::string& weaponId) const {
    auto it = mConfigs.find(weaponId);
    return it != mConfigs.end() ? &it->second : nullptr;
}

static bool parseVec3(const json& j, glm::vec3& out) {
    if (!j.is_array() || j.size() < 3) return false;
    out = glm::vec3((float)j[0], (float)j[1], (float)j[2]);
    return true;
}

static bool parseCapsuleConfig(const json& root, WeaponCollisionCapsuleConfig& out) {
    out.name = root.value("name", "capsule");
    out.enabled = root.value("enabled", true);
    if (root.contains("start")) parseVec3(root["start"], out.start);
    if (root.contains("end")) parseVec3(root["end"], out.end);
    out.radius = root.value("radius", 0.08f);
    if (root.contains("scale")) parseVec3(root["scale"], out.scale);
    if (root.contains("rotation_degrees")) parseVec3(root["rotation_degrees"], out.rotationDegrees);
    return true;
}

static bool parseBoxConfig(const json& root, WeaponCollisionBoxConfig& out) {
    out.name = root.value("name", "box");
    out.enabled = root.value("enabled", true);
    if (root.contains("center")) parseVec3(root["center"], out.center);
    else if (root.contains("offset")) parseVec3(root["offset"], out.center);
    if (root.contains("half_size")) parseVec3(root["half_size"], out.halfSize);
    else if (root.contains("halfSize")) parseVec3(root["halfSize"], out.halfSize);
    if (root.contains("scale")) parseVec3(root["scale"], out.scale);
    if (root.contains("rotation_degrees")) parseVec3(root["rotation_degrees"], out.rotationDegrees);
    return true;
}

static bool parseSphereConfig(const json& j, WeaponCollisionSphereConfig& out) {
    out.name = j.value("name", "sphere");
    out.enabled = j.value("enabled", true);
    // Support both "offset" (new) and "position" (legacy)
    if (j.contains("offset")) parseVec3(j["offset"], out.offset);
    else if (j.contains("position")) parseVec3(j["position"], out.offset);
    out.radius = j.value("radius", 0.08f);
    if (j.contains("scale")) parseVec3(j["scale"], out.scale);
    if (j.contains("rotation_degrees")) parseVec3(j["rotation_degrees"], out.rotationDegrees);
    return true;
}

static bool parseGeneratedSpheres(const json& root, WeaponCollisionGeneratedSpheresConfig& out) {
    if (!root.is_object()) return false;
    out.enabled = root.value("enabled", false);
    out.count = root.value("count", 8);
    if (root.contains("start")) parseVec3(root["start"], out.start);
    if (root.contains("end")) parseVec3(root["end"], out.end);
    out.radius = root.value("radius", 0.12f);
    return true;
}

static bool parseOneWeapon(const std::string& weaponId, const json& root, WeaponCollisionEntry& out) {
    out.enabled = root.value("enabled", true);
    out.visible = root.value("visible", false);
    out.collidesWithWorld = root.value("collides_with_world", true);
    out.collisionSkin = root.value("collision_skin", 0.05f);
    out.playerBounce = std::clamp(
        root.value("player_bounce", root.value("bounce", 0.0f)), 0.0f, 4.0f);
    const std::string bounceMode = root.value("bounce_mode", "inherit_actor");
    if (bounceMode == "custom")
        out.bounceMode = WeaponBounceMode::Custom;
    else if (bounceMode == "none")
        out.bounceMode = WeaponBounceMode::None;
    else if (bounceMode == "inherit_actor")
        out.bounceMode = WeaponBounceMode::InheritActor;
    else {
        Debug::warn(Debug::Category::Weapons,
            "[WEAPON COLLISIONS JSON] WARNING %s.bounce_mode=%s invalid; using inherit_actor",
            weaponId.c_str(), bounceMode.c_str());
        out.bounceMode = WeaponBounceMode::InheritActor;
    }
    // "capsule" (default): single smooth bounding capsule derived from the model
    // (or the capsule config override). "json": legacy multi-sphere config.
    out.source = root.value("source", "capsule");

    if (out.collisionSkin < 0.0f) {
        Debug::warn(Debug::Category::Weapons,
            "[WEAPON COLLISIONS JSON] ERROR %s.collision_skin must be >= 0", weaponId.c_str());
        out.collisionSkin = 0.05f;
    }

    // Backward compat: singular capsule
    if (root.contains("capsule") && root["capsule"].is_object()) {
        parseCapsuleConfig(root["capsule"], out.capsule);
        if (out.capsule.radius <= 0.0f) {
            Debug::warn(Debug::Category::Weapons,
                "[WEAPON COLLISIONS JSON] ERROR %s.capsule.radius must be > 0", weaponId.c_str());
            out.capsule.radius = 0.08f;
        }
    }

    // New: plural capsules array
    if (root.contains("capsules") && root["capsules"].is_array()) {
        out.capsules.clear();
        for (const auto& item : root["capsules"]) {
            if (!item.is_object()) continue;
            WeaponCollisionCapsuleConfig cc;
            parseCapsuleConfig(item, cc);
            if (cc.radius <= 0.0f) {
                Debug::warn(Debug::Category::Weapons,
                    "[WEAPON COLLISIONS JSON] ERROR %s.capsules[].radius must be > 0", weaponId.c_str());
                cc.radius = 0.08f;
            }
            out.capsules.push_back(std::move(cc));
        }
    }

    if (root.contains("boxes") && root["boxes"].is_array()) {
        out.boxes.clear();
        for (const auto& item : root["boxes"]) {
            if (!item.is_object()) continue;
            WeaponCollisionBoxConfig box;
            parseBoxConfig(item, box);
            if (box.halfSize.x <= 0.0f || box.halfSize.y <= 0.0f || box.halfSize.z <= 0.0f) {
                Debug::warn(Debug::Category::Weapons,
                    "[WEAPON COLLISIONS JSON] ERROR %s.boxes[].half_size must be > 0", weaponId.c_str());
                continue;
            }
            out.boxes.push_back(std::move(box));
        }
    }

    if (root.contains("spheres") && root["spheres"].is_array()) {
        out.spheres.clear();
        for (const auto& item : root["spheres"]) {
            if (!item.is_object()) continue;
            WeaponCollisionSphereConfig sc;
            parseSphereConfig(item, sc);
            if (sc.radius <= 0.0f) {
                Debug::warn(Debug::Category::Weapons,
                    "[WEAPON COLLISIONS JSON] ERROR %s.spheres[].radius must be > 0", weaponId.c_str());
                sc.radius = 0.08f;
            }
            out.spheres.push_back(std::move(sc));
        }
    }

    if (root.contains("generated_spheres") && root["generated_spheres"].is_object()) {
        parseGeneratedSpheres(root["generated_spheres"], out.generatedSpheres);
        if (out.generatedSpheres.count < 1) {
            Debug::warn(Debug::Category::Weapons,
                "[WEAPON COLLISIONS JSON] ERROR %s.generated_spheres.count must be >= 1", weaponId.c_str());
            out.generatedSpheres.count = 1;
        }
        if (out.generatedSpheres.radius <= 0.0f) {
            Debug::warn(Debug::Category::Weapons,
                "[WEAPON COLLISIONS JSON] ERROR %s.generated_spheres.radius must be > 0", weaponId.c_str());
            out.generatedSpheres.radius = 0.12f;
        }
    }

    return true;
}

void WeaponCollisionJsonConfig::load() {
    mConfigs.clear();
    std::ifstream file(WEAPON_COLLISION_CONFIG_PATH);
    if (!file.is_open()) {
        Debug::log(Debug::Category::Weapons,
            "[WEAPON COLLISIONS JSON] no config at %s; all weapons use defaults",
            WEAPON_COLLISION_CONFIG_PATH);
        mLoaded = true;
        return;
    }

    try {
        json root;
        root = json::parse(file, nullptr, true, true);

        int weaponCount = 0;
        for (auto it = root.begin(); it != root.end(); ++it) {
            const std::string& weaponId = it.key();
            if (!it.value().is_object()) continue;
            WeaponCollisionEntry entry;
            parseOneWeapon(weaponId, it.value(), entry);
            mConfigs[weaponId] = std::move(entry);
            ++weaponCount;
        }

        mLoaded = true;
        mLastLoadOk = true;
        Debug::log(Debug::Category::Weapons,
            "[WEAPON COLLISIONS JSON] reload ok weapons=%d", weaponCount);

    } catch (const std::exception& e) {
        Debug::warn(Debug::Category::Weapons,
            "[WEAPON COLLISIONS JSON] parse failed: %s", e.what());
        Debug::warn(Debug::Category::Weapons,
            "[WEAPON COLLISIONS JSON] keeping previous valid config");
        mLastLoadOk = false;
    }
}

void WeaponCollisionJsonConfig::pollHotReload() {
    const auto now = std::chrono::steady_clock::now();
    if (mLastCheckTime.time_since_epoch().count() != 0 &&
        now - mLastCheckTime < std::chrono::milliseconds(250))
        return;
    mLastCheckTime = now;

    std::error_code ec;
    if (!std::filesystem::exists(WEAPON_COLLISION_CONFIG_PATH, ec) || ec)
        return;
    const auto writeTime = std::filesystem::last_write_time(WEAPON_COLLISION_CONFIG_PATH, ec);
    if (ec || (mLoaded && writeTime == mLastWriteTime))
        return;

    mLastWriteTime = writeTime;
    load();
    Debug::log(Debug::Category::Weapons,
        "[WEAPON COLLISIONS JSON] hot reload triggered");
}

void WeaponCollisionJsonConfig::reloadNow() {
    load();
}

void WeaponCollisionJsonConfig::applyCollisionConfig(Player& player) {
    const std::string& weaponId = player.equippedWeaponId;
    if (weaponId.empty()) return;

    // Throwable grenades are inventory items while equipped. Their held
    // presentation must never become an actor/world collision shape; only the
    // spawned persistent-physics projectile collides after a throw.
    const WeaponDefinition* definition = WeaponRegistry::instance().get(weaponId);
    if (definition && definition->grenadeEffect.enabled) {
        const bool hadCollider = player.collision.hasWeaponCollisionCapsule ||
            !player.weaponCollisionState().weaponColliderMesh.empty() ||
            !player.weaponCollisionDebug->capsules.empty();
        const bool changedWeapon = player.weaponCollisionDebug->weaponId != weaponId;
        player.collision.hasWeaponCollisionCapsule = false;
        player.weaponCollisionState().weaponCollisionCapsule = Capsule{};
        player.weaponCollisionState().weaponColliderMesh.clear();
        player.weaponCollisionState().weaponColliderMeshPath.clear();
        player.weaponCollisionState().weaponCollisionName.clear();
        player.weaponCollisionDebug.reset();
        player.weaponCollisionDebug->weaponId = weaponId;
        player.weaponCollisionDebug->capsuleMode = true;
        if (hadCollider || changedWeapon) {
            StructuredLogger::instance().writeEvent(
                StructuredCategory::Weapons, StructuredLevel::Important,
                "grenade.equipped-collision", weaponId,
                "held grenade is inventory presentation only", player.movementSimulationTick,
                {{"weapon_id", weaponId}, {"weapon_collision_enabled", false},
                 {"capsule_enabled", false}, {"mesh_triangle_count", 0},
                 {"projectile_collision_owner", "persistent_physics_after_throw"}},
                __FILE__, __LINE__, __FUNCTION__);
        }
        return;
    }

    const bool wasJsonMesh = player.weaponCollisionDebug->usesJsonMesh &&
        player.weaponCollisionState().weaponColliderMeshPath == "__weaponcollisions_json_boxes__";
    player.weaponCollisionDebug->usesJsonMesh = false;
    player.weaponCollisionDebug->bounceMode = WeaponBounceMode::InheritActor;
    player.weaponCollisionDebug->playerBounce = 0.0f;

    const WeaponCollisionEntry* entry = get(weaponId);
    WeaponCollisionRuntimeDebug& dbg = *player.weaponCollisionDebug;

    // No config entry: capsule mode with the auto (model-derived) capsule.
    if (!entry) {
        dbg.capsuleMode = true;
        dbg.fromJsonConfig = false;
        dbg.visibleFromConfig = false;
        dbg.valid = true;
        dbg.weaponId = weaponId;
        dbg.spheres.clear();
        dbg.capsule.enabled = false;
        return;
    }
    if (!entry->enabled) {
        // Explicitly zero hitbox (used by `nothing`). Clear any collision state
        // left by the previous equipped weapon instead of silently keeping it.
        player.collision.hasWeaponCollisionCapsule = false;
        player.weaponCollisionState().weaponCollisionCapsule = Capsule{};
        player.weaponCollisionState().weaponColliderMesh.clear();
        player.weaponCollisionState().weaponColliderMeshPath.clear();
        player.weaponCollisionState().weaponCollisionName.clear();
        dbg = WeaponCollisionRuntimeDebug{};
        dbg.weaponId = weaponId;
        dbg.capsuleMode = true;
        dbg.fromJsonConfig = true;
        dbg.valid = false;
        return;
    }

    if (!entry->collidesWithWorld) {
        player.collision.hasWeaponCollisionCapsule = false;
        player.weaponCollisionState().weaponCollisionCapsule = Capsule{};
        player.weaponCollisionState().weaponColliderMesh.clear();
        player.weaponCollisionState().weaponColliderMeshPath.clear();
        player.weaponCollisionState().weaponCollisionName.clear();
        dbg = WeaponCollisionRuntimeDebug{};
        dbg.weaponId = weaponId;
        dbg.visibleFromConfig = entry->visible;
        dbg.fromJsonConfig = true;
        dbg.valid = false;
        return;
    }

    dbg.weaponId = weaponId;
    dbg.collisionSkin = entry->collisionSkin;
    dbg.bounceMode = entry->bounceMode;
    dbg.playerBounce = entry->playerBounce;
    dbg.visibleFromConfig = entry->visible;

    if (entry->source == "model") {
        // The model-derived mesh/capsule is the collision shape. Do not replace
        // it with a generic JSON capsule.
        dbg.capsuleMode = true;
        dbg.fromJsonConfig = true;
        dbg.valid = player.collision.hasWeaponCollisionCapsule ||
                    !player.weaponCollisionState().weaponColliderMesh.empty();
        dbg.spheres.clear();
        dbg.capsules.clear();
        dbg.boxes.clear();
        dbg.capsule.enabled = false;
        return;
    }

    // Build local-to-world rotation matrix from euler degrees
    auto buildRotMat = [](const glm::vec3& rotDeg) -> glm::mat4 {
        glm::mat4 m(1.0f);
        m = glm::rotate(m, glm::radians(rotDeg.x), glm::vec3(1,0,0));
        m = glm::rotate(m, glm::radians(rotDeg.y), glm::vec3(0,1,0));
        m = glm::rotate(m, glm::radians(rotDeg.z), glm::vec3(0,0,1));
        return m;
    };

    if (entry->source == "boxes" && !entry->boxes.empty()) {
        auto buildBox = [](const WeaponCollisionBoxConfig& box,
                           std::vector<CollisionTriangle>& out) {
            glm::mat4 rot(1.0f);
            rot = glm::rotate(rot, glm::radians(box.rotationDegrees.x), glm::vec3(1,0,0));
            rot = glm::rotate(rot, glm::radians(box.rotationDegrees.y), glm::vec3(0,1,0));
            rot = glm::rotate(rot, glm::radians(box.rotationDegrees.z), glm::vec3(0,0,1));
            const glm::vec3 h = box.halfSize * box.scale;
            const glm::mat4 xform = glm::translate(glm::mat4(1.0f), box.center) * rot;
            const glm::vec3 v[8] = {
                {-h.x,-h.y,-h.z}, { h.x,-h.y,-h.z}, { h.x, h.y,-h.z}, {-h.x, h.y,-h.z},
                {-h.x,-h.y, h.z}, { h.x,-h.y, h.z}, { h.x, h.y, h.z}, {-h.x, h.y, h.z}
            };
            const int f[36] = {0,2,1, 0,3,2, 4,5,6, 4,6,7,
                               0,1,5, 0,5,4, 3,7,6, 3,6,2,
                               0,4,7, 0,7,3, 1,2,6, 1,6,5};
            for (int i = 0; i < 36; i += 3) {
                CollisionTriangle t;
                t.a = glm::vec3(xform * glm::vec4(v[f[i]], 1.0f));
                t.b = glm::vec3(xform * glm::vec4(v[f[i + 1]], 1.0f));
                t.c = glm::vec3(xform * glm::vec4(v[f[i + 2]], 1.0f));
                const glm::vec3 n = glm::cross(t.b - t.a, t.c - t.a);
                const float len = glm::length(n);
                if (len > 0.000001f) { t.normal = n / len; out.push_back(t); }
            }
        };
        player.weaponCollisionState().weaponColliderMesh.clear();
        for (const auto& box : entry->boxes)
            if (box.enabled) buildBox(box, player.weaponCollisionState().weaponColliderMesh);
        player.weaponCollisionState().weaponColliderMeshPath = "__weaponcollisions_json_boxes__";
        if (!wasJsonMesh)
            player.weaponCollisionState().previousWeaponModelTransform = player.weaponCollisionState().weaponModelTransform;
        dbg.valid = !player.weaponCollisionState().weaponColliderMesh.empty();
        dbg.fromJsonConfig = false;
        dbg.capsuleMode = false;
        dbg.usesJsonMesh = dbg.valid;
        dbg.spheres.clear();
        dbg.capsules.clear();
        dbg.boxes.clear();
        for (const auto& box : entry->boxes) {
            WeaponColliderDebugBox debugBox;
            debugBox.name = box.name;
            debugBox.center = box.center;
            debugBox.halfSize = box.halfSize;
            debugBox.scale = box.scale;
            debugBox.rotationDegrees = box.rotationDegrees;
            debugBox.enabled = box.enabled;
            dbg.boxes.push_back(std::move(debugBox));
        }
        dbg.capsule.enabled = false;
        player.collision.hasWeaponCollisionCapsule = false;
        return;
    }

    if (entry->source != "json") {
        // Capsule mode (default): process ALL enabled capsules from both the
        // singular "capsule" and plural "capsules" array. Each is transformed
        // to world space via weaponCollisionWorld for collision and wireframe.
        // Keep the last tick's current endpoints as this tick's previous
        // endpoints. Rebuilding the JSON representation every fixed tick is
        // expected, but resetting previous=current here turns the swept
        // capsule into a static overlap test and lets fast blades tunnel into
        // walls.
        const std::vector<WeaponColliderDebugCapsule> previousCapsules = dbg.capsules;
        dbg.capsuleMode = true;
        dbg.fromJsonConfig = false;
        dbg.valid = true;
        dbg.spheres.clear();
        dbg.capsule.enabled = false;
        dbg.capsules.clear();

        // Collect all enabled capsule configs
        std::vector<const WeaponCollisionCapsuleConfig*> allCapsules;
        if (entry->capsule.enabled) allCapsules.push_back(&entry->capsule);
        for (const auto& cc : entry->capsules)
            if (cc.enabled) allCapsules.push_back(&cc);

        const glm::mat4& weaponXform = player.weaponCollisionState().weaponCollisionWorld;

        for (size_t i = 0; i < allCapsules.size(); ++i) {
            const WeaponCollisionCapsuleConfig* cc = allCapsules[i];
            glm::mat4 rot = buildRotMat(cc->rotationDegrees);
            glm::mat4 scaleMat = glm::scale(glm::mat4(1.0f), cc->scale);
            glm::vec3 localStart = glm::vec3(rot * scaleMat * glm::vec4(cc->start, 1.0f));
            glm::vec3 localEnd = glm::vec3(rot * scaleMat * glm::vec4(cc->end, 1.0f));
            float s = std::max({cc->scale.x, cc->scale.y, cc->scale.z});
            float localRadius = cc->radius * std::max(s, 0.001f);

            // Transform to world space
            glm::vec3 worldStart = glm::vec3(weaponXform * glm::vec4(localStart, 1.0f));
            glm::vec3 worldEnd = glm::vec3(weaponXform * glm::vec4(localEnd, 1.0f));

            // Debug wireframe capsule
            WeaponColliderDebugCapsule debugCap;
            debugCap.enabled = true;
            debugCap.radius = localRadius;
            debugCap.currentStart = worldStart;
            debugCap.currentEnd = worldEnd;
            if (i < previousCapsules.size() && previousCapsules[i].enabled) {
                debugCap.previousStart = previousCapsules[i].currentStart;
                debugCap.previousEnd = previousCapsules[i].currentEnd;
            } else {
                debugCap.previousStart = worldStart;
                debugCap.previousEnd = worldEnd;
            }
            dbg.capsules.push_back(debugCap);

            // World-space collision capsule
            Capsule colCap;
            colCap.a = worldStart;
            colCap.b = worldEnd;
            colCap.r = localRadius;

            // First capsule is the primary (backward compat)
            if (i == 0) {
                player.weaponCollisionState().weaponGripLocal = localStart;
                player.weaponCollisionState().weaponMuzzleLocal = localEnd;
                player.weaponCollisionState().weaponRadiusLocal = localRadius;
                player.collision.hasWeaponCollisionCapsule = true;
                dbg.capsule = debugCap;
            }
        }

        return;
    }

    // Legacy "json" source: explicit spheres / sampled capsule spheres.

    // Check if JSON has any valid enabled colliders
    bool hasEnabledSpheres = false;
    for (const auto& sc : entry->spheres)
        if (sc.enabled) { hasEnabledSpheres = true; break; }
    bool hasEnabledCapsules = entry->capsule.enabled;
    for (const auto& cc : entry->capsules)
        if (cc.enabled) { hasEnabledCapsules = true; break; }
    bool hasGenerated = entry->generatedSpheres.enabled;

    bool hasAnyCollider = hasEnabledSpheres || hasEnabledCapsules || hasGenerated;

    if (!hasAnyCollider) {
        // JSON mode but no valid colliders: log fallback
        Debug::log(Debug::Category::Weapons,
            "[WEAPON COLLISION] %s using fallback C++ collider because JSON has no enabled colliders",
            weaponId.c_str());
        dbg.capsuleMode = false;
        dbg.fromJsonConfig = false;
        dbg.spheres.clear();
        return;
    }

    // Mark as JSON-driven
    dbg.capsuleMode = false;
    dbg.fromJsonConfig = true;
    dbg.valid = true;
    dbg.collisionSkin = entry->collisionSkin;

    // Save previous sphere data before overwriting
    glm::vec3 oldPrevCenter[256];
    int oldCount = (int)dbg.spheres.size();
    for (int i = 0; i < oldCount && i < 256; ++i)
        oldPrevCenter[i] = dbg.spheres[i].currentCenter;

    const glm::mat4& weaponXform = player.weaponCollisionState().weaponCollisionWorld;

    // Transform a local-space point to world space
    auto toWorld = [&](const glm::vec3& local) -> glm::vec3 {
        return glm::vec3(weaponXform * glm::vec4(local, 1.0f));
    };

    // Compute collision radius from base radius * max scale axis
    auto collisionRadius = [](float r, const glm::vec3& s) -> float {
        return r * std::max({s.x, s.y, s.z});
    };

    dbg.spheres.clear();
    dbg.capsule.enabled = false;
    int sphereIdx = 0;

    // Process explicit spheres from config
    for (const auto& sc : entry->spheres) {
        if (!sc.enabled) continue;
        glm::mat4 rot = buildRotMat(sc.rotationDegrees);
        glm::mat4 scaleMat = glm::scale(glm::mat4(1.0f), sc.scale);
        glm::vec3 localPos = glm::vec3(rot * scaleMat * glm::vec4(sc.offset, 1.0f));
        glm::vec3 worldCenter = toWorld(localPos);

        WeaponColliderDebugSphere ds;
        ds.name = sc.name;
        ds.currentCenter = worldCenter;
        ds.radius = collisionRadius(sc.radius, sc.scale);
        ds.collidesWithWorld = entry->collidesWithWorld;
        ds.sourceType = WeaponColliderDebugSphere::SourceType::JsonSphere;

        // Preserve prev center if we had a sphere at the same index
        if (sphereIdx < oldCount)
            ds.previousCenter = oldPrevCenter[sphereIdx];
        else
            ds.previousCenter = worldCenter;

        ds.sweepDelta = ds.currentCenter - ds.previousCenter;
        dbg.spheres.push_back(std::move(ds));
        ++sphereIdx;
    }

    // Process capsule configs (both singular and plural): sample spheres along capsule axis
    auto processCapsule = [&](const WeaponCollisionCapsuleConfig& cc) {
        if (!cc.enabled) return;
        glm::mat4 rot = buildRotMat(cc.rotationDegrees);
        glm::mat4 scaleMat = glm::scale(glm::mat4(1.0f), cc.scale);
        glm::vec3 localStart = glm::vec3(rot * scaleMat * glm::vec4(cc.start, 1.0f));
        glm::vec3 localEnd   = glm::vec3(rot * scaleMat * glm::vec4(cc.end, 1.0f));
        glm::vec3 worldStart = toWorld(localStart);
        glm::vec3 worldEnd   = toWorld(localEnd);
        float capRadius = collisionRadius(cc.radius, cc.scale);

        // Store capsule wireframe data (first processed capsule wins)
        if (!dbg.capsule.enabled) {
            dbg.capsule.enabled = true;
            dbg.capsule.radius = capRadius;
            dbg.capsule.previousStart = dbg.capsule.currentStart;
            dbg.capsule.previousEnd   = dbg.capsule.currentEnd;
            dbg.capsule.currentStart  = worldStart;
            dbg.capsule.currentEnd    = worldEnd;
        }

        // Sample 8 spheres along capsule for collision
        constexpr int CAPSULE_SAMPLES = 8;
        for (int si = 0; si < CAPSULE_SAMPLES; ++si) {
            float t = (CAPSULE_SAMPLES > 1) ? (float)si / (float)(CAPSULE_SAMPLES - 1) : 0.5f;
            glm::vec3 curPos = worldStart + (worldEnd - worldStart) * t;

            WeaponColliderDebugSphere ds;
            ds.name = cc.name.empty() ? "capsule" : cc.name + "_" + std::to_string(si);
            ds.currentCenter = curPos;
            ds.radius = capRadius;
            ds.collidesWithWorld = entry->collidesWithWorld;
            ds.sourceType = WeaponColliderDebugSphere::SourceType::CapsuleSample;

            if (sphereIdx < oldCount)
                ds.previousCenter = oldPrevCenter[sphereIdx];
            else
                ds.previousCenter = curPos;

            ds.sweepDelta = ds.currentCenter - ds.previousCenter;
            dbg.spheres.push_back(std::move(ds));
            ++sphereIdx;
        }
    };

    // Process singular capsule (backward compat)
    processCapsule(entry->capsule);
    // Process plural capsules array
    for (const auto& cc : entry->capsules)
        processCapsule(cc);

    // Process generated spheres (sampled along start→end line)
    if (entry->generatedSpheres.enabled) {
        int count = entry->generatedSpheres.count;
        if (count < 1) count = 1;
        glm::vec3 s = entry->generatedSpheres.start;
        glm::vec3 e = entry->generatedSpheres.end;
        for (int si = 0; si < count; ++si) {
            float t = (count > 1) ? (float)si / (float)(count - 1) : 0.5f;
            glm::vec3 localPos = s + (e - s) * t;
            glm::vec3 worldCenter = toWorld(localPos);

            WeaponColliderDebugSphere ds;
            ds.name = "generated_" + std::to_string(si);
            ds.currentCenter = worldCenter;
            ds.radius = entry->generatedSpheres.radius;
            ds.collidesWithWorld = entry->collidesWithWorld;
            ds.sourceType = WeaponColliderDebugSphere::SourceType::GeneratedProbe;

            if (sphereIdx < oldCount)
                ds.previousCenter = oldPrevCenter[sphereIdx];
            else
                ds.previousCenter = worldCenter;

            ds.sweepDelta = ds.currentCenter - ds.previousCenter;
            dbg.spheres.push_back(std::move(ds));
            ++sphereIdx;
        }
    }

    int ncaps = entry->capsule.enabled ? 1 : 0;
    for (const auto& cc : entry->capsules) if (cc.enabled) ++ncaps;

    // Log per-type counts
    int jsonCount = 0, capsuleCount = 0, generatedCount = 0;
    for (const auto& s : dbg.spheres) {
        if (!s.collidesWithWorld) continue;
        switch (s.sourceType) {
            case WeaponColliderDebugSphere::SourceType::JsonSphere: ++jsonCount; break;
            case WeaponColliderDebugSphere::SourceType::CapsuleSample: ++capsuleCount; break;
            case WeaponColliderDebugSphere::SourceType::GeneratedProbe: ++generatedCount; break;
        }
    }
    if (DebugConfig::DEBUG_WEAPON_COLLISION)
        Debug::log(Debug::Category::Weapons,
            "[WEAPON COLLISION] weapon=%s json=%d capsules=%d generated=%d caps=%d source=%s",
            weaponId.c_str(), jsonCount, capsuleCount, generatedCount, ncaps, entry->source.c_str());
}
