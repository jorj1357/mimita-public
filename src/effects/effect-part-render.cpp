// 07 31 2026, 18 41
/* purpose
* Renders the EffectPartSystem effect pool (spheres, beams, boxes, decals, text).
* Owns per-effect render distance culling and distance fade for all effect types.
* Does NOT spawn effects, apply damage, or own server authority.
* Does NOT render viewmodels or run the fixed-step simulation tick.
*/
#include "effect-part.h"
#include "game/gl-resource-bridge-module.h"
#include "renderer/renderer.h"
#include "camera.h"
#include "debug/debug-visuals.h"
#include "gui/ui-system.h"
#include "gui/ui-system-internal.h"
#include "effects/hit-effects.h"
#include "config/impact-decals-config.h"
#include "config/weapon-tracers-config.h"
#include "debug/debug-log.h"
#include "config.h"
#include "debug/structured-log.h"
#include "perf/perf-spike.h"
#include "world/texture-store.h"
#include "combat/projectile-render.h"
#include "map/map-mesh-types.h"
#include "map/map_loader.h"
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/quaternion.hpp>
#include <cstring>
#include <limits>
#include <vector>
#include <unordered_map>
#include "render/render-command.h"
#include "render/world-shader.h"

namespace r = mimita::game::render;

extern Renderer* gRenderer;

