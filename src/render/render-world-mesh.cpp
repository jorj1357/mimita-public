// Behavior rule R-OVERLAY-VISIBILITY-01 / issue-848a5ba01470
#include "physics/config.h"
#include "map/map-mesh-types.h"
#include "render-world.h"
#include "game/gl-resource-bridge-module.h"
#include "render/render-command.h"
#include "render/world-shader.h"

#include <algorithm>
#include <cstddef>
#include <cmath>
#include <limits>
#include <utility>
#include <vector>

#include <glm/glm.hpp>

#include "camera.h"
#include "debug/debug-visuals.h"
#include "debug/debug-log.h"
#include "debug/structured-log.h"
#include "renderer/renderer.h"
#include "map/map_common.h"
#include "world/world.h"
#include "world/world-render.h"
#include "map/map-glb-authored.h"
#include "render/lighting-config.h"
#include "render/environment-runtime.h"
#include "config/camera-config.h"
#include "mapeditor/map-editor.h"
#include "render/camera-world-occlusion.h"
#include "render/dynamic-light.h"
#include "effects/zombie-tower-effects.h"
#include "gamemode/disaster-environment.h"
#include "gamemode/gamemode.h"
#include "network/community-match-client.h"
#include "shadow/shadow-config.h"
#include "shadow/shadow-render.h"
#include "debug/debug-diag.h"
#include "world/texture-store.h"
#include "perf/perf.h"
#include "perf/perf-spike.h"

extern Renderer* gRenderer;
extern TextureStore gTextures;

namespace r = mimita::game::render;

std::uint32_t gVao = 0;
std::uint32_t gVbo = 0;

size_t gBuiltVertCount = (size_t)-1;
size_t gBuiltBatchCount = (size_t)-1;
std::uint64_t gBuiltRevision = (std::uint64_t)-1;

namespace {

// R-WORLD-OPACITY-01: alpha within one 8-bit step of full is visually opaque.
constexpr float kOpaqueAlphaThreshold = 1.0f - 1.0f / 255.0f;

bool isTransparentWorldBatch(const Mesh::Batch& batch)
{
    return batch.opacity < kOpaqueAlphaThreshold ||
           batch.tint.a < kOpaqueAlphaThreshold;
}

void setInt(r::WorldShader& shader, const char* name, int v)
{
    r::uniform1i(shader.uniform(name), v);
}

void setFloat(r::WorldShader& shader, const char* name, float v)
{
    r::uniform1f(shader.uniform(name), v);
}

void setVec3(r::WorldShader& shader, const char* name, glm::vec3 v)
{
    r::uniform3f(shader.uniform(name), v.x, v.y, v.z);
}

void setMat4(r::WorldShader& shader, const char* name, const glm::mat4& m)
{
    r::uniformMatrix4fv(shader.uniform(name), 1, &m[0][0]);
}

} // anonymous namespace

void uploadMeshIfNeeded(const World& world)
{
    const Mesh& mesh = world.render().mesh;
    if (mesh.verts.empty()) return;

    if (mesh.verts.size() == gBuiltVertCount &&
        mesh.batches.size() == gBuiltBatchCount &&
        world.render().renderRevision == gBuiltRevision)
        return;

    MIMITA_PERF_SCOPE("Rendering::World::MeshUpload");
    if (!gVao) {
        gVao = mimita::game::genVertexArray();
        gVbo = mimita::game::genBuffer();
    }

    r::bindVertexArray(gVao);
    r::bindBuffer(r::BufferTarget::Array, gVbo);
    r::bufferData(r::BufferTarget::Array, gVbo, mesh.verts.data(),
                  static_cast<std::uint32_t>(mesh.verts.size() * sizeof(Vertex)),
                  r::BufferUsage::Static);

    r::enableVertexAttribArray(0);
    r::vertexAttribPointer(0, 3, r::VertexType::Float, false, sizeof(Vertex),
                           static_cast<std::uint32_t>(offsetof(Vertex, pos)));
    r::enableVertexAttribArray(1);
    r::vertexAttribPointer(1, 2, r::VertexType::Float, false, sizeof(Vertex),
                           static_cast<std::uint32_t>(offsetof(Vertex, uv)));
    r::enableVertexAttribArray(2);
    r::vertexAttribPointer(2, 3, r::VertexType::Float, false, sizeof(Vertex),
                           static_cast<std::uint32_t>(offsetof(Vertex, normal)));

    r::bindBuffer(r::BufferTarget::Array, 0);
    r::bindVertexArray(0);

    gBuiltVertCount = mesh.verts.size();
    gBuiltBatchCount = mesh.batches.size();
    gBuiltRevision = world.render().renderRevision;

    StructuredLogger::instance().writeEvent(
        StructuredCategory::Rendering, StructuredLevel::Important,
        "world-render.mesh-upload", "world",
        "world mesh uploaded to GPU after render revision change", 0,
        nlohmann::json{{"render_revision", world.render().renderRevision},
                       {"vertex_count", mesh.verts.size()},
                       {"batch_count", mesh.batches.size()}},
        __FILE__, __LINE__, __FUNCTION__);

}

