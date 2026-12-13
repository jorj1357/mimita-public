// 07 31 2026, 14 50
// Owner spec: docs/specs/effects/effects.md#R-HITFX-IMPACT-TICK-01
/* purpose
* Declares the EffectPart particle/effect pool and the EffectPartSystem spawn API.
* Owns effect spawn helpers for tracers, muzzle flashes, impacts, debris, and tick spheres.
* Does NOT own server weapon authority, packet send/receive, or damage validation.
* Does NOT render effects or run the fixed-step simulation tick.
*/
#pragma once

#include <array>
#include <cstdint>
#include <glm/glm.hpp>
#include <string>
#include <vector>

struct EffectPart
{
    glm::vec3 position{0.0f};
    glm::vec3 color{1.0f, 1.0f, 1.0f};
    // Optional second color for effects that interpolate color over lifetime.
    glm::vec3 endColor{1.0f, 1.0f, 1.0f};
    bool useEndColor = false;
    glm::vec3 velocity{0.0f};
    glm::vec3 normal{0.0f, 0.0f, 1.0f};
    glm::vec3 rotation{0.0f};
    glm::vec3 endRotation{0.0f};
    glm::vec3 angularVelocity{0.0f};
    glm::vec3 endPosition{0.0f};
    glm::vec3 halfSize{0.1f};
    float lifetime = 0.0f;
    float maxLifetime = 1.0f;
    std::string label;
    std::string replayType = "effect";
    std::string texturePath;
    std::string modelPath;
    // When true, the loaded model is normalized so its largest extent is 1.0.
    // Impact shockwave models are authored at arbitrary scale; gameplay JSON
    // then expresses scale in meters instead of model units.
    bool modelNormalize = false;
    std::string materialName;
    std::string assetId;
    bool billboardText = true;
    float scale = 1.0f;
    float endScale = 1.0f;
    float alpha = 1.0f;
    float endAlpha = 1.0f;
    // When true, alpha interpolates linearly from alpha to endAlpha over the
    // effect lifetime. Legacy effects keep their age-based fade otherwise.
    bool useEndAlpha = false;
    // Camera-inside volume overlay submission for translucent spheres.
    bool cameraOverlayWorld = false;
    bool cameraOverlayHud = false;
    // Optional age-based color cycle for lightweight client-only trails.
    // The values are expressed in 60 Hz ticks so the visual is predictable.
    bool phaseColors = false;
    glm::vec3 phaseColorStart{1.0f};
    glm::vec3 phaseColorMiddle{1.0f, 0.45f, 0.05f};
    glm::vec3 phaseColorEnd{0.8f, 0.02f, 0.0f};
    float phaseColorStartTicks = 1.0f;
    float phaseColorMiddleTicks = 5.0f;
    float gravity = 0.0f;
    float drag = 0.0f;
    float thickness = 0.0f;
    float endThickness = 0.0f;
    std::string sourceActorId;
    std::string targetActorId;
    unsigned int ownerId = 0;
    bool affectedByGravity = false;
    bool sticky = false;
    bool flatDecal = false;
    bool debugVisual = false;
    bool alive = false;
    bool beam = false;
    bool box = false;
    bool cameraLocked = false;
    // Bit 0/1 mark the first successful shockwave draw and its first alpha-fade draw.
    mutable std::uint8_t shockwaveRenderLogMask = 0;
    glm::vec3 cameraOffset{0.0f};
    // Config-driven debris chunk count for debris_batch effects (0 = use default).
    int debrisCount = 0;

    void resetStrings() {
        label.clear();
        replayType = "effect";
        texturePath.clear();
        modelPath.clear();
        materialName.clear();
        assetId.clear();
        sourceActorId.clear();
        targetActorId.clear();
    }
};