namespace {

struct TexturedParticleVertex {
    glm::vec3 pos;
    glm::vec2 uv;
    glm::vec3 normal;
    glm::vec4 color;
};

struct EffectModelMesh {
    Mesh mesh;
    std::uint32_t vao = 0;
    std::uint32_t vbo = 0;
    bool attempted = false;
    bool ready = false;
};

std::unordered_map<std::string, EffectModelMesh> gEffectModels;

EffectModelMesh& effectModelFor(const std::string& path, bool normalize)
{
    const std::string cacheKey = normalize ? path + "|normalized" : path;
    EffectModelMesh& cached = gEffectModels[cacheKey];
    if (cached.attempted)
        return cached;
    cached.attempted = true;
    cached.mesh = loadGLB(path, false);
    if (cached.mesh.verts.empty()) {
        StructuredLogger::instance().writeEvent(
            StructuredCategory::Rendering, StructuredLevel::Important,
            "effect.model.load", path, "effect model load failed", 0,
            nlohmann::json{{"path", path}, {"normalized", normalize},
                           {"vertex_count", 0}, {"batch_count", 0}});
        return cached;
    }
    if (normalize) {
        glm::vec3 boundsMin(std::numeric_limits<float>::max());
        glm::vec3 boundsMax(std::numeric_limits<float>::lowest());
        for (const Vertex& vertex : cached.mesh.verts) {
            boundsMin = glm::min(boundsMin, vertex.pos);
            boundsMax = glm::max(boundsMax, vertex.pos);
        }
        const glm::vec3 size = boundsMax - boundsMin;
        const float maxExtent = std::max({size.x, size.y, size.z});
        if (maxExtent > 0.0001f) {
            const float inv = 1.0f / maxExtent;
            for (Vertex& vertex : cached.mesh.verts)
                vertex.pos *= inv;
        }
    }
    cached.vao = mimita::game::genVertexArray();
    cached.vbo = mimita::game::genBuffer();
    r::bindVertexArray(cached.vao);
    r::bindBuffer(r::BufferTarget::Array, cached.vbo);
    r::bufferData(r::BufferTarget::Array, cached.vbo, cached.mesh.verts.data(),
                  static_cast<std::uint32_t>(cached.mesh.verts.size() * sizeof(Vertex)),
                  r::BufferUsage::Static);
    r::enableVertexAttribArray(0);
    r::vertexAttribPointer(0, 3, r::VertexType::Float, false, sizeof(Vertex),
                           static_cast<std::uint32_t>(offsetof(Vertex, pos)));
    r::enableVertexAttribArray(1);
    r::vertexAttribPointer(1, 3, r::VertexType::Float, false, sizeof(Vertex),
                           static_cast<std::uint32_t>(offsetof(Vertex, normal)));
    r::enableVertexAttribArray(2);
    r::vertexAttribPointer(2, 2, r::VertexType::Float, false, sizeof(Vertex),
                           static_cast<std::uint32_t>(offsetof(Vertex, uv)));
    r::bindVertexArray(0);
    cached.ready = true;
    StructuredLogger::instance().writeEvent(
        StructuredCategory::Rendering, StructuredLevel::Important,
        "effect.model.load", path, "effect model loaded", 0,
        nlohmann::json{{"path", path}, {"normalized", normalize},
                       {"vertex_count", cached.mesh.verts.size()},
                       {"batch_count", cached.mesh.batches.size()}});
    return cached;
}

bool drawEffectModel(const Camera& camera, const EffectPart& effect,
                     float scale, const glm::vec4& color)
{
    if (effect.modelPath.empty() || !gRenderer || !r::worldShader().ensureLoaded())
        return false;
    EffectModelMesh& model = effectModelFor(effect.modelPath, effect.modelNormalize);
    if (!model.ready)
        return false;
    const glm::vec3 normal = glm::length(effect.normal) > 0.001f
        ? glm::normalize(effect.normal) : glm::vec3(0.0f, 0.0f, 1.0f);
    glm::quat orientation(1.0f, 0.0f, 0.0f, 0.0f);
    const glm::vec3 source(0.0f, 0.0f, 1.0f);
    const float alignment = glm::dot(source, normal);
    if (alignment < -0.9999f)
        orientation = glm::angleAxis(3.14159265f, glm::vec3(1.0f, 0.0f, 0.0f));
    else if (alignment < 0.9999f)
        orientation = glm::normalize(glm::quat(alignment + 1.0f, glm::cross(source, normal)));
    // Author-facing spin around the surface normal. The model is aligned so
    // local +Z is the normal, so this is a rotation about local Z.
    const float t = std::clamp(effect.lifetime / std::max(0.0001f, effect.maxLifetime),
                               0.0f, 1.0f);
    const float spinDegrees = glm::mix(effect.rotation.z, effect.endRotation.z, t);
    if (std::abs(spinDegrees) > 0.001f) {
        orientation = glm::normalize(
            orientation * glm::angleAxis(glm::radians(spinDegrees), glm::vec3(0, 0, 1)));
    }
    glm::mat4 modelMatrix = glm::translate(glm::mat4(1.0f), effect.position)
        * glm::mat4_cast(orientation)
        * glm::scale(glm::mat4(1.0f), glm::vec3(std::max(0.0001f, scale)));
    r::pushState();
    r::enable(r::Capability::DepthTest);
    r::depthMask(false);
    r::enable(r::Capability::Blend);
    r::blendFunc(r::BlendFactor::SrcAlpha, r::BlendFactor::OneMinusSrcAlpha);
    r::disable(r::Capability::CullFace);
    auto& shader = r::worldShader();
    glm::mat4 view = camera.getView();
    glm::mat4 proj = camera.getProj((float)gRenderer->sceneWidth, (float)gRenderer->sceneHeight);
    r::useProgram(shader.program());
    r::uniformMatrix4fv(shader.uniform("view"), 1, &view[0][0]);
    r::uniformMatrix4fv(shader.uniform("projection"), 1, &proj[0][0]);
    r::uniformMatrix4fv(shader.uniform("model"), 1, &modelMatrix[0][0]);
    r::uniform1i(shader.uniform("uUseColor"), 0);
    r::uniform1i(shader.uniform("uTex"), 0);
    r::uniform3f(shader.uniform("uTint"), color.x, color.y, color.z);
    r::uniform1f(shader.uniform("uAlphaCutoff"), 0.0f);
    if (shader.uniform("uOpacity") >= 0)
        r::uniform1f(shader.uniform("uOpacity"), glm::clamp(color.a, 0.0f, 1.0f));
    if (shader.uniform("uOpacityEnabled") >= 0)
        r::uniform1i(shader.uniform("uOpacityEnabled"), 1);
    // Impact effects must not be proximity-faded by the body-camera rule.
    if (shader.uniform("uCameraProximityFadeEnabled") >= 0)
        r::uniform1i(shader.uniform("uCameraProximityFadeEnabled"), 0);
    r::enable(r::Capability::DepthTest);
    r::activeTexture(0);
    const std::uint32_t overrideTexture = effect.texturePath.empty()
        ? 0u : gTextures.getPath(effect.texturePath);
    r::bindVertexArray(model.vao);
    for (const Mesh::Batch& batch : model.mesh.batches) {
        std::uint32_t tex = overrideTexture;
        if (!tex) tex = batch.texture ? batch.texture : gTextures.get("default");
        r::bindTexture(r::TextureTarget::Texture2D, tex);
        r::drawArrays(r::Primitive::Triangles,
                      static_cast<std::int32_t>(batch.first),
                      static_cast<std::int32_t>(batch.count));
    }
    r::bindVertexArray(0);
    // Uniforms are global state, not part of the GL state stack. Restore the
    // defaults so the next actor/world draw is not left semi-transparent or
    // proximity-faded by this effect.
    if (shader.uniform("uOpacityEnabled") >= 0)
        r::uniform1i(shader.uniform("uOpacityEnabled"), 0);
    if (shader.uniform("uOpacity") >= 0)
        r::uniform1f(shader.uniform("uOpacity"), 1.0f);
    if (shader.uniform("uCameraProximityFadeEnabled") >= 0)
        r::uniform1i(shader.uniform("uCameraProximityFadeEnabled"), 1);
    r::popState();
    return true;
}

void logShockwaveDraw(const EffectPart& effect, const char* renderPath,
                      float alpha, float scale, float age01)
{
    const auto logPhase = [&](const char* phase) {
        StructuredLogger::instance().writeEvent(
            StructuredCategory::Rendering, StructuredLevel::Important,
            "explosion.shockwave.draw", effect.assetId, phase, 0,
            nlohmann::json{{"phase", phase}, {"render_path", renderPath},
                           {"texture", effect.texturePath}, {"model", effect.modelPath},
                           {"alpha", alpha}, {"scale", scale}, {"age_fraction", age01},
                           {"position", nlohmann::json::array({effect.position.x,
                               effect.position.y, effect.position.z})}});
    };
    if ((effect.shockwaveRenderLogMask & 0x1u) == 0) {
        logPhase("first_draw_submitted");
        effect.shockwaveRenderLogMask |= 0x1u;
    }
    if (alpha <= 0.5f && (effect.shockwaveRenderLogMask & 0x2u) == 0) {
        logPhase("alpha_fade_visible");
        effect.shockwaveRenderLogMask |= 0x2u;
    }
}

bool drawTexturedHitParticles(const Camera& camera,
                              const std::vector<TexturedParticleVertex>& vertices,
                              const std::string& texturePath)
{
    if (vertices.empty() || texturePath.empty() || !gRenderer || !r::worldShader().ensureLoaded())
        return false;

    static std::uint32_t vao = 0;
    static std::uint32_t vbo = 0;
    if (!vao) {
        vao = mimita::game::genVertexArray();
        vbo = mimita::game::genBuffer();
    }

    const std::uint32_t texture = gTextures.getPath(texturePath);
    if (!texture)
        return false;

    auto& shader = r::worldShader();
    const glm::mat4 model(1.0f);
    const glm::mat4 view = camera.getView();
    const glm::mat4 projection = camera.getProj((float)gRenderer->sceneWidth, (float)gRenderer->sceneHeight);

    r::pushState();
    r::enable(r::Capability::DepthTest);
    r::depthMask(false);
    r::enable(r::Capability::Blend);
    r::blendFunc(r::BlendFactor::SrcAlpha, r::BlendFactor::OneMinusSrcAlpha);
    r::disable(r::Capability::CullFace);
    r::useProgram(shader.program());
    r::uniformMatrix4fv(shader.uniform("model"), 1, &model[0][0]);
    r::uniformMatrix4fv(shader.uniform("view"), 1, &view[0][0]);
    r::uniformMatrix4fv(shader.uniform("projection"), 1, &projection[0][0]);
    r::uniform1i(shader.uniform("uUseColor"), 3);
    r::uniform1i(shader.uniform("uTex"), 0);
    // The complete impact PNG uses its authored 0..1 UV range. Avatar
    // cosmetic and world texture animation state must not remap it.
    r::uniform1i(shader.uniform("uCosmeticTextureEnabled"), 0);
    r::uniform1i(shader.uniform("uTexBreatheEnabled"), 0);
    r::activeTexture(0);
    r::bindTexture(r::TextureTarget::Texture2D, texture);

    r::bindVertexArray(vao);
    r::bindBuffer(r::BufferTarget::Array, vbo);
    r::bufferData(r::BufferTarget::Array, vbo, vertices.data(),
                  static_cast<std::uint32_t>(vertices.size() * sizeof(TexturedParticleVertex)),
                  r::BufferUsage::Dynamic);
    r::vertexAttribPointer(0, 3, r::VertexType::Float, false,
                           sizeof(TexturedParticleVertex),
                           static_cast<std::uint32_t>(offsetof(TexturedParticleVertex, pos)));
    r::enableVertexAttribArray(0);
    r::vertexAttribPointer(1, 2, r::VertexType::Float, false,
                           sizeof(TexturedParticleVertex),
                           static_cast<std::uint32_t>(offsetof(TexturedParticleVertex, uv)));
    r::enableVertexAttribArray(1);
    r::vertexAttribPointer(2, 3, r::VertexType::Float, false,
                           sizeof(TexturedParticleVertex),
                           static_cast<std::uint32_t>(offsetof(TexturedParticleVertex, normal)));
    r::enableVertexAttribArray(2);
    r::vertexAttribPointer(3, 4, r::VertexType::Float, false,
                           sizeof(TexturedParticleVertex),
                           static_cast<std::uint32_t>(offsetof(TexturedParticleVertex, color)));
    r::enableVertexAttribArray(3);
    r::drawArrays(r::Primitive::Triangles, 0,
                  static_cast<std::int32_t>(vertices.size()));

    r::popState();
    return true;
}

void appendTexturedHitParticle(std::vector<TexturedParticleVertex>& vertices,
                               const Camera& camera, const EffectPart& effect,
                               float size, float alpha)
{
    const float rotation = effect.rotation.z;
    const float c = std::cos(rotation);
    const float s = std::sin(rotation);
    const glm::vec3 right = (camera.right * c + camera.up * s) * size;
    const glm::vec3 up = (-camera.right * s + camera.up * c) * size;
    const glm::vec3 normal = -camera.front;
    const glm::vec4 color{effect.color.x, effect.color.y, effect.color.z, alpha};
    const glm::vec3 bl = effect.position - right - up;
    const glm::vec3 br = effect.position + right - up;
    const glm::vec3 tr = effect.position + right + up;
    const glm::vec3 tl = effect.position - right + up;

    vertices.push_back({bl, {0.0f, 0.0f}, normal, color});
    vertices.push_back({br, {1.0f, 0.0f}, normal, color});
    vertices.push_back({tr, {1.0f, 1.0f}, normal, color});
    vertices.push_back({bl, {0.0f, 0.0f}, normal, color});
    vertices.push_back({tr, {1.0f, 1.0f}, normal, color});
    vertices.push_back({tl, {0.0f, 1.0f}, normal, color});
}

// Appends a quad from an explicit in-plane basis. Used for surface-aligned
// decals (blood splats, bullet holes, crack segments) and blood billboards.
void appendTexturedQuad(std::vector<TexturedParticleVertex>& vertices,
                        const glm::vec3& center, const glm::vec3& right,
                        const glm::vec3& up, const glm::vec4& color)
{
    const glm::vec3 normal = glm::normalize(glm::cross(right, up));
    const glm::vec3 bl = center - right - up;
    const glm::vec3 br = center + right - up;
    const glm::vec3 tr = center + right + up;
    const glm::vec3 tl = center - right + up;
    vertices.push_back({bl, {0.0f, 0.0f}, normal, color});
    vertices.push_back({br, {1.0f, 0.0f}, normal, color});
    vertices.push_back({tr, {1.0f, 1.0f}, normal, color});
    vertices.push_back({bl, {0.0f, 0.0f}, normal, color});
    vertices.push_back({tr, {1.0f, 1.0f}, normal, color});
    vertices.push_back({tl, {0.0f, 1.0f}, normal, color});
}

// Picks an in-plane tangent for a decal. Uses the decal's own axis (cracks)
// when it lies in the surface plane; otherwise derives a stable tangent.
void decalInPlaneBasis(const glm::vec3& n, const glm::vec3& hint,
                       const glm::vec3& fallbackHint,
                       glm::vec3& tangent, glm::vec3& bitangent)
{
    glm::vec3 h = hint - n * glm::dot(hint, n);
    if (glm::length(h) < 0.1f)
        h = fallbackHint - n * glm::dot(fallbackHint, n);
    if (glm::length(h) > 0.1f) {
        tangent = glm::normalize(h);
    } else {
        const glm::vec3 ref = std::fabs(n.z) < 0.9f
            ? glm::vec3(0.0f, 0.0f, 1.0f) : glm::vec3(0.0f, 1.0f, 0.0f);
        tangent = glm::normalize(glm::cross(n, ref));
    }
    bitangent = glm::normalize(glm::cross(n, tangent));
}

void appendTexturedBillboard(std::vector<TexturedParticleVertex>& vertices,
                             const Camera& camera, const glm::vec3& center,
                             float rotation, float sizeX, float sizeY,
                             const glm::vec4& color)
{
    const float c = std::cos(rotation);
    const float s = std::sin(rotation);
    const glm::vec3 right = (camera.right * c + camera.up * s) * sizeX;
    const glm::vec3 up = (-camera.right * s + camera.up * c) * sizeY;
    appendTexturedQuad(vertices, center, right, up, color);
}

} // namespace

