#include "video/video-presentation.h"
#include "post-fx.h"

#include <cstdio>
#include <algorithm>
#include <chrono>
#include <cmath>
#include <filesystem>
#include <fstream>

#include "render/render-command.h"
#include <nlohmann/json.hpp>

#include "renderer/renderer.h"
#include "game/gl-resource-bridge-module.h"
#include "utils/path_utils.h"
#include "debug/debug-log.h"
#include "debug/structured-log.h"
#include <cstdlib>
#include <cstddef>

using json = nlohmann::json;

namespace r = mimita::game::render;

extern Renderer* gRenderer;

PostFX gPostFX;

PostFX& PostFX::instance() { return gPostFX; }

// R-FULLFRAME-01 checks the destination viewport after presentation.
static void reportFullFramePresentation(unsigned int source, int sourceW, int sourceH,
                                        const char* path)
{
    if (!gRenderer || !videoStretchesWholeFrame())
        return;
    // Viewport queries can synchronize the driver. Sample once per second
    // while the presentation inputs are unchanged.
    static auto lastSample = std::chrono::steady_clock::time_point{};
    static unsigned int sampledSource = 0;
    static int sampledW = 0, sampledH = 0, sampledOutputW = 0, sampledOutputH = 0;
    static int sampledMode = -1;
    static std::string sampledPath;
    const auto now = std::chrono::steady_clock::now();
    if (sampledSource == source && sampledW == sourceW && sampledH == sourceH &&
        sampledOutputW == gRenderer->width && sampledOutputH == gRenderer->height &&
        sampledMode == videoAppliedMode() && sampledPath == path &&
        now - lastSample < std::chrono::seconds(1))
        return;
    lastSample = now; sampledSource = source; sampledW = sourceW; sampledH = sourceH;
    sampledOutputW = gRenderer->width; sampledOutputH = gRenderer->height;
    sampledMode = videoAppliedMode(); sampledPath = path;
    std::int32_t viewport[4] = {};
    r::getViewport(viewport);
    const bool matches = source != 0 && sourceW == 1024 && sourceH == 768 &&
        viewport[0] == 0 && viewport[1] == 0 &&
        viewport[2] == gRenderer->width && viewport[3] == gRenderer->height;
    static unsigned int lastSource = 0;
    static int lastW = 0, lastH = 0, lastViewportW = 0, lastViewportH = 0;
    static bool lastMatches = false;
    static int lastMode = -1;
    static std::string lastPath;
    if (lastSource == source && lastW == sourceW && lastH == sourceH &&
        lastViewportW == viewport[2] && lastViewportH == viewport[3] &&
        lastMatches == matches && lastMode == videoAppliedMode() &&
        lastPath == path)
        return;
    lastSource = source; lastW = sourceW; lastH = sourceH;
    lastViewportW = viewport[2]; lastViewportH = viewport[3];
    lastMatches = matches; lastMode = videoAppliedMode(); lastPath = path;
    StructuredLogger::instance().writeEvent(
        StructuredCategory::Rendering, StructuredLevel::Important,
        "video.full_frame.verdict", "render", "full-frame presentation dimensions checked", 0,
        nlohmann::json{{"fullscreen_mode", lastMode}, {"source_fbo", source},
            {"scene_width", sourceW}, {"scene_height", sourceH},
            {"viewport", {viewport[0], viewport[1], viewport[2], viewport[3]}},
            {"output_width", gRenderer->width}, {"output_height", gRenderer->height},
            {"path", path}, {"matches", matches}},
        __FILE__, __LINE__, __FUNCTION__);
}

int PostFX::effectiveLensMode() const
{
    if (mLensModeOverride)
        return std::clamp(*mLensModeOverride, 1, 5);
    if (mBodycamLensOverride)
        return std::clamp(mBodycamLensOverride->lensMode, 1, 5);
    return mData.chromaticAberration != 0.0f ? 1 : 3;
}

float PostFX::effectiveChromaticAberration() const
{
    if (effectiveLensMode() == 3)
        return 0.0f;
    if (mChromaticAberrationOverride)
        return *mChromaticAberrationOverride;
    if (mBodycamLensOverride)
        return mBodycamLensOverride->chromaticAberration;
    return mData.chromaticAberration;
}

void PostFX::setLensModeOverride(int mode)
{
    if (mode < 1 || mode > 5) {
        mLensModeOverride.reset();
        return;
    }
    mLensModeOverride = mode;
}

const char* PostFX::lensModeName(int mode)
{
    switch (mode) {
    case 1: return "mixed";
    case 2: return "world_only";
    case 3: return "normal";
    case 4: return "world_and_ui";
    case 5: return "bodycam_special";
    default: return "unknown";
    }
}

static uint64_t fileModifiedTime(const std::string& path)
{
    std::error_code ec;
    auto ft = std::filesystem::last_write_time(path, ec);
    if (ec) return 0;
    return std::chrono::duration_cast<std::chrono::milliseconds>(
        ft.time_since_epoch()).count();
}