static bool gTexBreatheEnabled = false;
static float gTexBreatheOriginalTime = 0.0f;
static float gTexBreatheElapsed = 0.0f;
static bool gTexBreatheRestoring = false;
static float gTexBreatheRestoreElapsed = 0.0f;
static constexpr float TEXBREATHE_RESTORE_DURATION = 1.0f;

void setTexBreatheEnabled(bool enabled)
{
    if (enabled == gTexBreatheEnabled) return;
    if (enabled && !gTexBreatheEnabled) {
        gTexBreatheEnabled = true;
        gTexBreatheElapsed = 0.0f;
        gTexBreatheRestoring = false;
        Debug::log(Debug::Category::General, "[TEXBREATHE] enabled=1\n");
    } else if (!enabled && gTexBreatheEnabled) {
        gTexBreatheEnabled = false;
        gTexBreatheRestoring = true;
        gTexBreatheRestoreElapsed = 0.0f;
        Debug::log(Debug::Category::General, "[TEXBREATHE] disabled restoringOriginalValues\n");
    }
}

bool texBreatheEnabled() { return gTexBreatheEnabled || gTexBreatheRestoring; }

void setUniforms(r::WorldShader& shader, const glm::vec3& cameraPos)
{
    MIMITA_PERF_SCOPE("Rendering::World::UniformSetup");
    const auto& cfg = LightingConfig::instance();
    const auto& scfg = ShadowConfig::instance();

    setInt(shader, "uUseColor", worldSolidRedDebug() ? 1 : 0);
    if (worldSolidRedDebug())
        r::uniform4f(shader.uniform("uColor"), 1.0f, 0.0f, 1.0f, 1.0f);
    double now = glfwGetTime();
    if (gTexBreatheRestoring) {
        gTexBreatheRestoreElapsed += 0.016f; // approximate dt
        float t = std::clamp(gTexBreatheRestoreElapsed / TEXBREATHE_RESTORE_DURATION, 0.0f, 1.0f);
        t = t * t * (3.0f - 2.0f * t);
        setFloat(shader, "uTexBreatheTime", gTexBreatheElapsed * (1.0f - t));
        if (gTexBreatheRestoreElapsed >= TEXBREATHE_RESTORE_DURATION) {
            gTexBreatheRestoring = false;
            Debug::log(Debug::Category::General, "[TEXBREATHE] restoreComplete\n");
        }
    }
    if (gTexBreatheEnabled) {
        gTexBreatheElapsed += 0.016f;
        setFloat(shader, "uTexBreatheTime", gTexBreatheElapsed);
    }
    setInt(shader, "uTexBreatheEnabled", (gTexBreatheEnabled || gTexBreatheRestoring) ? 1 : 0);
    setFloat(shader, "uTime", (float)now);
    setInt(shader, "uTex", 0);
    setInt(shader, "uDebugView", DebugVis::shaderDebugView());

    setVec3(shader, "uTint", glm::vec3(1.0f));
    const CameraConfigData cameraConfig = CamConfig::instance().effectiveData();
    // R-WORLD-OPACITY-01: authoring disables camera proximity fade for every
    // world-shader caller (base mesh, streamed chunks, destructibles, physics).
    const bool editorWorldView = MapEditor::instance().active();
    setInt(shader, "uCameraProximityFadeEnabled",
           (!editorWorldView && cameraConfig.proximityFadeEnabled) ? 1 : 0);
    setFloat(shader, "uCameraProximityFadeStart",
             cameraConfig.proximityFadeStartDistanceMeters);
    setFloat(shader, "uCameraProximityFadeEnd",
             cameraConfig.proximityFadeEndDistanceMeters);
    // Default off for every non-world draw. renderWorldMeshBatches enables it
    // only for the opaque world pass, so cars, balls, players, and effects can
    // never be faded by camera occlusion.
    setInt(shader, "uCameraOcclusionEnabled", 0);
    setInt(shader, "uCameraOcclusionTargetCount", 0);
    setVec3(shader, "uCameraPos", cameraPos);
    setVec3(shader, "uLightDir", cfg.lightDir());
    setFloat(shader, "uAmbientStrength", cfg.ambientStrength());
    // Only an authored map environment tints ambient light; every other path
    // keeps the neutral white tint so the shipped look is unchanged.
    const auto& resolvedEnv = r::EnvironmentRuntime::instance().resolved();
    const glm::vec3 ambientTint = (cfg.authoredActive() && resolvedEnv.authored)
        ? resolvedEnv.ambientTint : glm::vec3(1.0f);
    setVec3(shader, "uAmbientColor", ambientTint);
    setFloat(shader, "uDiffuseStrength", cfg.diffuseStrength());
    setFloat(shader, "uEdgeDarkness", cfg.edgeDarkness());
    setFloat(shader, "uEdgeWidth", cfg.edgeWidth());
    setFloat(shader, "uAODarkness", cfg.aoDarkness());
    setFloat(shader, "uAOContrast", cfg.aoContrast());
    setFloat(shader, "uTextureContrast", cfg.textureContrast());
    setFloat(shader, "uTextureBrightness", cfg.textureBrightness());

    const Gamemode& mode = GamemodeRegistry::instance().get(
        MimitaNet::CommunityMatchClient::instance().mode());
    // A map-authored environment owns fog when it exists; otherwise the
    // existing Zombie Tower / gamemode fog path is unchanged.
    const bool mapEnvironment = cfg.authoredActive();
    const bool zombieFog = !mapEnvironment &&
        ZombieTowerEffects::instance().enabled() &&
        ZombieTowerEffects::instance().fogEnabled() && cfg.fogEnabled();
    const bool worldFog = !mapEnvironment && mode.features.fog;
    const bool fogEnabled = mapEnvironment
        ? cfg.fogEnabled()
        : (zombieFog || worldFog);
    setInt(shader, "uFogEnabled", fogEnabled ? 1 : 0);
    if (fogEnabled) {
        glm::vec3 fogColor = cfg.fogColor();
        float fogStart = 0.0f;
        float fogEnd = 0.0f;
        float fogDensity = cfg.fogDensity();
        if (!mapEnvironment && worldFog) {
            fogColor = mode.worldStreaming.fogColor;
            fogStart = mode.worldStreaming.fogStartM;
            fogEnd = mode.worldStreaming.fogEndM;
        } else if (mapEnvironment) {
            fogStart = cfg.fogStartM();
            fogEnd = cfg.fogEndM();
        }
        setVec3(shader, "uFogColor", fogColor);
        setFloat(shader, "uFogDensity", fogDensity);
        setFloat(shader, "uFogStart", fogStart);
        setFloat(shader, "uFogEnd", fogEnd);
        setVec3(shader, "uCameraPos", cameraPos);
    }
    // A per-disaster environment override (Jason fog) wins over the map/mode
    // fog while it is active, then releases back to the normal path.
    if (DisasterEnvironment::instance().overrideActive()) {
        setInt(shader, "uFogEnabled", 1);
        setVec3(shader, "uFogColor", DisasterEnvironment::instance().fogColor());
        setFloat(shader, "uFogDensity", 0.0f);
        setFloat(shader, "uFogStart", DisasterEnvironment::instance().fogStartM());
        setFloat(shader, "uFogEnd", DisasterEnvironment::instance().fogEndM());
        setVec3(shader, "uCameraPos", cameraPos);
    }

    // Reset avatar-only uniforms leaked from previous frame's player/cosmetic rendering.
    // These are neutral defaults that have no effect on world appearance.
    if (shader.uniform("uAlphaCutoff") >= 0)
        setFloat(shader, "uAlphaCutoff", 0.0f);
    if (shader.uniform("uCosmeticTextureEnabled") >= 0)
        setInt(shader, "uCosmeticTextureEnabled", 0);
    if (shader.uniform("uCosmeticBrightness") >= 0)
        setFloat(shader, "uCosmeticBrightness", 1.0f);
    if (shader.uniform("uCosmeticOpacity") >= 0)
        setFloat(shader, "uCosmeticOpacity", 1.0f);

    // Dynamic point lights
    const auto& dlmgr = DynamicLightManager::instance();
    DynamicLightManager::SubmitResult dlights = dlmgr.submitToShader(cameraPos, DynamicLightManager::MAX_SUBMIT);
    setInt(shader, "uDynamicLightCount", dlights.count);
    if (dlights.count > 0) {
        Debug::logThrottled(Debug::Category::Render, "dlight-upload", 1.0f,
            "[DYNAMIC LIGHT] upload count=%d\n", dlights.count);
    }
    for (int i = 0; i < dlights.count; ++i) {
        char posName[32], colName[32], radName[32], intName[32];
        snprintf(posName, sizeof(posName), "uDynamicLightPos[%d]", i);
        snprintf(colName, sizeof(colName), "uDynamicLightColor[%d]", i);
        snprintf(radName, sizeof(radName), "uDynamicLightRadius[%d]", i);
        snprintf(intName, sizeof(intName), "uDynamicLightIntensity[%d]", i);
        setVec3(shader, posName, dlights.lights[i].position);
        setVec3(shader, colName, dlights.lights[i].color);
        setFloat(shader, radName, dlights.lights[i].radius);
        setFloat(shader, intName, dlights.lights[i].intensity);
    }

    bool shadowsEnabled = scfg.enabled() && shadowDepthTex() != 0;
    setInt(shader, "uShadowsEnabled", shadowsEnabled ? 1 : 0);
    if (shadowsEnabled) {
        bindShadowMap(1);
        setInt(shader, "uShadowMap", 1);
        setMat4(shader, "uShadowMatrix", shadowMatrix());
        setFloat(shader, "uShadowDarkness", scfg.shadowDarkness());
        setFloat(shader, "uShadowBias", scfg.shadowBias());
        setFloat(shader, "uShadowSoftness", scfg.shadowSoftness());
        glm::vec3 tint = scfg.shadowTint();
        setVec3(shader, "uShadowTint", tint);
        r::activeTexture(0);
    }
}