struct BloodParticle
{
    glm::vec3 position{0.0f};
    glm::vec3 velocity{0.0f};
    glm::vec3 color{0.92f, 0.015f, 0.025f};
    float size = 0.05f;
    float age = 0.0f;
    float lifetime = 0.5f;
    float gravity = 2.5f;
    float alpha = 1.0f;
    float rotation = 0.0f;
    float stretch = 1.0f;
};

enum class SurfaceDecalKind { Blood, BulletHole, Crack, ExplosionMark };

struct SurfaceDecal
{
    uint64_t traceId = 0;
    mutable bool firstDrawTraced = false;
    glm::vec3 position{0.0f};
    glm::vec3 normal{0.0f, 0.0f, 1.0f};
    glm::vec3 axis{0.0f, 0.0f, 1.0f};
    glm::vec3 color{0.75f, 0.01f, 0.02f};
    SurfaceDecalKind kind = SurfaceDecalKind::Blood;
    float radius = 0.025f;
    float height = 0.05f;
    float age = 0.0f;
    float lifetime = 30.0f;
    float fadeTime = 5.0f;
    float alpha = 1.0f;
    float baseAlpha = 1.0f;
    float rotationRadians = 0.0f;
    glm::vec3 colorStart{0.75f, 0.01f, 0.02f};
    glm::vec3 colorEnd{0.18f, 0.0f, 0.0f};
    float darkenStartSeconds = 1.0f;
    float darkenEndSeconds = 12.0f;
    bool darkenOverLifetime = false;
};

class EffectPartSystem
{
public:
    static EffectPartSystem& instance();
    
    void init();
    void update(float dt);
    void render(const class Camera& camera) const;
    void renderText(const class Camera& camera) const;
    
    EffectPart* spawn(const EffectPart& effect);
    EffectPart* spawnFootstep(glm::vec3 position, float sizeScale = 1.0f);
    EffectPart* spawnDash(glm::vec3 position, float sizeScale = 1.0f);
    EffectPart* spawnPerfectDash(glm::vec3 position, float sizeScale = 1.0f);
    EffectPart* spawnFreeze(glm::vec3 position, float freezeDuration);
    EffectPart* spawnImpact(glm::vec3 position, glm::vec3 color, const char* label);
    EffectPart* spawnDamage(glm::vec3 position, const std::string& victim, int damage,
                            bool percent = false);
    EffectPart* spawnDamageImpactSphere(glm::vec3 position, glm::vec3 direction, const std::string& victim);
    void spawnBloodEffect(glm::vec3 hitPoint, glm::vec3 sprayDirection, float damage,
                          const std::string& sourceActorId, const std::string& targetActorId,
                          float directness = 1.0f, float hitDistance = -1.0f,
                          float amountScale = 1.0f, float lifetimeScale = 1.0f);
    void spawnGoreEffect(glm::vec3 hitPoint, glm::vec3 direction, glm::vec3 normal,
                         float damage, float contactForce,
                         const std::string& bodyPart, int partHealthAfter,
                         bool partDestroyed, const std::string& targetActorId);
    void spawnClientBloodFeedback(int damage, float force);
    EffectPart* spawnEntityImpact(glm::vec3 position, glm::vec3 normal,
                                  const std::string& sourceActorId, const std::string& targetActorId,
                                  float sizeScale = 1.0f);
    EffectPart* spawnWorldImpact(glm::vec3 position, glm::vec3 normal, float sizeScale = 1.0f, glm::vec3 direction = {}, float lifetimeScale = 1.0f);
    EffectPart* spawnMuzzleFlash(glm::vec3 position, const std::string& sourceActorId = {}, float sizeScale = 1.0f, const std::string& weaponId = {}, bool spawnVisual = true, bool spawnLighting = true);
    EffectPart* spawnTracer(glm::vec3 start, glm::vec3 end, const std::string& sourceActorId = {}, float sizeScale = 1.0f, const std::string& weaponId = {});
    EffectPart* spawnBulletImpact(glm::vec3 position, glm::vec3 normal, float sizeScale = 1.0f, float lifetimeScale = 1.0f, float alphaScale = 1.0f);
    bool spawnExplosionMark(glm::vec3 position, glm::vec3 normal, float sizeScale = 1.0f);
    void spawnWorldCracks(glm::vec3 position, glm::vec3 normal,
                          const glm::vec3& direction = glm::vec3(0.0f),
                          float sizeScale = 1.0f, float lifetimeScale = 1.0f,
                          float alphaScale = 1.0f);
    EffectPart* spawnImpactSphereTick(glm::vec3 position, glm::vec3 color, float radius = 0.15f,
                                      bool configDriven = false);
    // Spawn an impact tick using the configured color/radius from hitfx.json.
    EffectPart* spawnImpactSphereTickCfg(glm::vec3 position);
    EffectPart* spawnDeathEllipsoid(glm::vec3 position, glm::vec3 direction, float length = 8.0f,
                                    float radius = 1.5f, float lifetime = 3.0f, float sizeScale = 1.0f);
    EffectPart* spawnFreezeTrail(glm::vec3 position);
    EffectPart* spawnDownDash(glm::vec3 position);
    void spawnWorldDebris(glm::vec3 position, glm::vec3 normal, float force = 1.0f, float sizeScale = 1.0f);
    void queueWorldHit(glm::vec3 position, glm::vec3 normal, glm::vec3 direction,
                       float debrisForce, const std::string& attacker,
                       const std::string& weaponSource);
    void drainPendingWorldHits(int maxCount);
    void destroyOwner(unsigned int ownerId);
    EffectPart* spawnCustom(glm::vec3 position, glm::vec3 color, float lifetime, const char* label);
    EffectPart* spawnBodyContactSpark(glm::vec3 playerPos, glm::vec3 contactPoint, glm::vec3 velocity, float partRadius);
    