void PostFX::loadConfig(const std::string& path)
{
    mConfigPath = path;
    mLastModified = fileModifiedTime(path);

    std::ifstream file(path);
    if (!file.is_open())
    {
        printf("[POSTFX] No config at %s, using defaults\n", path.c_str());
        return;
    }

    try
    {
        json j;
        j = nlohmann::json::parse(file, nullptr, true, true);

        auto read = [&](const std::string& key, float& val, float def) {
            val = j.contains(key) ? j[key].get<float>() : def;
        };

        read("brightness", mData.brightness, 1.0f);
        read("contrast", mData.contrast, 1.0f);
        read("saturation", mData.saturation, 1.0f);
        read("gamma", mData.gamma, 2.2f);
        read("hueShift", mData.hueShift, 0.0f);
        read("colorTemperature", mData.colorTemperature, 0.0f);
        read("vignette", mData.vignette, 0.0f);
        read("filmGrain", mData.filmGrain, 0.0f);
        read("chromaticAberration", mData.chromaticAberration, 0.0f);
        if (j.contains("chromaticAberrationBackgroundOnly")) {
            mData.chromaticAberrationBackgroundOnly = j["chromaticAberrationBackgroundOnly"]
                .is_boolean() && j["chromaticAberrationBackgroundOnly"].get<bool>();
        } else if (j.contains("chromaticAberrationMode") && j["chromaticAberrationMode"].is_string()) {
            mData.chromaticAberrationBackgroundOnly =
                j["chromaticAberrationMode"].get<std::string>() == "background_only";
        }
        read("lensDistortion", mData.lensDistortion, 0.0f);
        read("scanlines", mData.scanlines, 0.0f);
        read("pixelation", mData.pixelation, 0.0f);
        read("posterize", mData.posterize, 0.0f);

        read("guiBrightness", mData.guiBrightness, 1.0f);
        read("guiContrast", mData.guiContrast, 1.0f);
        read("guiSaturation", mData.guiSaturation, 1.0f);
        read("guiHueShift", mData.guiHueShift, 0.0f);

        read("dreamStrength", mData.dreamStrength, 0.0f);
        read("voidStrength", mData.voidStrength, 0.0f);
        read("psychedelicStrength", mData.psychedelicStrength, 0.0f);
        read("retroStrength", mData.retroStrength, 0.0f);
        read("glitchStrength", mData.glitchStrength, 0.0f);

        read("worldWave", mData.worldWave, 0.0f);
        read("screenWave", mData.screenWave, 0.0f);
        read("screenShakeFx", mData.screenShakeFx, 0.0f);
        read("edgeGlow", mData.edgeGlow, 0.0f);
        read("outlineBoost", mData.outlineBoost, 0.0f);
        read("shadowBoost", mData.shadowBoost, 0.0f);

        std::string mode = j.value("mode", std::string("full"));
        if (mode == "off" || (j.contains("enabled") && !j.value("enabled", true))) {
            mMode = Mode::Off;
        } else if (mode == "minimal") {
            mMode = Mode::Minimal;
        } else {
            mMode = Mode::Full;
        }

        snprintf(mDebugText, sizeof(mDebugText),
            "POSTFX\nbri=%.2f con=%.2f sat=%.2f gam=%.2f hue=%.2f\n"
            "vig=%.2f grain=%.2f chroma=%.2f distort=%.2f scan=%.2f\n"
            "pix=%.2f post=%.2f\n"
            "dream=%.2f void=%.2f psy=%.2f retro=%.2f glitch=%.2f\n"
            "wWave=%.2f sWave=%.2f sShake=%.2f edge=%.2f out=%.2f shadow=%.2f",
            mData.brightness, mData.contrast, mData.saturation, mData.gamma, mData.hueShift,
            mData.vignette, mData.filmGrain, mData.chromaticAberration, mData.lensDistortion, mData.scanlines,
            mData.pixelation, mData.posterize,
            mData.dreamStrength, mData.voidStrength, mData.psychedelicStrength, mData.retroStrength, mData.glitchStrength,
            mData.worldWave, mData.screenWave, mData.screenShakeFx, mData.edgeGlow, mData.outlineBoost, mData.shadowBoost);

        printf("[POSTFX] Loaded config from %s\n", path.c_str());
    }
    catch (const std::exception& e)
    {
        printf("[POSTFX] Error loading %s: %s\n", path.c_str(), e.what());
    }
}

void PostFX::pollReload()
{
    if (mConfigPath.empty()) return;
    uint64_t mod = fileModifiedTime(mConfigPath);
    if (mod != 0 && mod != mLastModified)
    {
        mLastModified = mod;
        printf("[POSTFX] File changed\n");
        printf("[POSTFX] Reloaded %s\n", mConfigPath.c_str());
        loadConfig(mConfigPath);
    }
}