bool gWorldTextureDebug = false;
bool gRenderBackfaces = false;
bool gSolidRedDebug = false;

void setWorldSolidRedDebug(bool enabled) { gSolidRedDebug = enabled; }
bool worldSolidRedDebug() { return gSolidRedDebug; }

static bool batchVisible(const Mesh::Batch& batch, const glm::mat4& viewProjection)
{
    if (!batch.hasBounds)
        return true;

    const glm::vec3& mn = batch.boundsMin;
    const glm::vec3& mx = batch.boundsMax;
    const glm::vec3 corners[8] = {
        {mn.x, mn.y, mn.z}, {mx.x, mn.y, mn.z},
        {mn.x, mx.y, mn.z}, {mx.x, mx.y, mn.z},
        {mn.x, mn.y, mx.z}, {mx.x, mn.y, mx.z},
        {mn.x, mx.y, mx.z}, {mx.x, mx.y, mx.z}
    };

    bool outsideLeft = true;
    bool outsideRight = true;
    bool outsideBottom = true;
    bool outsideTop = true;
    bool outsideNear = true;
    bool outsideFar = true;
    for (const glm::vec3& corner : corners) {
        const glm::vec4 clip = viewProjection * glm::vec4(corner, 1.0f);
        outsideLeft &= clip.x < -clip.w;
        outsideRight &= clip.x > clip.w;
        outsideBottom &= clip.y < -clip.w;
        outsideTop &= clip.y > clip.w;
        outsideNear &= clip.z < -clip.w;
        outsideFar &= clip.z > clip.w;
    }
    return !(outsideLeft || outsideRight || outsideBottom ||
             outsideTop || outsideNear || outsideFar);
}