    void setWorld(const class World& world) { mWorld = &world; }
    void clear();

    // ── Per-frame caps and toggles ───────────────────────
    void beginFrame();  // call at start of engineTick to reset per-frame counters
    void setDecalsEnabled(bool v) { mDecalsEnabled = v; }
    void setEffectsEnabled(bool v) { mEffectsEnabled = v; }
    void setSpawnCap(int v) { mSpawnCap = v; }
    void setDecalCap(int v) { mDecalCap = v; }
    void setParticleCap(int v) { mParticleCap = v; }
    bool decalsEnabled() const { return mDecalsEnabled; }
    bool effectsEnabled() const { return mEffectsEnabled; }
    int spawnCap() const { return mSpawnCap; }
    int decalCap() const { return mDecalCap; }
    int spawnFrameCount() const { return mSpawnFrameCount; }

    unsigned int activeCount() const { return mActiveCount; }

    // Legacy API for code that still uses getEffects()
    const EffectPart* poolData() const { return mPool.data(); }

    struct PartSnapshot {
        glm::vec3 position;
        float scale;
        float alpha;
    };
    int collectAlive(PartSnapshot* out, int maxCount, float minAlpha) const;

private:
    EffectPartSystem() { mActiveSlotPositions.fill(-1); }

    void updateBloodParticles(float dt);
    void updateSurfaceDecals(float dt);
    void updatePendingBloodDecals(float dt);
    void processDeferredBloodDecals();
    void pushSurfaceDecal(const SurfaceDecal& decal, int maxCount,
                          const char* reason,
                          const std::string& sourceActorId = {},
                          const std::string& targetActorId = {});
    void spawnBloodSurfaceDecals(const glm::vec3& hitPoint,
                                 const glm::vec3& forward,
                                 const glm::vec3& tangent,
                                 const glm::vec3& bitangent,
                                 float damageScale,
                                 float force,
                                 const std::string& sourceActorId,
                                 const std::string& targetActorId,
                                 float amountScale = 1.0f,
                                 float lifetimeScale = 1.0f);