static float damageNumberOpacity(const DamageNumberConfig& cfg, float t, float distFade)
{
    const float fadeStart = std::clamp(cfg.fadeStart, 0.0f, 1.0f);
    float fadeEnd = std::clamp(cfg.fadeEnd, 0.0f, 1.0f);
    if (fadeEnd <= fadeStart)
        fadeEnd = fadeStart + 0.001f;
    float opacity = cfg.startOpacity;
    if (t >= fadeEnd) {
        opacity = cfg.endOpacity;
    } else if (t > fadeStart) {
        const float fadeT = (t - fadeStart) / (fadeEnd - fadeStart);
        opacity = cfg.startOpacity + (cfg.endOpacity - cfg.startOpacity) * fadeT;
    }
    return std::clamp(opacity, 0.0f, 1.0f) * distFade;
}

static void drawDamageNumberText(const char* text, float x, float y, float scale,
                                 glm::vec4 color, const DamageNumberConfig& cfg)
{
    const float italic = cfg.italic ? 0.18f : 0.0f;
    if (cfg.shadowEnabled) {
        glm::vec4 shadow{cfg.outlineColor.x, cfg.outlineColor.y, cfg.outlineColor.z, color.a * 0.65f};
        uiDrawText(text, x + cfg.shadowOffset.x, y + cfg.shadowOffset.y, scale, shadow, italic);
    }

    const float outline = std::max(0.0f, cfg.outlineThickness);
    if (cfg.outlineEnabled && outline > 0.0f) {
        glm::vec4 outlineColor{cfg.outlineColor.x, cfg.outlineColor.y, cfg.outlineColor.z, color.a};
        uiDrawText(text, x - outline, y, scale, outlineColor, italic);
        uiDrawText(text, x + outline, y, scale, outlineColor, italic);
        uiDrawText(text, x, y - outline, scale, outlineColor, italic);
        uiDrawText(text, x, y + outline, scale, outlineColor, italic);
        uiDrawText(text, x - outline, y - outline, scale, outlineColor, italic);
        uiDrawText(text, x + outline, y - outline, scale, outlineColor, italic);
        uiDrawText(text, x - outline, y + outline, scale, outlineColor, italic);
        uiDrawText(text, x + outline, y + outline, scale, outlineColor, italic);
    }

    if (cfg.bold)
        uiDrawText(text, x + std::max(1.0f, scale), y, scale, color, italic);
    uiDrawText(text, x, y, scale, color, italic);
}

static void drawDebrisBatch(const Camera& camera, const EffectPart& effect, float t, float alpha)
{
    unsigned int seed = (unsigned int)(effect.position.x * 73856093)
        ^ (unsigned int)(effect.position.y * 19349663)
        ^ (unsigned int)(effect.position.z * 83492791);
    seed ^= (unsigned int)(effect.normal.x * 52711);
    float spread = effect.scale;
    float baseSpeed = effect.endScale;
    float force = glm::length(effect.velocity);
    glm::vec3 n = effect.normal;
    glm::vec3 tangent = glm::normalize(
        std::abs(n.z) < 0.9f
            ? glm::cross(n, glm::vec3(0, 0, 1))
            : glm::cross(n, glm::vec3(0, 1, 0)));
    glm::vec3 bitangent = glm::normalize(glm::cross(n, tangent));

    int count = effect.debrisCount > 0
        ? effect.debrisCount
        : (8 + (seed & 7));
    glm::vec4 color{effect.color.x, effect.color.y, effect.color.z, alpha};

    for (int i = 0; i < count; ++i) {
        unsigned int si = seed + (unsigned int)i * 769u;
        float angle = (float)(si % 6283) / 1000.0f;
        float radius = ((float)((si * 311u) % 1000) / 1000.0f) * spread;
        // Bias direction outward from surface so debris doesn't hide behind geometry
        glm::vec3 dir = n * 2.0f
            + tangent * std::cos(angle) * radius
            + bitangent * std::sin(angle) * radius;
        dir = glm::normalize(dir);
        float speed = baseSpeed + ((si * 503u) % 5001) / 1000.0f;
        glm::vec3 pos = effect.position + n * 0.03f + dir * (((si * 211u) % 51) / 1000.0f);
        pos += dir * speed * t;
        float sx = 0.04f + force * 0.04f + ((si * 313u) % 501) / 3000.0f;
        float sy = 0.04f + force * 0.04f + ((si * 317u) % 501) / 3000.0f;
        float sz = 0.04f + force * 0.04f + ((si * 331u) % 501) / 3000.0f;
        glm::vec3 rot = {
            (float)((si * 419u) % 721 - 360),
            (float)((si * 421u) % 721 - 360),
            (float)((si * 431u) % 721 - 360)
        };
        rot += effect.angularVelocity * t;
        DebugVis::drawFilledBox(camera, pos, {sx, sy, sz}, color, rot);
    }
}