bool PostFX::initQuad(std::uint32_t& vao, std::uint32_t& vbo)
{
    float verts[] = {
        -1.0f, -1.0f, 0.0f, 0.0f,
         1.0f, -1.0f, 1.0f, 0.0f,
         1.0f,  1.0f, 1.0f, 1.0f,
        -1.0f, -1.0f, 0.0f, 0.0f,
         1.0f,  1.0f, 1.0f, 1.0f,
        -1.0f,  1.0f, 0.0f, 1.0f,
    };

    vao = mimita::game::genVertexArray();
    vbo = mimita::game::genBuffer();
    r::bindVertexArray(vao);
    r::bindBuffer(r::BufferTarget::Array, vbo);
    r::bufferData(r::BufferTarget::Array, vbo, verts, sizeof(verts),
                  r::BufferUsage::Static);
    r::enableVertexAttribArray(0);
    r::vertexAttribPointer(0, 2, r::VertexType::Float, false, 4 * sizeof(float), 0);
    r::enableVertexAttribArray(1);
    r::vertexAttribPointer(1, 2, r::VertexType::Float, false, 4 * sizeof(float),
                           2 * sizeof(float));
    r::bindVertexArray(0);
    return true;
}

bool PostFX::loadShaders()
{
    if (!mPostShader.load("shaders/post.vert", "shaders/post.frag"))
    {
        printf("[POSTFX] Failed to load post shader\n");
        return false;
    }

    // Must init quad VAO so PostFX::render() can blit the FBO to screen.
    // Without this, render() returns early and 3D content is invisible.
    if (!initQuad(mQuadVao, mQuadVbo))
    {
        printf("[POSTFX] Failed to init quad VAO\n");
        return false;
    }

    return true;
}

bool PostFX::initFBO(int width, int height)
{
    if (width <= 0 || height <= 0)
        return false;
    // Scene composition also works without the effects shader.
    if (mMode != Mode::Off && !mPostShader.valid())
        loadShaders();

    if (mFbo && width == mFboW && height == mFboH)
        return true;

    // Clean up old
    if (mFbo)
    {
        mimita::game::deleteFramebuffer(mFbo);
        mimita::game::deleteTexture(mColorTex);
    }

    mFboW = width;
    mFboH = height;

    mColorTex = mimita::game::genTexture();
    r::bindTexture(r::TextureTarget::Texture2D, mColorTex);
    r::texImage2D(r::TextureTarget::Texture2D, 0, r::TextureFormat::RGBA,
                  width, height, 0, r::PixelFormat::RGBA,
                  r::PixelType::UnsignedByte, nullptr);
    r::texParameteri(r::TextureTarget::Texture2D, r::TextureParameter::MinFilter,
                     r::TextureValue::Linear);
    r::texParameteri(r::TextureTarget::Texture2D, r::TextureParameter::MagFilter,
                     r::TextureValue::Linear);
    r::texParameteri(r::TextureTarget::Texture2D, r::TextureParameter::WrapS,
                     r::TextureValue::ClampToEdge);
    r::texParameteri(r::TextureTarget::Texture2D, r::TextureParameter::WrapT,
                     r::TextureValue::ClampToEdge);

    mFbo = mimita::game::genFramebuffer();
    r::bindFramebuffer(r::FramebufferTarget::Framebuffer, mFbo);
    r::framebufferTexture2D(r::TextureTarget::Texture2D,
                            r::FramebufferAttachment::Color0, mColorTex);

    std::uint32_t depthRb = 0;
    depthRb = mimita::game::genRenderbuffer();
    r::bindRenderbuffer(depthRb);
    r::renderbufferStorage(r::RenderbufferFormat::Depth24, width, height);
    r::framebufferRenderbuffer(r::FramebufferAttachment::Depth, depthRb);

    if (!r::checkFramebufferStatus())
    {
        printf("[POSTFX] FBO incomplete\n");
        mimita::game::deleteFramebuffer(mFbo);
        mimita::game::deleteTexture(mColorTex);
        mimita::game::deleteRenderbuffer(depthRb);
        mFbo = 0;
        return false;
    }

    r::bindFramebuffer(r::FramebufferTarget::Framebuffer, 0);
    printf("[POSTFX] FBO created: %dx%d\n", width, height);
    return true;
}

void PostFX::bindFBO()
{
    if (std::getenv("MIMITA_DISABLE_POSTFX")) {
        mMode = Mode::Off;
    }
    // Full-frame modes retain the scene target even when output size matches.
    const bool outputScaleRequired = gRenderer &&
        (videoStretchesWholeFrame() || gRenderer->sceneWidth != gRenderer->width ||
         gRenderer->sceneHeight != gRenderer->height);
    if (mMode == Mode::Off && !outputScaleRequired) {
        r::bindFramebuffer(r::FramebufferTarget::Framebuffer, 0);
        if (gRenderer) r::viewport(0, 0, gRenderer->width, gRenderer->height);
        return;
    }
    if (gRenderer &&
        (gRenderer->sceneWidth <= 1 || gRenderer->sceneHeight <= 1)) {
        // Hidden/minimized windows can report a degenerate scene size. Do not
        // allocate or bind a 1x1 post target; present the direct framebuffer.
        r::bindFramebuffer(r::FramebufferTarget::Framebuffer, 0);
        r::viewport(0, 0, gRenderer->width, gRenderer->height);
        return;
    }
    if (mBypass && !outputScaleRequired) {
        r::bindFramebuffer(r::FramebufferTarget::Framebuffer, 0);
        return;
    }
    if (gRenderer && (!mFbo ||
        mFboW != gRenderer->sceneWidth || mFboH != gRenderer->sceneHeight))
        initFBO(gRenderer->sceneWidth, gRenderer->sceneHeight);
    if (!mFbo) {
        r::bindFramebuffer(r::FramebufferTarget::Framebuffer, 0);
        if (gRenderer)
            r::viewport(0, 0, gRenderer->width, gRenderer->height);
        return;
    }
    r::bindFramebuffer(r::FramebufferTarget::Framebuffer, mFbo);
    r::viewport(0, 0, mFboW, mFboH);
    // Clear the FBO's color and depth buffers.
    // Renderer::beginFrame() only clears the default framebuffer, not the FBO.
    // Without this, the FBO retains the previous frame's depth buffer,
    // causing new geometry to fail depth testing.
    r::clear(true, true, false);
}