    static constexpr unsigned int POOL_SIZE = 4096;
    static constexpr unsigned int MAX_BLOOD_PARTICLES = 2048;

    void addActiveSlot(unsigned int idx)
    {
        if (idx >= POOL_SIZE || mActiveSlotPositions[idx] >= 0)
            return;
        mActiveSlotPositions[idx] = static_cast<int>(mActiveSlots.size());
        mActiveSlots.push_back(idx);
    }

    void removeActiveSlot(unsigned int idx)
    {
        if (idx >= POOL_SIZE)
            return;
        const int pos = mActiveSlotPositions[idx];
        if (pos < 0)
            return;
        const unsigned int last = mActiveSlots.back();
        mActiveSlots[static_cast<size_t>(pos)] = last;
        mActiveSlotPositions[last] = pos;
        mActiveSlots.pop_back();
        mActiveSlotPositions[idx] = -1;
    }
    static constexpr unsigned int MAX_BLOOD_DEBUG_SEGMENTS = 256;
    static constexpr int DEFAULT_SPAWN_CAP = 64;
    static constexpr int DEFAULT_SOUND_CAP = 8;
    static constexpr int DEFAULT_DECAL_CAP = 128;
    static constexpr int DEFAULT_PARTICLE_CAP = 128;

    struct BloodDebugSegment {
        glm::vec3 from{0.0f};
        glm::vec3 to{0.0f};
        glm::vec3 normal{0.0f};
        bool hit = false;
    };

    struct PendingWorldHit {
        glm::vec3 position;
        glm::vec3 normal;
        glm::vec3 direction;
        float debrisForce = 1.0f;
        std::string attacker;
        std::string weaponSource;
    };
    static constexpr int MAX_PENDING_HITS = 16;
    PendingWorldHit mPendingHits[MAX_PENDING_HITS];
    int mPendingHead = 0;
    int mPendingTail = 0;

    const class World* mWorld = nullptr;
    std::array<EffectPart, POOL_SIZE> mPool{};
    std::vector<int> mFreeSlots;
    // Compact list of live pool slots so per-frame update and render loops scale
    // with active effects instead of scanning all 4096 slots.
    std::vector<unsigned int> mActiveSlots;
    std::array<int, POOL_SIZE> mActiveSlotPositions{};
    std::vector<BloodParticle> mBloodParticles;
    std::vector<SurfaceDecal> mSurfaceDecals;
    struct PendingBloodDecal { SurfaceDecal decal; int ageTicks = 0; };
    std::vector<PendingBloodDecal> mPendingBloodDecals;

    // Ray-budget deferred decal requests: stores raw trace data, ray-traced 2 per frame
    struct BloodDecalRequest {
        glm::vec3 hitPoint{0.0f};
        glm::vec3 forward{0.0f};
        glm::vec3 tangent{0.0f};
        glm::vec3 bitangent{0.0f};
        float damageScale = 1.0f;
        float force = 1.0f;
        float radiusScale = 1.0f;
        float lifetimeScale = 1.0f;
        std::string sourceActorId;
        std::string targetActorId;
    };
    std::vector<BloodDecalRequest> mBloodDecalRequests;
    std::array<BloodDebugSegment, MAX_BLOOD_DEBUG_SEGMENTS> mBloodDebugSegments{};
    unsigned int mActiveCount = 0;
    unsigned int mBloodDebugSegmentCount = 0;
    unsigned int mSpawnCursor = 0;

    // ── Per-frame caps and toggles ───────────────────────
    int mSpawnFrameCount = 0;
    bool mDecalsEnabled = true;
    bool mEffectsEnabled = true;
    int mSpawnCap = DEFAULT_SPAWN_CAP;
    int mDecalCap = DEFAULT_DECAL_CAP;
    int mParticleCap = DEFAULT_PARTICLE_CAP;
    int mDecalWriteIdx = 0;
};