void EffectPartSystem::render(const Camera& camera) const {
    if (!mEffectsEnabled) return;
    MIMITA_PERF_SCOPE("EffectPartSystem::Render");
    int tracerVisible = 0;
    int tracerCulled = 0;
    int genericEffectCulled = 0;
    static std::vector<TexturedParticleVertex> texturedHitParticles;
    texturedHitParticles.clear();
    texturedHitParticles.reserve(600);
    std::string texturedHitParticlePath;
    for (unsigned int slotIndex : mActiveSlots) {
        const EffectPart& effect = mPool[slotIndex];
        if (!effect.alive) continue;
        if (effect.lifetime < 0.0f) continue;
        if (effect.debugVisual && !DebugVis::masterEnabled()) continue;

        if (effect.replayType == "client_blood_feedback") {
            const float t = std::clamp(effect.lifetime / effect.maxLifetime, 0.0f, 1.0f);
            const float alpha = std::max(0.0f, effect.alpha * (1.0f - t));
            const glm::vec3 position = camera.pos +
                camera.right * effect.cameraOffset.x +
                camera.up * effect.cameraOffset.y +
                camera.front * effect.cameraOffset.z;
            DebugVis::drawFilledBillboard(
                camera, position, effect.scale, effect.rotation.z, 1.0f,
                glm::vec4(effect.color.x, effect.color.y, effect.color.z, alpha));
            continue;
        }

        if (effect.replayType == "debris_batch") {
            float dist = glm::length(effect.position - camera.pos);
            if (dist > 40.0f) continue;
            float distFade = (dist > 20.0f) ? (40.0f - dist) / 20.0f : 1.0f;
            float t = std::clamp(effect.lifetime / effect.maxLifetime, 0.0f, 1.0f);
            float alpha = effect.alpha * distFade * (1.0f - t);
            alpha = std::max(0.0f, alpha);
            drawDebrisBatch(camera, effect, t, alpha);
            continue;
        }

        float dist = glm::length(effect.position - camera.pos);

        // Disagreement effects use a much larger render distance so they're visible to all clients
        bool isDisagreementEffect =
            effect.replayType == "server_disagreement_pulse" ||
            effect.replayType == "server_disagreement_beam" ||
            effect.replayType == "server_disagreement_tracer" ||
            effect.replayType == "server_disagreement_text" ||
            effect.replayType == "server_disagreement_particle";

        // Explosion fireball/smoke also render at long range so the fireball is
        // visible wherever its shadow is (the shadow pass has no distance cull).
        bool isExplosionEffect =
            effect.replayType.find("_explosion_sphere") != std::string::npos ||
            effect.replayType.find("_explosion_smoke") != std::string::npos ||
            effect.replayType == "explosion_shockwave" ||
            effect.replayType == "impact_shockwave";

        float distFade;
        if (effect.replayType == "tracer")
        {
            const auto& tracerCfg = WeaponTracersConfig::instance().forWeapon(effect.assetId);
            const float renderDistance = std::max(0.0f, tracerCfg.renderDistance);
            const float fadeStart = std::max(0.0f, tracerCfg.renderFadeStartDistance);
            const float fadeEnd = std::max(
                fadeStart,
                std::min(renderDistance, tracerCfg.renderFadeEndDistance));
            if (dist > renderDistance) {
                ++tracerCulled;
                continue;
            }
            const float fadeSpan = std::max(0.001f, fadeEnd - fadeStart);
            distFade = dist > fadeStart
                ? (fadeEnd - dist) / fadeSpan : 1.0f;
        }
        else if (isDisagreementEffect)
        {
            if (dist > 200.0f) continue;
            distFade = (dist > 150.0f) ? (200.0f - dist) / 50.0f : 1.0f;
        }
        else if (isExplosionEffect)
        {
            const float cullDist = 120.0f;
            if (dist > cullDist) continue;
            distFade = (dist > cullDist * 0.5f) ? (cullDist - dist) / (cullDist * 0.5f) : 1.0f;
        }
        else
        {
            if (dist > 40.0f) {
                if (effect.replayType == "tracer")
                    ++tracerCulled;
                else
                    ++genericEffectCulled;
                continue;
            }
            distFade = (dist > 20.0f) ? (40.0f - dist) / 20.0f : 1.0f;
        }

        if (effect.replayType == "tracer")
            ++tracerVisible;

        float t = std::clamp(effect.lifetime / effect.maxLifetime, 0.0f, 1.0f);
        const bool damageNumber = effect.replayType == "damage_number" ||
                                  effect.replayType == "server_disagreement_text";
        float alpha = effect.alpha * distFade;
        if (effect.useEndAlpha || effect.replayType == "explosion_shockwave" ||
            effect.replayType == "impact_shockwave")
            alpha = glm::mix(effect.alpha, effect.endAlpha, t) * distFade;
        else if (!damageNumber && (effect.replayType != "death_ellipsoid" || HitEffects::config().deathEllipsoid.fade))
            alpha *= (1.0f - t);
        alpha = std::max(0.0f, alpha);
        float drawScale = effect.scale + (effect.endScale - effect.scale) * t;
        
        glm::vec3 displayColor = effect.color;
        if (effect.useEndColor)
            displayColor = glm::mix(effect.color, effect.endColor, t);
        if (effect.phaseColors)
        {
            const float ageTicks = effect.lifetime * 60.0f;
            if (ageTicks <= effect.phaseColorStartTicks)
            {
                const float tPhase = effect.phaseColorStartTicks > 0.0f
                    ? std::clamp(ageTicks / effect.phaseColorStartTicks, 0.0f, 1.0f)
                    : 1.0f;
                displayColor = glm::mix(effect.phaseColorStart, effect.phaseColorMiddle, tPhase);
            }
            else if (ageTicks <= effect.phaseColorMiddleTicks)
            {
                const float span = std::max(0.001f,
                    effect.phaseColorMiddleTicks - effect.phaseColorStartTicks);
                const float tPhase = std::clamp(
                    (ageTicks - effect.phaseColorStartTicks) / span, 0.0f, 1.0f);
                displayColor = glm::mix(effect.phaseColorMiddle, effect.phaseColorEnd, tPhase);
            }
            else
            {
                displayColor = effect.phaseColorEnd;
            }
        }
        glm::vec4 drawColor{displayColor.x, displayColor.y, displayColor.z, alpha};

        if (effect.replayType == "hitfx_particle" && !effect.texturePath.empty()) {
            if (!texturedHitParticlePath.empty() && texturedHitParticlePath != effect.texturePath) {
                drawTexturedHitParticles(camera, texturedHitParticles, texturedHitParticlePath);
                texturedHitParticles.clear();
            }
            texturedHitParticlePath = effect.texturePath;
            appendTexturedHitParticle(texturedHitParticles, camera, effect, drawScale, alpha);
            continue;
        }
        
        if (effect.beam) {
            // Beam width from thickness (interpolated), falling back to scale so
            // legacy spawners that only set scale still render.
            float beamWidth = effect.thickness +
                (effect.endThickness - effect.thickness) * t;
            if (beamWidth <= 0.0f)
                beamWidth = drawScale;
            DebugVis::drawFilledBeam(camera, effect.position, effect.endPosition, beamWidth, drawColor);
        }
        else if (effect.box) {
            DebugVis::drawFilledBox(camera, effect.position, effect.halfSize, drawColor, effect.rotation);
        }
        else if (effect.flatDecal) {
            DebugVis::drawFilledDecal(camera, effect.position, effect.normal, drawScale, drawColor);
        }
        else if (effect.replayType == "death_ellipsoid"
                 || effect.replayType == "freeze_trail" || effect.replayType == "down_dash") {
            glm::vec3 dir = glm::length(effect.endPosition - effect.position) > 0.001f
                ? glm::normalize(effect.endPosition - effect.position)
                : glm::vec3(1.0f, 0.0f, 0.0f);
            float len = glm::length(effect.endPosition - effect.position);
            float rad = drawScale;
            glm::vec3 scaleVec = dir * (len / std::max(rad, 0.001f)) + glm::vec3(1.0f) - dir;
            DebugVis::drawFilledSphere(camera, effect.position, rad, drawColor, scaleVec);
        }
        else if (effect.replayType == "damage_impact_sphere") {
            const auto& impact = HitEffects::config().damageImpactSphere;
            const glm::vec3 axis = glm::length(effect.endPosition - effect.position) > 0.001f
                ? glm::normalize(effect.endPosition - effect.position)
                : glm::vec3(0.0f, 0.0f, 1.0f);
            const glm::vec3 center = (effect.position + effect.endPosition) * 0.5f;
            const glm::vec3 dimensions = glm::max(impact.localDimensions, glm::vec3(0.001f));
            DebugVis::drawFilledSphereOriented(camera, center, axis, 1.0f, drawColor,
                                               dimensions * 0.5f, impact.localAxis.c_str());
        }
        else if (effect.replayType == "body_spark") {
            const auto& bcfg = HitEffects::config().bodyContactSpark;
            const glm::vec3 axis = glm::length(effect.endPosition - effect.position) > 0.001f
                ? glm::normalize(effect.endPosition - effect.position)
                : glm::vec3(0.0f, 0.0f, 1.0f);
            const glm::vec3 center = (effect.position + effect.endPosition) * 0.5f;
            const float len = glm::length(effect.endPosition - effect.position);
            const float rad = drawScale;
            glm::vec3 dims = glm::vec3(rad, rad, std::max(len, rad));
            DebugVis::drawFilledSphereOriented(camera, center, axis, 1.0f, drawColor,
                                               dims, bcfg.localAxis.c_str());
        }
        else if (effect.replayType == "replay_rocket") {
            const ProjectileVisualConfig rocketCfg =
                projectileVisualConfigForWeapon(
                    effect.assetId.empty() ? "rocket_launcher" : effect.assetId);
            const glm::vec3 direction = glm::length(effect.velocity) > 0.001f
                ? glm::normalize(effect.velocity)
                : glm::vec3(0.0f, 0.0f, 1.0f);
            const glm::vec3 sourceAxis(0.0f, 0.0f, 1.0f);
            const float alignment = glm::dot(sourceAxis, direction);
            glm::quat orientation(1.0f, 0.0f, 0.0f, 0.0f);
            if (alignment < -0.9999f)
                orientation = glm::angleAxis(3.14159265f, glm::vec3(1.0f, 0.0f, 0.0f));
            else if (alignment < 0.9999f)
                orientation = glm::normalize(glm::quat(alignment + 1.0f, glm::cross(sourceAxis, direction)));
            renderProjectile(camera, effect.position, orientation, rocketCfg);
        }
        else if (effect.replayType == "explosion_shockwave" ||
                 effect.replayType == "impact_shockwave") {
            bool drawn = false;
            const char* renderPath = "";
            if (!effect.modelPath.empty()) {
                drawn = drawEffectModel(camera, effect, drawScale, drawColor);
                renderPath = "model_mesh";
            }
            if (!drawn && !effect.texturePath.empty()) {
                const glm::vec3 n = glm::length(effect.normal) > 0.001f
                    ? glm::normalize(effect.normal) : glm::vec3(0.0f, 0.0f, 1.0f);
                const glm::vec3 tangent = glm::normalize(
                    std::fabs(n.z) < 0.99f ? glm::cross(n, glm::vec3(0.0f, 0.0f, 1.0f))
                                           : glm::cross(n, glm::vec3(1.0f, 0.0f, 0.0f)));
                const glm::vec3 bitangent = glm::normalize(glm::cross(n, tangent));
                const float angle = glm::radians(glm::mix(effect.rotation.z, effect.endRotation.z, t));
                const glm::vec3 right = tangent * std::cos(angle) + bitangent * std::sin(angle);
                const glm::vec3 up = -tangent * std::sin(angle) + bitangent * std::cos(angle);
                std::vector<TexturedParticleVertex> verts;
                appendTexturedQuad(verts, effect.position, right * drawScale, up * drawScale, drawColor);
                drawn = drawTexturedHitParticles(camera, verts, effect.texturePath);
                renderPath = "textured_quad";
            }
            if (drawn)
                logShockwaveDraw(effect, renderPath, alpha, drawScale,
                    std::clamp(effect.lifetime / std::max(0.0001f, effect.maxLifetime), 0.0f, 1.0f));
        }
        else if (!effect.billboardText) {
            if (effect.cameraOverlayWorld || effect.cameraOverlayHud)
                DebugVis::submitCameraVolumeOverlay(camera, effect.position,
                    drawScale, glm::vec4(effect.color, alpha),
                    effect.cameraOverlayHud);
            DebugVis::drawFilledSphere(camera, effect.position, drawScale, drawColor);
        }
        
        // Billboard text is rendered after uiBeginFrame() by renderText().
        if (effect.billboardText)
            continue;
        if (effect.billboardText && !effect.label.empty()) {
            // Damage numbers must never write depth (that creates invisible
            // occluding rectangles over the world) and optionally skip depth
            // testing entirely so they float on top of geometry.
            r::pushState();
            const auto& dnCfg = HitEffects::config().damageNumber;
            const std::string depthMode = damageNumber
                ? (dnCfg.occluded && dnCfg.depthMode == "always_on_top"
                       ? "occluded" : dnCfg.depthMode)
                : "always_on_top";
            const bool depthTestOn = depthMode != "always_on_top";
            const bool depthWriteOn = depthMode == "normal";
            if (depthTestOn)
                r::enable(r::Capability::DepthTest);
            else
                r::disable(r::Capability::DepthTest);
            r::depthMask(depthWriteOn);

            float x = 0.0f, y = 0.0f;
            const glm::vec3 projectPos = damageNumber
                ? effect.position
                : effect.position + glm::vec3(0, 0, 0.5f);
            bool projected = DebugVis::projectToScreen(camera, projectPos, x, y);
            if (!projected) {
                Debug::logThrottled(Debug::Category::General, "popup-project-fail", 2.0f,
                    "[DAMAGE POPUP] projectToScreen failed label=%s pos=(%.2f %.2f %.2f) camDist=%.1f\n",
                    effect.label.c_str(), effect.position.x, effect.position.y, effect.position.z,
                    glm::length(effect.position - camera.pos));
            } else if (damageNumber) {
                const auto& cfg = HitEffects::config().damageNumber;
                const float textScale = std::max(0.01f,
                    cfg.fontSize * std::max(0.0f, effect.scale + (effect.endScale - effect.scale) * t));
                const float textAlpha = damageNumberOpacity(cfg, t, distFade);
                const glm::vec3 color = (!effect.label.empty() && effect.label[0] == '+')
                    ? cfg.healingColor
                    : effect.color;
                glm::vec4 textColor{color.x, color.y, color.z, textAlpha};
                drawDamageNumberText(effect.label.c_str(),
                    x + cfg.screenOffsetX,
                    y + cfg.screenOffsetY,
                    textScale,
                    textColor,
                    cfg);
                Debug::logThrottled(Debug::Category::General, "popup-render", 1.0f,
                    "[DAMAGE POPUP] RENDER label=%s screen=(%.0f %.0f) alpha=%.2f fontSize=%.2f "
                    "worldPos=(%.2f %.2f %.2f) camDist=%.1f lifetime=%.2f/%.2f color=(%.2f %.2f %.2f)\n",
                    effect.label.c_str(), x + cfg.screenOffsetX, y + cfg.screenOffsetY,
                    textAlpha, textScale,
                    effect.position.x, effect.position.y, effect.position.z,
                    glm::length(effect.position - camera.pos),
                    effect.lifetime, effect.maxLifetime,
                    color.x, color.y, color.z);
            } else {
                // Apply upward drift: move text up over its lifetime
                float t = std::clamp(effect.lifetime / effect.maxLifetime, 0.0f, 1.0f);
                float driftPx = (1.0f - t) * 60.0f;
                glm::vec4 textColor = {effect.color.x, effect.color.y, effect.color.z, alpha};
                float fontSize = std::abs(effect.scale);
                uiDrawText(effect.label.c_str(), x, y - driftPx, fontSize, textColor);
                Debug::logThrottled(Debug::Category::General, "popup-render", 1.0f,
                    "[DAMAGE POPUP] RENDER label=%s screen=(%.0f %.0f) alpha=%.2f fontSize=%.0f "
                    "worldPos=(%.2f %.2f %.2f) camDist=%.1f lifetime=%.2f/%.2f drift=%.1f color=(%.2f %.2f %.2f)\n",
                    effect.label.c_str(), x, y - driftPx, alpha, fontSize,
                    effect.position.x, effect.position.y, effect.position.z,
                    glm::length(effect.position - camera.pos),
                    effect.lifetime, effect.maxLifetime, driftPx,
                    effect.color.x, effect.color.y, effect.color.z);
            }

            r::popState();
        }
    }

    drawTexturedHitParticles(camera, texturedHitParticles, texturedHitParticlePath);

    MIMITA_PERF_SCOPE("EffectPartSystem::Decals");
    // Flat textured decals + textured blood spray. One quad (2 triangles) per
    // decal instead of a 192-triangle cylinder, batched per texture so the
    // whole decal system stays cheap at high counts.
    const auto& decalCfg = ImpactDecalsConfig::instance().data();
    static std::vector<TexturedParticleVertex> bloodSprayVerts;
    static std::vector<TexturedParticleVertex> bloodDecalVerts;
    static std::vector<TexturedParticleVertex> holeDecalVerts;
    static std::vector<TexturedParticleVertex> crackDecalVerts;
    static std::vector<TexturedParticleVertex> explosionDecalVerts;
    bloodSprayVerts.clear();
    // rule: R-PERF-CLIENT-240-01 - static surface decals rebuild at half rate
    // and reuse cached quads; moving blood spray still updates every frame.
    static uint32_t sDecalSurfaceFrame = 0;
    const bool rebuildSurface = (sDecalSurfaceFrame++ & 1u) == 0u;
    if (rebuildSurface || !mDecalsEnabled) {
        bloodDecalVerts.clear();
        holeDecalVerts.clear();
        crackDecalVerts.clear();
        explosionDecalVerts.clear();
    }

    const std::string& bloodTexture = decalCfg.blood.texture;
    const float bloodRenderFadeStart = std::max(0.0f, decalCfg.blood.renderFadeStartDistance);
    const float bloodRenderDistance = std::max(0.0f, decalCfg.blood.renderDistance);
    const float bloodRenderFadeEnd = std::max(
        bloodRenderFadeStart,
        std::min(bloodRenderDistance, decalCfg.blood.renderFadeEndDistance));
    int bloodParticleVisible = 0;
    int bloodParticleCulled = 0;
    int bloodDecalVisible = 0;
    int bloodDecalCulled = 0;
    int worldCrackStampVisible = 0;
    float bloodSpriteAspectMin = std::numeric_limits<float>::max();
    float bloodSpriteAspectMax = 0.0f;
    float worldCrackStampAspectMin = std::numeric_limits<float>::max();
    float worldCrackStampAspectMax = 0.0f;

    { MIMITA_PERF_SCOPE("EffectPartSystem::Decals::Particles");
    for (const BloodParticle& particle : mBloodParticles) {
        const float dist = glm::length(particle.position - camera.pos);
        if (dist > bloodRenderDistance) {
            ++bloodParticleCulled;
            continue;
        }
        const float fadeSpan = std::max(0.001f, bloodRenderFadeEnd - bloodRenderFadeStart);
        const float distFade = dist > bloodRenderFadeStart
            ? (bloodRenderFadeEnd - dist) / fadeSpan : 1.0f;
        const float alpha = std::max(0.0f, particle.alpha * distFade);
        if (alpha <= 0.001f) {
            ++bloodParticleCulled;
            continue;
        }
        ++bloodParticleVisible;
        const float spriteAspect = particle.size /
            std::max(0.001f, particle.size * particle.stretch);
        bloodSpriteAspectMin = std::min(bloodSpriteAspectMin, spriteAspect);
        bloodSpriteAspectMax = std::max(bloodSpriteAspectMax, spriteAspect);
        const glm::vec4 color{particle.color.x, particle.color.y, particle.color.z, alpha};
        if (bloodTexture.empty()) {
            DebugVis::drawFilledBillboard(camera, particle.position, particle.size,
                particle.rotation, particle.stretch, color);
        } else {
            appendTexturedBillboard(bloodSprayVerts, camera, particle.position,
                particle.rotation, particle.size, particle.size * particle.stretch, color);
        }
    }
    }

    // The `decals` diagnostic switch must hide already-spawned stamps too.
    // Keep their lifetime state so turning it back on restores the same scene.
    if (mDecalsEnabled && rebuildSurface) {
    MIMITA_PERF_SCOPE("EffectPartSystem::Decals::Surface");
    for (const SurfaceDecal& decal : mSurfaceDecals) {
        const float dist = glm::length(decal.position - camera.pos);
        const auto& groupCfg = decal.kind == SurfaceDecalKind::Blood
            ? decalCfg.blood
            : (decal.kind == SurfaceDecalKind::BulletHole
                ? decalCfg.bulletHoles
                : (decal.kind == SurfaceDecalKind::ExplosionMark
                    ? decalCfg.explosionMarks : decalCfg.worldCracks));
        const float renderFadeStart = std::max(0.0f, groupCfg.renderFadeStartDistance);
        const float renderDistance = std::max(0.0f, groupCfg.renderDistance);
        const float renderFadeEnd = std::max(
            renderFadeStart,
            std::min(renderDistance, groupCfg.renderFadeEndDistance));
        if (dist > renderDistance) {
            if (decal.kind == SurfaceDecalKind::Blood)
                ++bloodDecalCulled;
            continue;
        }
        const float fadeSpan = std::max(0.001f, renderFadeEnd - renderFadeStart);
        const float distFade = dist > renderFadeStart
            ? (renderFadeEnd - dist) / fadeSpan : 1.0f;
        const float alpha = std::max(0.0f, decal.alpha * distFade);
        if (alpha <= 0.001f) {
            if (decal.kind == SurfaceDecalKind::Blood)
                ++bloodDecalCulled;
            continue;
        }
        if (decal.kind == SurfaceDecalKind::Blood)
            ++bloodDecalVisible;
        const glm::vec4 color{decal.color.x, decal.color.y, decal.color.z, alpha};
        const glm::vec3 n = glm::length(decal.normal) > 0.001f
            ? glm::normalize(decal.normal) : glm::vec3(0.0f, 0.0f, 1.0f);

        const std::string& texture = decal.kind == SurfaceDecalKind::Blood
            ? decalCfg.blood.texture
            : (decal.kind == SurfaceDecalKind::BulletHole
                ? decalCfg.bulletHoles.texture
                : (decal.kind == SurfaceDecalKind::ExplosionMark
                    ? decalCfg.explosionMarks.texture : decalCfg.worldCracks.texture));
        const float texScale = decal.kind == SurfaceDecalKind::Blood
            ? decalCfg.blood.textureScale
            : (decal.kind == SurfaceDecalKind::BulletHole
                ? decalCfg.bulletHoles.textureScale
                : (decal.kind == SurfaceDecalKind::ExplosionMark
                    ? decalCfg.explosionMarks.textureScale : decalCfg.worldCracks.textureScale));

        glm::vec3 tangent, bitangent;
        decalInPlaneBasis(n, decal.axis, glm::vec3(0.0f, 0.0f, 1.0f), tangent, bitangent);

        // Current blood, bullet-hole, and world-crack PNGs are square. Keep
        // their surface quads equal-sided; the UV range samples the whole PNG.
        const float half = std::max(0.001f, decal.radius * texScale);
        const glm::vec3 right = tangent * half;
        const glm::vec3 up = bitangent * half;
        if (gHitFxTraceEnabled && !decal.firstDrawTraced &&
            StructuredLogger::instance().shouldLog(
                StructuredCategory::Rendering, StructuredLevel::Important)) {
            decal.firstDrawTraced = true;
            StructuredLogger::instance().writeEvent(
                StructuredCategory::Rendering, StructuredLevel::Important,
                "impact_decal.render_submitted",
                "decal-" + std::to_string(decal.traceId), "first_visible_quad", 0,
                nlohmann::json{{"decal_id", decal.traceId},
                               {"kind", decal.kind == SurfaceDecalKind::Blood ? "blood" :
                                   (decal.kind == SurfaceDecalKind::BulletHole ? "bullet_hole" :
                                   (decal.kind == SurfaceDecalKind::ExplosionMark ? "explosion_mark" : "world_crack"))},
                               {"position", {decal.position.x, decal.position.y, decal.position.z}},
                               {"normal", {n.x, n.y, n.z}},
                               {"tangent", {tangent.x, tangent.y, tangent.z}},
                               {"bitangent", {bitangent.x, bitangent.y, bitangent.z}},
                               {"rotation_radians", decal.rotationRadians},
                               {"texture", texture}, {"texture_scale", texScale},
                               {"texture_loaded", !texture.empty() && gTextures.getPath(texture) != 0},
                               {"quad_width_world", 2.0f * glm::length(right)},
                               {"quad_height_world", 2.0f * glm::length(up)},
                               {"uv_range", {0.0f, 0.0f, 1.0f, 1.0f}},
                               {"stretch_mode", "uniform_surface_quad"},
                               {"base_alpha", decal.baseAlpha},
                               {"render_alpha", alpha},
                               {"color", {color.x, color.y, color.z}},
                               {"camera_distance_world", dist},
                               {"age_seconds", decal.age}},
                __FILE__, __LINE__, __FUNCTION__);
        }
        if (decal.kind == SurfaceDecalKind::Crack) {
            ++worldCrackStampVisible;
            const float aspect = glm::length(right) /
                std::max(0.001f, glm::length(up));
            worldCrackStampAspectMin = std::min(worldCrackStampAspectMin, aspect);
            worldCrackStampAspectMax = std::max(worldCrackStampAspectMax, aspect);
        }

        if (texture.empty()) {
            DebugVis::drawFilledDecal(camera, decal.position, n,
                std::max(0.001f, decal.radius), color);
            continue;
        }
        if (decal.kind == SurfaceDecalKind::Blood)
            appendTexturedQuad(bloodDecalVerts, decal.position, right, up, color);
        else if (decal.kind == SurfaceDecalKind::BulletHole)
            appendTexturedQuad(holeDecalVerts, decal.position, right, up, color);
        else if (decal.kind == SurfaceDecalKind::ExplosionMark)
            appendTexturedQuad(explosionDecalVerts, decal.position, right, up, color);
        else
            appendTexturedQuad(crackDecalVerts, decal.position, right, up, color);
    }
    }

    { MIMITA_PERF_SCOPE("EffectPartSystem::Decals::Draw");
    if (!bloodSprayVerts.empty() && !bloodTexture.empty())
        drawTexturedHitParticles(camera, bloodSprayVerts, bloodTexture);
    if (!bloodDecalVerts.empty())
        drawTexturedHitParticles(camera, bloodDecalVerts, decalCfg.blood.texture);
    if (!holeDecalVerts.empty())
        drawTexturedHitParticles(camera, holeDecalVerts, decalCfg.bulletHoles.texture);
    if (!crackDecalVerts.empty())
        drawTexturedHitParticles(camera, crackDecalVerts, decalCfg.worldCracks.texture);
    if (!explosionDecalVerts.empty())
        drawTexturedHitParticles(camera, explosionDecalVerts, decalCfg.explosionMarks.texture);
    }

    static auto lastPresentationReport = std::chrono::steady_clock::now() -
        std::chrono::seconds(2);
    const auto now = std::chrono::steady_clock::now();
    if (now - lastPresentationReport >= std::chrono::seconds(1)) {
        lastPresentationReport = now;
        auto& logger = StructuredLogger::instance();
        if (logger.shouldLog(StructuredCategory::Rendering,
                             StructuredLevel::Important)) {
            logger.writeEvent(
                StructuredCategory::Rendering, StructuredLevel::Important,
                "presentation.render_visibility", "effect-render", "distance_summary",
                0,
                nlohmann::json{
                    {"tracer_visible", tracerVisible},
                    {"tracer_culled_generic_40m", tracerCulled},
                    {"generic_effect_culled", genericEffectCulled},
                    {"blood_particle_visible", bloodParticleVisible},
                    {"blood_particle_culled", bloodParticleCulled},
                    {"blood_decal_visible", bloodDecalVisible},
                    {"blood_decal_culled", bloodDecalCulled},
                    {"blood_sprite_aspect_min", bloodParticleVisible ? bloodSpriteAspectMin : 1.0f},
                    {"blood_sprite_aspect_max", bloodParticleVisible ? bloodSpriteAspectMax : 1.0f},
                    {"world_crack_stamp_visible", worldCrackStampVisible},
                    {"world_crack_stamp_aspect_min", worldCrackStampVisible ? worldCrackStampAspectMin : 1.0f},
                    {"world_crack_stamp_aspect_max", worldCrackStampVisible ? worldCrackStampAspectMax : 1.0f},
                    {"blood_render_distance", bloodRenderDistance},
                    {"blood_fade_start", bloodRenderFadeStart},
                    {"blood_fade_end", bloodRenderFadeEnd},
                    {"camera_position", {camera.pos.x, camera.pos.y, camera.pos.z}}},
                __FILE__, __LINE__, __FUNCTION__);
        }
    }

    // Particle debug logging
    if (DebugConfig::DEBUG_BLOOD_HITS || DebugConfig::DEBUG_BLOOD_RAYS) {
        static float partTimer = 0.0f;
        partTimer -= 0.016f;
        if (partTimer <= 0.0f) {
            partTimer = 2.0f;
            int debrisCount = 0;
            for (const auto& e : mPool) {
                if (!e.alive) continue;
                if (e.replayType == "debris_block") ++debrisCount;
            }
            printf("[PARTICLE] debris=%d blood=%d decals=%zu transparentPass=1 depthWrite=0\n",
                   debrisCount, (int)mBloodParticles.size(), mSurfaceDecals.size());
        }
    }

    // Blood performance metrics
    if (DebugConfig::DEBUG_BLOOD_HITS) {
        static float bloodPerfTimer = 0.0f;
        bloodPerfTimer -= 0.016f;
        if (bloodPerfTimer <= 0.0f) {
            bloodPerfTimer = 2.0f;
            printf("[BLOOD PERF] particles=%zu decals=%zu collisionUpdates=0\n",
                   mBloodParticles.size(), mSurfaceDecals.size());
        }
    }

    if (DebugConfig::DEBUG_BLOOD_RAYS) {
        for (unsigned int i = 0; i < mBloodDebugSegmentCount; ++i) {
            const BloodDebugSegment& segment = mBloodDebugSegments[i];
            DebugVis::drawLine(
                camera,
                segment.from,
                segment.to,
                segment.hit
                    ? glm::vec4(1.0f, 0.25f, 0.05f, 1.0f)
                    : glm::vec4(0.8f, 0.02f, 0.04f, 0.85f));
        }
    }
    if (DebugConfig::DEBUG_BLOOD_HITS) {
        for (unsigned int i = 0; i < mBloodDebugSegmentCount; ++i) {
            const BloodDebugSegment& segment = mBloodDebugSegments[i];
            if (!segment.hit)
                continue;
            DebugVis::drawPointCross(camera, segment.to, 0.12f, {1.0f, 1.0f, 0.0f, 1.0f});
            DebugVis::drawLine(
                camera,
                segment.to,
                segment.to + segment.normal * 0.5f,
                {0.2f, 1.0f, 0.2f, 1.0f});
        }
    }

    if (DebugConfig::DEBUG_DEBRIS) {
        int debrisCount = 0;
        glm::vec3 centroid{0.0f};
        for (const auto& effect : mPool) {
            if (!effect.alive || !effect.box)
                continue;
            centroid += effect.position;
            ++debrisCount;
            float velLen = glm::length(effect.velocity);
            if (velLen > 0.01f) {
                DebugVis::drawLine(
                    camera,
                    effect.position,
                    effect.position + glm::normalize(effect.velocity) * std::min(velLen * 0.15f, 2.0f),
                    {1.0f, 0.9f, 0.0f, 0.85f});
            }
            DebugVis::drawPointCross(camera, effect.position, 0.04f, {1.0f, 0.6f, 0.0f, 0.8f});
        }
        if (debrisCount > 0) {
            centroid /= (float)debrisCount;
            char dbgLabel[64];
            snprintf(dbgLabel, sizeof(dbgLabel), "debris:%d", debrisCount);
            DebugVis::drawWorldLabel(centroid + glm::vec3(0, 0, 0.3f), dbgLabel, {1.0f, 0.9f, 0.0f, 1.0f});
        }
    }
}