void PostFX::unbindFBO()
{
    r::bindFramebuffer(r::FramebufferTarget::Framebuffer, 0);
}

void PostFX::probeScene(const char* phase)
{
    if (!mFbo || mFboW <= 0 || mFboH <= 0) {
        StructuredLogger::instance().writeEvent(
            StructuredCategory::Rendering, StructuredLevel::Important,
            "postfx.fbo-probe", "render",
            "scene FBO probe skipped because no scene target exists", 0,
            nlohmann::json{{"phase", phase ? phase : "unknown"},
                           {"fbo", mFbo},
                           {"fbo_width", mFboW},
                           {"fbo_height", mFboH}},
            __FILE__, __LINE__, __FUNCTION__);
        return;
    }
    static std::uint64_t lastProbeMs = 0;
    const auto nowMs = static_cast<std::uint64_t>(
        std::chrono::duration_cast<std::chrono::milliseconds>(
            std::chrono::steady_clock::now().time_since_epoch()).count());
    if (nowMs - lastProbeMs < 1000) return;
    lastProbeMs = nowMs;

    unsigned char center[3] = {0, 0, 0};
    r::bindFramebuffer(r::FramebufferTarget::Read, mFbo);
    r::readPixels(mFboW / 2, mFboH / 2, 1, 1, r::PixelFormat::RGB,
                  r::PixelType::UnsignedByte, center);
    r::bindFramebuffer(r::FramebufferTarget::Read, 0);
    StructuredLogger::instance().writeEvent(
        StructuredCategory::Rendering, StructuredLevel::Important,
        "postfx.fbo-probe", "render",
        "scene FBO center pixel before presentation", 0,
        nlohmann::json{
            {"phase", phase ? phase : "unknown"},
            {"fbo", mFbo},
            {"color_tex", mColorTex},
            {"fbo_width", mFboW},
            {"fbo_height", mFboH},
            {"center_r", center[0]},
            {"center_g", center[1]},
            {"center_b", center[2]}},
        __FILE__, __LINE__, __FUNCTION__);
}

void PostFX::setUniforms(const PostFXData& data, const char* prefix)
{
    auto loc = [&](const char* name) -> r::Uniform {
        std::string full = std::string(prefix) + name;
        return mPostShader.uniform(full.c_str());
    };

    auto set1f = [&](const char* name, float v) {
        r::Uniform l = loc(name);
        if (l >= 0) r::uniform1f(l, v);
    };
    auto set1i = [&](const char* name, int v) {
        r::Uniform l = loc(name);
        if (l >= 0) r::uniform1i(l, v);
    };

    set1i("uScene", 0);
    set1f("uBrightness", data.brightness);
    set1f("uContrast", data.contrast);
    set1f("uSaturation", data.saturation);
    set1f("uGamma", data.gamma);
    set1f("uHueShift", data.hueShift);
    set1f("uColorTemperature", data.colorTemperature);
    set1f("uVignette", data.vignette);
    set1f("uFilmGrain", data.filmGrain);
    set1f("uChromaticAberration", data.chromaticAberration);
    set1i("uChromaticAberrationRadial", data.chromaticAberrationRadial ? 1 : 0);
    set1i("uChromaticAberrationBackgroundOnly",
          data.chromaticAberrationBackgroundOnly ? 1 : 0);
    set1f("uLensDistortion", data.lensDistortion);
    set1f("uLensDistortionCurve", data.lensDistortionCurve);
    set1f("uLensDistortionZoom", data.lensDistortionZoom);
    set1i("uLensDistortionEdgeMode", data.lensDistortionEdgeMode);
    set1f("uLensDistortionEdgeRadius", data.lensDistortionEdgeRadius);
    set1f("uLensDistortionEdgeSoftness", data.lensDistortionEdgeSoftness);
    set1f("uLensDistortionEdgeDarkness", data.lensDistortionEdgeDarkness);
    set1f("uLensDistortionPeripheralBlur", data.lensDistortionPeripheralBlur);
    set1f("uScanlines", data.scanlines);
    set1f("uPixelation", data.pixelation);
    set1f("uPosterize", data.posterize);
    set1f("uDreamStrength", data.dreamStrength);
    set1f("uVoidStrength", data.voidStrength);
    set1f("uPsychedelicStrength", data.psychedelicStrength);
    set1f("uRetroStrength", data.retroStrength);
    set1f("uGlitchStrength", data.glitchStrength);
    set1f("uWorldWave", data.worldWave);
    set1f("uScreenWave", data.screenWave);
    set1f("uScreenShakeFx", data.screenShakeFx);
    set1f("uEdgeGlow", data.edgeGlow);
    set1f("uOutlineBoost", data.outlineBoost);
    set1f("uShadowBoost", data.shadowBoost);

    // Time for animated effects
    set1f("uTime", mTime);
    set1f("uScreenW", (float)mFboW);
    set1f("uScreenH", (float)mFboH);
}