void renderWorldMeshBatches(const World& world, const Camera& cam)
{
    MIMITA_PERF_SCOPE("Rendering::World::BatchSubmission");
    if (gRenderBackfaces)
        r::disable(r::Capability::CullFace);
    else
    {
        r::enable(r::Capability::CullFace);
        r::cullFace(r::CullFaceMode::Back);
    }

    auto& shader = r::worldShader();
    r::useProgram(shader.program());

    glm::mat4 model(1.0f);
    glm::mat4 view = cam.getView();
    glm::mat4 proj = cam.getProj((float)gRenderer->sceneWidth, (float)gRenderer->sceneHeight);
    const glm::mat4 viewProjection = proj * view;

    setMat4(shader, "model", model);
    setMat4(shader, "view", view);
    setMat4(shader, "projection", proj);

    setUniforms(shader, cam.pos);
    const bool editorView = MapEditor::instance().active();
    bool cameraOcclusionEnabledForPass = false;

    // Camera world occlusion is presentation-only. Targets were captured from
    // the final vehicle-camera pose; easing runs on render time, not sim ticks.
    {
        static double lastOcclusionTime = -1.0;
        const double now = glfwGetTime();
        const float dt = lastOcclusionTime < 0.0
            ? 1.0f / 60.0f
            : static_cast<float>(std::clamp(now - lastOcclusionTime, 0.0, 0.1));
        lastOcclusionTime = now;
        CameraWorldOcclusion::update(dt);
        const auto& occ = CameraWorldOcclusion::frame();
        const int cameraOcclusionEnable = occ.enabled && !editorView ? 1 : 0;
        cameraOcclusionEnabledForPass = cameraOcclusionEnable != 0;
        setInt(shader, "uCameraOcclusionEnabled", cameraOcclusionEnable);
        setInt(shader, "uCameraOcclusionCategoryMask", occ.categoryMask);
        setFloat(shader, "uCameraOcclusionStrength", occ.strength);
        setFloat(shader, "uCameraOcclusionMinOpacity", occ.minimumOpacity);
        setFloat(shader, "uCameraOcclusionMaxOpacity", occ.maximumOpacity);
        setFloat(shader, "uCameraOcclusionRadius",
                 occ.obstructionDistanceMeters);
        setFloat(shader, "uCameraOcclusionProximity",
                 occ.proximityDistanceMeters);
        setVec3(shader, "uCameraPos", editorView ? cam.pos : occ.camera);
        setInt(shader, "uCameraOcclusionTargetCount", occ.targetCount);
        setVec3(shader, "uCameraOcclusionTarget0", occ.targets[0]);
        setVec3(shader, "uCameraOcclusionTarget1", occ.targets[1]);
        if (occ.enabled)
        {
            static double lastOcclusionLog = -1.0;
            if (lastOcclusionLog < 0.0 || now - lastOcclusionLog >= 1.0)
            {
                lastOcclusionLog = now;
                StructuredLogger::instance().writeEvent(
                    StructuredCategory::Rendering, StructuredLevel::Important,
                    "camera.world_occlusion.applied", "vehicle-camera",
                    "local world occlusion shader inputs applied from live JSON",
                    static_cast<uint32_t>(now * 60.0),
                    {{"enabled", true},
                     {"strength", occ.strength},
                     {"proximity_distance_m", occ.proximityDistanceMeters},
                     {"obstruction_distance_m",
                      occ.obstructionDistanceMeters},
                     {"minimum_opacity", occ.minimumOpacity},
                     {"maximum_opacity", occ.maximumOpacity},
                     {"category_mask", occ.categoryMask},
                     {"target_count", occ.targetCount},
                     {"camera_position", {occ.camera.x, occ.camera.y,
                                          occ.camera.z}},
                     {"target0", {occ.targets[0].x, occ.targets[0].y,
                                  occ.targets[0].z}},
                     {"target1", {occ.targets[1].x, occ.targets[1].y,
                                  occ.targets[1].z}}},
                    __FILE__, __LINE__, __FUNCTION__);
            }
        }
    }

    r::bindVertexArray(gVao);

    const Mesh& mesh = world.render().mesh;
    size_t drawCalls = 0;
    size_t skippedBatches = 0;
    size_t opaqueVisibleBatches = 0;
    size_t transparentVisibleBatches = 0;
    size_t nearOpaqueVisibleBatches = 0;
    std::uint32_t boundTexture = 0;
    auto& renderPerf = Perf::state().renderPerf;
    renderPerf.worldBatches += static_cast<uint32_t>(mesh.batches.size());
    renderPerf.worldBackfaceCulling = gRenderBackfaces ? 0u : 1u;
    const CameraConfigData proximityConfig =
        CamConfig::instance().effectiveData();
    const bool proximityBlendEnabled = !editorView && proximityConfig.proximityFadeEnabled;
    const double proximityDiagNow = glfwGetTime();
    static double proximityDiagLast = -1.0;
    const bool captureProximityDiag = proximityBlendEnabled &&
        (proximityDiagLast < 0.0 || proximityDiagNow - proximityDiagLast >= 1.0);
    float nearestVisibleBoundsDistance = std::numeric_limits<float>::infinity();
    uint32_t visibleBoundsCount = 0;
    uint32_t nearFadeCandidateCount = 0;

    // Destructible map nodes are hidden without touching the VBO. Build the
    // merged hidden vertex ranges once per frame and split affected batches.
    static thread_local std::vector<std::pair<size_t, size_t>> hiddenRanges;
    { MIMITA_PERF_SCOPE("Rendering::World::HiddenRanges");
    hiddenRanges.clear();
    for (const MapGLBObject& object : mesh.objects)
    {
        const GLBObjectAuthoredV2* authored =
            MapGLBAuthoredState::instance().find(&mesh, object.id);
        if ((!object.hidden && (!authored || !authored->authoredHidden)) ||
            object.vertexCount == 0)
            continue;
        const size_t first = object.vertexFirst;
        const size_t last = std::min(object.vertexFirst + object.vertexCount,
                                     mesh.verts.size());
        if (first < last)
            hiddenRanges.emplace_back(first, last);
    }
    std::sort(hiddenRanges.begin(), hiddenRanges.end());
    size_t merged = 0;
    for (size_t i = 0; i < hiddenRanges.size(); ++i)
    {
        if (merged > 0 && hiddenRanges[i].first <= hiddenRanges[merged - 1].second)
        {
            hiddenRanges[merged - 1].second =
                std::max(hiddenRanges[merged - 1].second, hiddenRanges[i].second);
        }
        else
        {
            hiddenRanges[merged++] = hiddenRanges[i];
        }
    }
    hiddenRanges.resize(merged);
    }

    // Ensure texture unit 0 is active before binding world textures
    r::activeTexture(0);

    { MIMITA_PERF_SCOPE("Rendering::World::BatchLoop");
    // Own the world pass state explicitly. Opaque geometry always writes depth;
    // transparent batches are deferred and drawn back-to-front without writing
    // depth so opaque objects occlude them and transparent surfaces order
    // consistently regardless of mesh submission order.
    r::enable(r::Capability::DepthTest);
    r::depthFunc(r::DepthFunc::Less);
    r::depthMask(true);
    if (proximityBlendEnabled) {
        r::enable(r::Capability::Blend);
        r::blendFunc(r::BlendFactor::SrcAlpha, r::BlendFactor::OneMinusSrcAlpha);
    } else {
        r::disable(r::Capability::Blend);
    }

    struct TransparentBatchRef {
        const Mesh::Batch* batch = nullptr;
        float distanceSq = 0.0f;
        size_t first = 0;
    };
    static thread_local std::vector<TransparentBatchRef> transparentBatches;
    transparentBatches.clear();

    auto drawBatch = [&](const Mesh::Batch& batch)
    {
        const bool transparentBatch = isTransparentWorldBatch(batch);
        setVec3(shader, "uTint",
                glm::vec3(batch.tint.r, batch.tint.g, batch.tint.b));
        if (shader.uniform("uOpacity") >= 0)
            setFloat(shader, "uOpacity", batch.opacity * batch.tint.a);
        if (shader.uniform("uOpacityEnabled") >= 0)
            r::uniform1i(shader.uniform("uOpacityEnabled"),
                         transparentBatch ? 1 : 0);
        if (transparentBatch) {
            r::enable(r::Capability::Blend);
            r::blendFunc(r::BlendFactor::SrcAlpha,
                         r::BlendFactor::OneMinusSrcAlpha);
            r::depthMask(false);
        }
        std::uint32_t tex = batch.texture ? batch.texture : gTextures.get("default");
        if (gWorldTextureDebug)
        {
            printf("[WORLD TEX] batch first=%zu count=%zu texture=%u material=%s\n",
                   batch.first, batch.count, tex, batch.materialName.c_str());
        }
        if (tex != boundTexture) {
            MIMITA_PERF_SCOPE("Rendering::World::TextureBind");
            r::bindTexture(r::TextureTarget::Texture2D, tex);
            boundTexture = tex;
            renderPerf.worldTextureBinds++;
        }

        const bool temporarilyDisableCulling = !gRenderBackfaces && batch.doubleSided;
        if (temporarilyDisableCulling)
            r::disable(r::Capability::CullFace);

        const size_t batchEnd = batch.first + batch.count;
        size_t cursor = batch.first;
        size_t segments = 0;
        auto drawRange = [&](size_t first, size_t count)
        {
            if (count == 0)
                return;
            MIMITA_PERF_SCOPE("Rendering::World::DrawCall");
            r::drawArrays(r::Primitive::Triangles, static_cast<std::int32_t>(first),
                          static_cast<std::int32_t>(count));
            ++drawCalls;
            ++segments;
            renderPerf.worldSubmittedBatches++;
            renderPerf.worldDrawCalls++;
            renderPerf.worldVertices += static_cast<uint64_t>(count);
            renderPerf.worldTriangles += static_cast<uint64_t>(count / 3);
        };
        for (const auto& range : hiddenRanges)
        {
            if (range.second <= cursor)
                continue;
            if (range.first >= batchEnd)
                break;
            if (range.first > cursor)
                drawRange(cursor, std::min(range.first, batchEnd) - cursor);
            cursor = std::max(cursor, std::min(range.second, batchEnd));
            if (cursor >= batchEnd)
                break;
        }
        if (cursor < batchEnd)
            drawRange(cursor, batchEnd - cursor);

        if (segments == 0)
            renderPerf.worldSkippedBatches++;

        if (temporarilyDisableCulling)
            r::enable(r::Capability::CullFace);
        if (transparentBatch) {
            r::depthMask(true);
            if (proximityBlendEnabled) {
                r::enable(r::Capability::Blend);
                r::blendFunc(r::BlendFactor::SrcAlpha,
                             r::BlendFactor::OneMinusSrcAlpha);
            } else {
                r::disable(r::Capability::Blend);
            }
        }
    };

    for (const auto& batch : mesh.batches)
    {
        if (!batchVisible(batch, viewProjection)) {
            renderPerf.worldSkippedBatches++;
            ++skippedBatches;
            continue;
        }
        if (captureProximityDiag && batch.hasBounds) {
            const glm::vec3 outside = glm::max(
                glm::max(batch.boundsMin - cam.pos, cam.pos - batch.boundsMax),
                glm::vec3(0.0f));
            const float boundsDistance = glm::length(outside);
            nearestVisibleBoundsDistance = std::min(
                nearestVisibleBoundsDistance, boundsDistance);
            ++visibleBoundsCount;
            if (boundsDistance < proximityConfig.proximityFadeEndDistanceMeters)
                ++nearFadeCandidateCount;
        }
        if (isTransparentWorldBatch(batch)) {
            ++transparentVisibleBatches;
            glm::vec3 center(0.0f);
            if (batch.hasBounds)
                center = (batch.boundsMin + batch.boundsMax) * 0.5f;
            else if (batch.first < mesh.verts.size() && batch.count > 0)
                center = mesh.verts[batch.first].pos;
            const glm::vec3 delta = center - cam.pos;
            transparentBatches.push_back({&batch, glm::dot(delta, delta),
                                          batch.first});
            continue;
        }
        ++opaqueVisibleBatches;
        if (batch.opacity < 0.999f || batch.tint.a < 0.999f)
            ++nearOpaqueVisibleBatches;
        drawBatch(batch);
    }
    if (!transparentBatches.empty()) {
        MIMITA_PERF_SCOPE("Rendering::World::TransparentSort");
        std::sort(transparentBatches.begin(), transparentBatches.end(),
                  [](const TransparentBatchRef& a, const TransparentBatchRef& b) {
                      if (a.distanceSq != b.distanceSq)
                          return a.distanceSq > b.distanceSq;
                      if (a.first != b.first)
                          return a.first < b.first;
                      return a.batch < b.batch;
                  });
        for (const TransparentBatchRef& ref : transparentBatches)
            drawBatch(*ref.batch);
    }
    if (proximityBlendEnabled) {
        r::enable(r::Capability::Blend);
        r::blendFunc(r::BlendFactor::SrcAlpha, r::BlendFactor::OneMinusSrcAlpha);
    } else {
        r::disable(r::Capability::Blend);
    }
    r::depthMask(true);
    r::enable(r::Capability::DepthTest);
    }
    setInt(shader, "uCameraOcclusionEnabled", 0);
    diagRenderWorldCounts(mesh.batches.size(), mesh.verts.size(), drawCalls);

    static uint64_t lastDrawSummaryRevision = (uint64_t)-1;
    static uint32_t lastDrawSummaryCulling = 0xffffffffu;
    static int lastDrawSummaryEditorView = -1;
    const uint32_t cullingMode = gRenderBackfaces ? 0u : 1u;
    const int editorViewFlag = editorView ? 1 : 0;
    if (world.render().renderRevision != lastDrawSummaryRevision ||
        cullingMode != lastDrawSummaryCulling ||
        editorViewFlag != lastDrawSummaryEditorView) {
        lastDrawSummaryRevision = world.render().renderRevision;
        lastDrawSummaryCulling = cullingMode;
        lastDrawSummaryEditorView = editorViewFlag;
        StructuredLogger::instance().writeEvent(
            StructuredCategory::Rendering, StructuredLevel::Important,
            "world-render.draw-summary", "world",
            "world mesh draw ranges and culling submitted after revision change", 0,
            nlohmann::json{{"render_revision", world.render().renderRevision},
                           {"backface_culling_enabled", cullingMode != 0},
                           {"backface_toggle", gRenderBackfaces},
                           {"editor_view", editorView},
                           {"camera_proximity_fade_enabled", proximityBlendEnabled},
                           {"camera_occlusion_enabled",
                            cameraOcclusionEnabledForPass},
                           {"opaque_visible_batches", opaqueVisibleBatches},
                           {"transparent_visible_batches",
                            transparentVisibleBatches},
                           {"near_opaque_opaque_batches",
                            nearOpaqueVisibleBatches},
                           {"opaque_alpha_threshold", kOpaqueAlphaThreshold},
                           {"depth_test_enabled", true},
                           {"depth_func", "less"},
                           {"depth_write_opaque", true},
                           {"depth_write_transparent", false},
                           {"batch_count", mesh.batches.size()},
                           {"vertex_count", mesh.verts.size()},
                           {"submitted_batches", drawCalls},
                           {"skipped_batches", skippedBatches},
                           {"shader_program", shader.program()}},
            __FILE__, __LINE__, __FUNCTION__);
    }

    if (captureProximityDiag) {
        proximityDiagLast = proximityDiagNow;
        const bool hasVisibleBounds = std::isfinite(nearestVisibleBoundsDistance);
        float expectedBoundsAlpha = 1.0f;
        if (hasVisibleBounds) {
            expectedBoundsAlpha = std::clamp(
                (nearestVisibleBoundsDistance - proximityConfig.proximityFadeStartDistanceMeters) /
                    (proximityConfig.proximityFadeEndDistanceMeters -
                     proximityConfig.proximityFadeStartDistanceMeters),
                0.0f, 1.0f);
        }
        StructuredLogger::instance().writeEvent(
            StructuredCategory::Rendering, StructuredLevel::Important,
            "camera.proximity_fade.world", "camera_proximity_fade",
            "shared world shader submitted with proximity fade enabled", 0,
            nlohmann::json{
                {"enabled", true},
                {"fade_start_meters", proximityConfig.proximityFadeStartDistanceMeters},
                {"fade_end_meters", proximityConfig.proximityFadeEndDistanceMeters},
                {"blend_enabled", proximityConfig.proximityFadeEnabled},
                {"world_draw_calls", drawCalls},
                {"visible_bounds_count", visibleBoundsCount},
                {"near_fade_candidate_count", nearFadeCandidateCount},
                {"nearest_visible_bounds_distance_meters",
                 hasVisibleBounds ? nlohmann::json(nearestVisibleBoundsDistance) : nlohmann::json(nullptr)},
                {"expected_alpha_at_nearest_bounds",
                 hasVisibleBounds ? nlohmann::json(expectedBoundsAlpha) : nlohmann::json(nullptr)},
                {"distance_basis", "nearest_visible_batch_aabb_point"}},
            __FILE__, __LINE__, __func__);
    }
}