void EffectPartSystem::renderText(const Camera& camera) const {
    if (!mEffectsEnabled) return;
    for (unsigned int slotIndex : mActiveSlots) {
        const EffectPart& effect = mPool[slotIndex];
        if (!effect.alive || effect.lifetime < 0.0f || !effect.billboardText || effect.label.empty())
            continue;
        if (effect.debugVisual && !DebugVis::masterEnabled()) continue;

        const float dist = glm::length(effect.position - camera.pos);
        const bool damageNumber = effect.replayType == "damage_number" ||
                                  effect.replayType == "server_disagreement_text";
        const float cullDist = damageNumber ? (effect.replayType == "server_disagreement_text" ? 200.0f : 40.0f) : 40.0f;
        if (dist > cullDist) continue;
        const float fadeStart = damageNumber && effect.replayType == "server_disagreement_text" ? 150.0f : 20.0f;
        const float distFade = dist > fadeStart ? (cullDist - dist) / (cullDist - fadeStart) : 1.0f;
        const float t = std::clamp(effect.lifetime / effect.maxLifetime, 0.0f, 1.0f);

        r::pushState();
        const auto& dnCfg = HitEffects::config().damageNumber;
        const std::string depthMode = damageNumber
            ? (dnCfg.occluded && dnCfg.depthMode == "always_on_top" ? "occluded" : dnCfg.depthMode)
            : "always_on_top";
        if (depthMode != "always_on_top") r::enable(r::Capability::DepthTest); else r::disable(r::Capability::DepthTest);
        r::depthMask(depthMode == "normal");

        float x = 0.0f, y = 0.0f;
        const glm::vec3 projectPos = damageNumber ? effect.position : effect.position + glm::vec3(0, 0, 0.5f);
        if (DebugVis::projectToScreen(camera, projectPos, x, y)) {
            if (damageNumber) {
                const auto& cfg = HitEffects::config().damageNumber;
                const float textScale = std::max(0.01f, cfg.fontSize * std::max(0.0f, effect.scale + (effect.endScale - effect.scale) * t));
                const float textAlpha = damageNumberOpacity(cfg, t, distFade);
                const glm::vec3 color = effect.label[0] == '+' ? cfg.healingColor : effect.color;
                drawDamageNumberText(effect.label.c_str(), x + cfg.screenOffsetX, y + cfg.screenOffsetY,
                                     textScale, {color.x, color.y, color.z, textAlpha}, cfg);
            } else {
                const float driftPx = (1.0f - t) * 60.0f;
                uiDrawText(effect.label.c_str(), x, y - driftPx, std::abs(effect.scale),
                           {effect.color.x, effect.color.y, effect.color.z, effect.alpha * distFade * (1.0f - t)});
            }
        }
        r::popState();
    }
}