void PostFX::renderQuad(std::uint32_t vao)
{
    r::bindVertexArray(vao);
    r::drawArrays(r::Primitive::Triangles, 0, 6);
    r::bindVertexArray(0);
}

bool PostFX::isActive() const
{
    // Identity values: brightness=1.0, contrast=1.0, saturation=1.0, gamma=2.2,
    // hueShift=0.0, colorTemperature=0.0, and all artistic effects at 0.0.
    // When all match identity, the shader is a no-op and the FBO pass can be skipped.
    if (mData.brightness != 1.0f) return true;
    if (mData.contrast != 1.0f) return true;
    if (mData.saturation != 1.0f) return true;
    if (mData.gamma != 2.2f) return true;
    if (mData.hueShift != 0.0f) return true;
    if (mData.colorTemperature != 0.0f) return true;
    if (mBodycamLensOverride &&
        (mBodycamLensOverride->vignette != 0.0f ||
         mBodycamLensOverride->chromaticAberration != 0.0f ||
         mBodycamLensOverride->distortion != 0.0f)) return true;
    if (mData.vignette != 0.0f) return true;
    if (mData.filmGrain != 0.0f) return true;
    if (mData.chromaticAberration != 0.0f) return true;
    if (mData.lensDistortion != 0.0f) return true;
    if (mData.scanlines != 0.0f) return true;
    if (mData.pixelation != 0.0f) return true;
    if (mData.posterize != 0.0f) return true;
    if (mData.dreamStrength != 0.0f) return true;
    if (mData.voidStrength != 0.0f) return true;
    if (mData.psychedelicStrength != 0.0f) return true;
    if (mData.retroStrength != 0.0f) return true;
    if (mData.glitchStrength != 0.0f) return true;
    if (mData.worldWave != 0.0f) return true;
    if (mData.screenWave != 0.0f) return true;
    if (mData.screenShakeFx != 0.0f) return true;
    if (mData.edgeGlow != 0.0f) return true;
    if (mData.outlineBoost != 0.0f) return true;
    if (mData.shadowBoost != 0.0f) return true;
    return false;
}

void PostFX::render()
{
    // Full-frame modes retain the scene target even when output size matches.
    const bool outputScaleRequired = gRenderer &&
        (videoStretchesWholeFrame() || gRenderer->sceneWidth != gRenderer->width ||
         gRenderer->sceneHeight != gRenderer->height);
    if (mMode == Mode::Off) {
        // R-FULLFRAME-01: disabling effects must retain the scene-to-output
        // mapping, including GUI and crosshair already drawn into the scene.
        if (outputScaleRequired && mFbo) {
            r::bindFramebuffer(r::FramebufferTarget::Read, mFbo);
            r::bindFramebuffer(r::FramebufferTarget::Draw, 0);
            r::viewport(0, 0, gRenderer->width, gRenderer->height);
            r::disable(r::Capability::ScissorTest);
            r::blitFramebuffer(0, 0, mFboW, mFboH, 0, 0,
                               gRenderer->width, gRenderer->height,
                               r::BlitMask::Color, r::BlitFilter::Nearest);
            r::bindFramebuffer(r::FramebufferTarget::Framebuffer, 0);
            reportFullFramePresentation(mFbo, mFboW, mFboH, "effects-off-blit");
            static int lastSceneW = 0, lastSceneH = 0, lastOutputW = 0, lastOutputH = 0;
            if (lastSceneW != mFboW || lastSceneH != mFboH ||
                lastOutputW != gRenderer->width || lastOutputH != gRenderer->height) {
                lastSceneW = mFboW; lastSceneH = mFboH;
                lastOutputW = gRenderer->width; lastOutputH = gRenderer->height;
                StructuredLogger::instance().writeEvent(
                    StructuredCategory::Rendering, StructuredLevel::Important,
                    "postfx.scale.blit", "render",
                    "scene presented without visual effects", 0,
                    nlohmann::json{{"scene_width", mFboW}, {"scene_height", mFboH},
                        {"output_width", lastOutputW}, {"output_height", lastOutputH},
                        {"source_fbo", mFbo}, {"effects_enabled", false}},
                    __FILE__, __LINE__, __FUNCTION__);
            }
        }
        return;
    }
    {
        static std::uint64_t lastPassLogMs = 0;
        const auto nowMs = static_cast<std::uint64_t>(
            std::chrono::duration_cast<std::chrono::milliseconds>(
                std::chrono::steady_clock::now().time_since_epoch()).count());
        if (nowMs - lastPassLogMs >= 1000) {
            lastPassLogMs = nowMs;
            std::int32_t viewport[4] = {0, 0, 0, 0};
            r::getViewport(viewport);
            StructuredLogger::instance().writeEvent(
                StructuredCategory::Rendering, StructuredLevel::Important,
                "postfx.pass", "render",
                "PostFX pass state before presentation", 0,
                nlohmann::json{
                    {"mode", static_cast<int>(mMode)},
                    {"bypass", mBypass},
                    {"output_scale_required", outputScaleRequired},
                    {"fbo", mFbo},
                    {"color_tex", mColorTex},
                    {"quad_vao", mQuadVao},
                    {"fbo_width", mFboW},
                    {"fbo_height", mFboH},
                    {"shader_valid", mPostShader.valid()},
                    {"shader_program", mPostShader.program()},
                    {"viewport", {viewport[0], viewport[1], viewport[2], viewport[3]}},
                    {"renderer_width", gRenderer ? gRenderer->width : 0},
                    {"renderer_height", gRenderer ? gRenderer->height : 0},
                    {"scene_width", gRenderer ? gRenderer->sceneWidth : 0},
                    {"scene_height", gRenderer ? gRenderer->sceneHeight : 0}},
                __FILE__, __LINE__, __FUNCTION__);
        }
    }
    if (mBypass && !outputScaleRequired) return;
    if (!mPostShader.valid() || !mQuadVao) {
        // The scene may already be rendered into the FBO. Present it directly
        // instead of leaving the default framebuffer black.
        if (mFbo && gRenderer) {
            r::bindFramebuffer(r::FramebufferTarget::Read, mFbo);
            r::bindFramebuffer(r::FramebufferTarget::Draw, 0);
            r::viewport(0, 0, gRenderer->width, gRenderer->height);
            r::blitFramebuffer(0, 0, mFboW, mFboH, 0, 0,
                               gRenderer->width, gRenderer->height,
                               r::BlitMask::Color, r::BlitFilter::Nearest);
        }
        r::bindFramebuffer(r::FramebufferTarget::Framebuffer, 0);
        if (gRenderer)
            r::viewport(0, 0, gRenderer->width, gRenderer->height);
        return;
    }
    if (!mFbo) {
        r::bindFramebuffer(r::FramebufferTarget::Framebuffer, 0);
        if (gRenderer)
            r::viewport(0, 0, gRenderer->width, gRenderer->height);
        return;
    }

    r::bindFramebuffer(r::FramebufferTarget::Framebuffer, 0);
    if (gRenderer)
        r::viewport(0, 0, gRenderer->width, gRenderer->height);
    r::disable(r::Capability::DepthTest);
    r::disable(r::Capability::Blend);
    r::disable(r::Capability::CullFace);
    r::disable(r::Capability::ScissorTest);
    r::disable(r::Capability::StencilTest);
    r::depthMask(false);

    // --- Pass 1: full scene post-process ---
    r::useProgram(mPostShader.program());
    r::activeTexture(0);
    r::bindTexture(r::TextureTarget::Texture2D, mColorTex);
    PostFXData data = mData;
    if (mMode == Mode::Minimal) {
        // Minimal keeps the visible brightness/gamma response without the
        // optional screen effects. It still uses the FBO, but the shader work
        // is limited to the display transform.
        data = PostFXData{};
        data.brightness = mData.brightness;
        data.contrast = mData.contrast;
        data.saturation = mData.saturation;
        data.gamma = mData.gamma;
        data.hueShift = mData.hueShift;
        data.colorTemperature = mData.colorTemperature;
    }
    if (mBodycamLensOverride) {
        const int lensMode = effectiveLensMode();
        // The bodycam lens (fisheye, vignette, peripheral blur) belongs to the
        // bodycam presentations only. Modes 2/3/4 are clean presentations.
        const bool lensOn = lensMode == 1 || lensMode == 5;
        data.chromaticAberration = effectiveChromaticAberration();
        data.chromaticAberrationRadial = mBodycamLensOverride->radialChromaticAberration;
        data.chromaticAberrationBackgroundOnly = lensMode == 1;
        data.vignette = lensOn ? mBodycamLensOverride->vignette : 0.0f;
        data.lensDistortion = lensOn ? mBodycamLensOverride->distortion : 0.0f;
        data.lensDistortionCurve = mBodycamLensOverride->curve;
        data.lensDistortionZoom = mBodycamLensOverride->zoom;
        data.lensDistortionEdgeMode = mBodycamLensOverride->edgeMode;
        data.lensDistortionEdgeRadius = mBodycamLensOverride->edgeRadius;
        data.lensDistortionEdgeSoftness = mBodycamLensOverride->edgeSoftness;
        data.lensDistortionEdgeDarkness = mBodycamLensOverride->edgeDarkness;
        data.lensDistortionPeripheralBlur = lensOn
            ? mBodycamLensOverride->peripheralBlur : 0.0f;
    }
    setUniforms(mBypass ? PostFXData{} : data, "");

    renderQuad(mQuadVao);
    reportFullFramePresentation(mFbo, mFboW, mFboH, "shader");

    // GUI is rendered after this by the caller (PostFX::unbindFBO returns to default FB)
}

bool PostFX::consumeMagentaTest()
{
    if (!mMagentaTestPending || mBypass || !mFbo)
        return false;

    mMagentaTestPending = false;
    r::clearColor(1.0f, 0.0f, 1.0f, 1.0f);
    r::clear(true, false, false);
    r::clearColor(0.1f, 0.1f, 0.12f, 1.0f);
    return true;
}

void PostFX::applyPreset(const std::string& name)
{
    PostFXData p;
    if (name == "normal" || name == "default")
    {
        // Keep defaults from struct initializer
    }
    else if (name == "dream")
    {
        p.dreamStrength = 0.6f; p.saturation = 1.3f; p.brightness = 1.1f;
        p.gamma = 2.0f; p.vignette = 0.3f; p.hueShift = 0.05f;
    }
    else if (name == "void")
    {
        p.voidStrength = 0.8f; p.saturation = 0.3f; p.brightness = 0.6f;
        p.contrast = 1.4f; p.vignette = 0.7f; p.shadowBoost = 0.5f;
    }
    else if (name == "psychedelic")
    {
        p.psychedelicStrength = 0.7f; p.saturation = 2.0f; p.hueShift = 0.0f;
        p.chromaticAberration = 0.3f; p.worldWave = 0.4f;
    }
    else if (name == "retro" || name == "ps2")
    {
        p.retroStrength = 0.7f; p.pixelation = 0.5f; p.scanlines = 0.4f;
        p.saturation = 0.8f; p.contrast = 1.2f; p.chromaticAberration = 0.15f;
        p.lensDistortion = 0.05f; p.filmGrain = 0.2f;
    }
    else if (name == "glitch")
    {
        p.glitchStrength = 0.5f; p.chromaticAberration = 0.6f;
        p.lensDistortion = 0.1f; p.filmGrain = 0.3f;
    }
    else if (name == "competitive" || name == "ssbm" || name == "melee")
    {
        p.contrast = 1.15f; p.brightness = 0.95f; p.saturation = 1.1f;
        p.gamma = 2.0f; p.vignette = 0.15f; p.shadowBoost = 0.2f;
    }
    else
    {
        printf("[POSTFX] Unknown preset '%s'\n", name.c_str());
        return;
    }
    mData = p;
    printf("[POSTFX] Applied preset '%s'\n", name.c_str());
}

// ── Property descriptors for random animation ──────────────
struct PropDesc {
    float PostFXData::* field;
    float minVal;
    float maxVal;
};

static const char* sPropNames[] = {
    "brightness", "contrast", "saturation", "gamma", "hueShift",
    "colorTemperature", "vignette", "filmGrain", "chromaticAberration",
    "lensDistortion", "scanlines", "pixelation", "posterize",
    "guiBrightness", "guiContrast", "guiSaturation", "guiHueShift",
    "dreamStrength", "voidStrength", "psychedelicStrength", "retroStrength",
    "glitchStrength", "worldWave", "screenWave", "screenShakeFx",
    "edgeGlow", "outlineBoost", "shadowBoost"
};

static const PropDesc sPropTable[] = {
    { &PostFXData::brightness,            0.2f,  2.0f },
    { &PostFXData::contrast,              0.2f,  2.0f },
    { &PostFXData::saturation,            0.0f,  2.5f },
    { &PostFXData::gamma,                 1.0f,  4.0f },
    { &PostFXData::hueShift,             -1.0f,  1.0f },
    { &PostFXData::colorTemperature,     -1.0f,  1.0f },
    { &PostFXData::vignette,              0.0f,  0.8f },
    { &PostFXData::filmGrain,             0.0f,  1.0f },
    { &PostFXData::chromaticAberration,   0.0f,  0.8f },
    { &PostFXData::lensDistortion,       -0.5f,  0.5f },
    { &PostFXData::scanlines,             0.0f,  1.0f },
    { &PostFXData::pixelation,            0.0f,  1.0f },
    { &PostFXData::posterize,             0.0f,  1.0f },
    { &PostFXData::guiBrightness,         0.2f,  2.0f },
    { &PostFXData::guiContrast,           0.2f,  2.0f },
    { &PostFXData::guiSaturation,         0.0f,  2.5f },
    { &PostFXData::guiHueShift,          -1.0f,  1.0f },
    { &PostFXData::dreamStrength,         0.0f,  1.0f },
    { &PostFXData::voidStrength,          0.0f,  1.0f },
    { &PostFXData::psychedelicStrength,   0.0f,  1.0f },
    { &PostFXData::retroStrength,         0.0f,  1.0f },
    { &PostFXData::glitchStrength,        0.0f,  1.0f },
    { &PostFXData::worldWave,             0.0f,  1.0f },
    { &PostFXData::screenWave,            0.0f,  1.0f },
    { &PostFXData::screenShakeFx,         0.0f,  0.5f },
    { &PostFXData::edgeGlow,             0.0f,  1.0f },
    { &PostFXData::outlineBoost,          0.0f,  2.0f },
    { &PostFXData::shadowBoost,           0.0f,  1.0f },
};
static constexpr int sPropCount = sizeof(sPropTable) / sizeof(sPropTable[0]);

void PostFX::buildAnimProps()
{
    mAnimPropCount = sPropCount;
    for (int i = 0; i < sPropCount; ++i) {
        mAnimProps[i].value = &(mData.*sPropTable[i].field);
        mAnimProps[i].minVal = sPropTable[i].minVal;
        mAnimProps[i].maxVal = sPropTable[i].maxVal;
        pickRandomTarget(mAnimProps[i]);
    }
}

void PostFX::pickRandomTarget(AnimProp& p)
{
    if (!p.value) return;
    p.startValue = *p.value;
    float range = p.maxVal - p.minVal;
    p.target = p.minVal + ((float)(rand() % 10001) / 10000.0f) * range;
    p.target = std::clamp(p.target, p.minVal, p.maxVal);
    p.duration = 1.0f + ((float)(rand() % 9001) / 1000.0f); // 1.0 – 10.0s
    p.elapsed = 0.0f;
}

const char* PostFX::animPropName(int idx) const
{
    if (idx < 0 || idx >= sPropCount) return nullptr;
    return sPropNames[idx];
}

bool PostFX::setAnimExcluded(const std::string& name, bool exclude)
{
    for (int i = 0; i < sPropCount; ++i) {
        if (sPropNames[i] == name) {
            mAnimExcluded[i] = exclude;
            Debug::log(Debug::Category::General, "[POSTFXRAND] property=%s excluded=%d\n", name.c_str(), (int)exclude);
            return true;
        }
    }
    return false;
}

void PostFX::enableRandomMode()
{
    if (mRandomMode) return;
    mOriginalValues = mData;
    mRestoring = false;
    mRandomMode = true;
    for (int i = 0; i < 28; ++i) mAnimExcluded[i] = false;
    buildAnimProps();
    Debug::log(Debug::Category::General, "[POSTFXRAND] enabled=1 capturedOriginalValues=%d\n", sPropCount);
}

void PostFX::disableRandomMode()
{
    if (!mRandomMode && !mRestoring) return;
    if (!mRandomMode) { mRestoring = false; return; }
    mRandomMode = false;
    mRestoring = true;
    mRestoreElapsed = 0.0f;
    Debug::log(Debug::Category::General, "[POSTFXRAND] disabled restoringOriginalState\n");
}

void PostFX::updateRandomAnim(float dt)
{
    if (mRestoring) {
        mRestoreElapsed += dt;
        float t = std::clamp(mRestoreElapsed / RESTORE_DURATION, 0.0f, 1.0f);
        // Smooth step
        t = t * t * (3.0f - 2.0f * t);
        float* src = &mOriginalValues.brightness;
        float* dst = &mData.brightness;
        int count = offsetof(PostFXData, shadowBoost) / sizeof(float) + 1;
        for (int i = 0; i < count; ++i)
            dst[i] = src[i] + (dst[i] - src[i]) * (1.0f - t);
        if (mRestoreElapsed >= RESTORE_DURATION) {
            mData = mOriginalValues;
            mRestoring = false;
            Debug::log(Debug::Category::General, "[POSTFXRAND] restoreComplete\n");
        }
        return;
    }

    if (!mRandomMode) return;

    for (int i = 0; i < mAnimPropCount; ++i) {
        AnimProp& p = mAnimProps[i];
        if (!p.value || mAnimExcluded[i]) continue;
        p.elapsed += dt;
        float t = std::clamp(p.elapsed / p.duration, 0.0f, 1.0f);
        float st = t * t * (3.0f - 2.0f * t);
        *p.value = p.startValue + (p.target - p.startValue) * st;
        if (t >= 1.0f)
            pickRandomTarget(p);
    }
}

void PostFX::applyConfig(const PostFXData& data)
{
    mData = data;
}

void PostFX::setCameraLensDistortion(float amount, float curve, float zoom,
                                     int edgeMode, float edgeRadius,
                                     float edgeSoftness, float edgeDarkness,
                                     float peripheralBlur)
{
    if (!std::isfinite(amount)) amount = 0.0f;
    if (!std::isfinite(curve)) curve = 1.0f;
    if (!std::isfinite(zoom)) zoom = 1.0f;
    if (!std::isfinite(edgeRadius)) edgeRadius = 0.72f;
    if (!std::isfinite(edgeSoftness)) edgeSoftness = 0.30f;
    if (!std::isfinite(edgeDarkness)) edgeDarkness = 1.0f;
    if (!std::isfinite(peripheralBlur)) peripheralBlur = 1.0f;
    // 2026-11-26: the lens ranges are no longer artistic gates. Keep only
    // finite guards so a NaN cannot poison the shader; pass finite values
    // through unchanged, including values outside the old 0..10000 / 0.05..8 /
    // 0.1..5 bands.
    mData.lensDistortion = amount;
    mData.lensDistortionCurve = curve;
    mData.lensDistortionZoom = zoom;
    mData.lensDistortionEdgeMode = std::clamp(edgeMode, 0, 4);
    mData.lensDistortionEdgeRadius = edgeRadius;
    mData.lensDistortionEdgeSoftness = edgeSoftness;
    mData.lensDistortionEdgeDarkness = edgeDarkness;
    mData.lensDistortionPeripheralBlur = peripheralBlur;
}
