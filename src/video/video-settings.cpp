#include "video-settings.h"
#include "renderer/renderer.h"
#include "render/post-fx.h"
#include "debug/structured-log.h"

#include <cstdio>
#include <fstream>
#include <filesystem>
#include <algorithm>
#include <cstdlib>
#include <cstring>
#include <nlohmann/json.hpp>
#include "config/runtime-paths.h"

using json = nlohmann::json;

extern Renderer* gRenderer;

// R-AGENT-WINDOW-01: this policy belongs to the process, not the profile.
static bool agentWindowed()
{
    const char* value = std::getenv("MIMITA_AGENT_WINDOWED");
    return value && std::strcmp(value, "1") == 0;
}

const VideoSettings::Resolution VideoSettings::kResolutions[NUM_RESOLUTIONS] = {
    {800, 600},
    {1024, 768},
    {1280, 720},
    {1920, 1080}
};

VideoSettings& VideoSettings::instance()
{
    static VideoSettings vs;
    return vs;
}

int VideoSettings::width() const
{
    if (mIndex < 1 || mIndex > NUM_RESOLUTIONS)
        return kResolutions[RES_1280x720 - 1].w;
    return kResolutions[mIndex - 1].w;
}

int VideoSettings::height() const
{
    if (mIndex < 1 || mIndex > NUM_RESOLUTIONS)
        return kResolutions[RES_1280x720 - 1].h;
    return kResolutions[mIndex - 1].h;
}

void VideoSettings::setResolution(int index)
{
    if (index < 1 || index > NUM_RESOLUTIONS)
    {
        printf("[VIDEO] Invalid resolution index: %d (must be 1-%d)\n", index, NUM_RESOLUTIONS);
        return;
    }
    mIndex = index;
    printf("[VIDEO] Resolution set to %dx%d (index %d)\n", width(), height(), mIndex);
    apply();
    save();
}

bool VideoSettings::setFullscreenMode(int mode)
{
    if (agentWindowed() && mode != static_cast<int>(FullscreenMode::Windowed))
        return false;
    if (mode < static_cast<int>(FullscreenMode::Windowed) ||
        mode > static_cast<int>(FullscreenMode::BorderlessFullFrameStretched)) {
        printf("[VIDEO] Invalid fullscreen mode: %d (must be 0-6)\n", mode);
        return false;
    }

    mFullscreenMode = static_cast<FullscreenMode>(mode);
    apply();
    save();
    printf("[VIDEO] Fullscreen mode=%d (%s)\n",
           static_cast<int>(mFullscreenMode), fullscreenModeName(mFullscreenMode));
    return true;
}

void VideoSettings::setFullscreen(bool enabled)
{
    setFullscreenMode(enabled
        ? static_cast<int>(FullscreenMode::Exclusive)
        : static_cast<int>(FullscreenMode::Windowed));
}

void VideoSettings::setMaxFrames(int fps)
{
    mMaxFrames = std::clamp(fps, 0, 999);
    printf("[VIDEO] maxFrames=%d\n", mMaxFrames);
    save();
}

void VideoSettings::setVSync(bool on)
{
    if (on) {
        printf("[VSYNC] BLOCKED attempt to enable VSync via settings\n");
    }
    mVSync = false;
    if (gRenderer)
        gRenderer->setVSync(false);
    save();
}

void VideoSettings::apply()
{
    if (agentWindowed()) mFullscreenMode = FullscreenMode::Windowed;
    if (!gRenderer || !gRenderer->window)
    {
        printf("[VIDEO] Cannot apply: no window\n");
        return;
    }
    const FullscreenMode requested = mFullscreenMode;
    mFullscreenMode = gRenderer->applyVideoMode(width(), height(), requested);
    // R-FULLFRAME-01: verify the game-owned policy against the applied window
    // result and scene size whenever video settings are applied.
    const bool wholeFrame = fullscreenModeStretchesWholeFrame(mFullscreenMode);
    const bool matches = mFullscreenMode == requested &&
        (!wholeFrame || (gRenderer->sceneWidth == 1024 && gRenderer->sceneHeight == 768));
    StructuredLogger::instance().writeEvent(
        StructuredCategory::Rendering, StructuredLevel::Important,
        "video.presentation.policy", "video", "applied video presentation policy", 0,
        nlohmann::json{{"requested_mode", static_cast<int>(requested)},
            {"applied_mode", static_cast<int>(mFullscreenMode)},
            {"agent_windowed", agentWindowed()},
            {"whole_frame", wholeFrame}, {"scene_width", gRenderer->sceneWidth},
            {"scene_height", gRenderer->sceneHeight}, {"output_width", gRenderer->width},
            {"output_height", gRenderer->height}, {"matches", matches}},
        __FILE__, __LINE__, __FUNCTION__);
    // applyVideoMode may reset the driver swap interval; restore the config.
    gRenderer->setVSync(mVSync);
    PostFX::instance().initFBO(gRenderer->sceneWidth, gRenderer->sceneHeight);
}

void VideoSettings::load()
{
    const std::string path = MimitaPaths::profilePath("video-settings.json");
    std::string text;
    bool usedLegacy = false;
    if (!MimitaPaths::readProfileOrDefault("video-settings.json",
                                           "config/video-settings.json",
                                           text, &usedLegacy))
    {
        printf("[VIDEO] No profile config at %s, using defaults\n", path.c_str());
        return;
    }
    printf("[VIDEO] Reading profile config %s%s\n", path.c_str(),
           usedLegacy ? " (migrating legacy config/video-settings.json)" : "");

    try
    {
        json j = nlohmann::json::parse(text, nullptr, true, true);

        if (j.contains("resolution_index"))
            mIndex = std::clamp(j["resolution_index"].get<int>(), 1, NUM_RESOLUTIONS);
        if (j.contains("fullscreen")) {
            const json& fullscreen = j["fullscreen"];
            if (fullscreen.is_boolean()) {
                // Accept legacy true/false settings written before modes 0-4.
                mFullscreenMode = fullscreen.get<bool>()
                    ? FullscreenMode::Exclusive
                    : FullscreenMode::Windowed;
            } else if (fullscreen.is_number_integer()) {
                const int mode = fullscreen.get<int>();
                if (mode >= static_cast<int>(FullscreenMode::Windowed) &&
                    mode <= static_cast<int>(FullscreenMode::BorderlessFullFrameStretched)) {
                    mFullscreenMode = static_cast<FullscreenMode>(mode);
                } else {
                    printf("[VIDEO] Invalid fullscreen mode in %s: %d; using mode 0\n",
                           path.c_str(), mode);
                    mFullscreenMode = FullscreenMode::Windowed;
                }
            } else {
                printf("[VIDEO] Invalid fullscreen value in %s; using mode 0\n",
                       path.c_str());
                mFullscreenMode = FullscreenMode::Windowed;
            }
        }
        if (j.contains("maxFrames"))
            mMaxFrames = std::clamp(j["maxFrames"].get<int>(), 0, 999);
        if (j.contains("vsync") && j["vsync"].get<bool>()) {
            printf("[VSYNC] config had vsync=true, forced OFF\n");
        }
        mVSync = false;

        printf("[VIDEO] Loaded: resolution=%d (%dx%d) fullscreen=%d (%s) maxFrames=%d vsync=%d\n",
               mIndex, width(), height(), static_cast<int>(mFullscreenMode),
               fullscreenModeName(mFullscreenMode), mMaxFrames, (int)mVSync);
    }
    catch (const std::exception& e)
    {
        printf("[VIDEO] Error loading %s: %s\n", path.c_str(), e.what());
    }
}

void VideoSettings::save()
{
    if (agentWindowed()) return;
    const std::string path = MimitaPaths::profilePath("video-settings.json");

    json j;
    j["resolution_index"] = mIndex;
    j["fullscreen"] = static_cast<int>(mFullscreenMode);
    j["maxFrames"] = mMaxFrames;
    j["vsync"] = false;
    j["width"] = width();
    j["height"] = height();

    std::string error;
    if (!MimitaPaths::writeTextAtomic(path, j.dump(2) + "\n", &error))
    {
        printf("[VIDEO] Failed to write profile settings %s: %s\n",
               path.c_str(), error.c_str());
        return;
    }
    printf("[VIDEO] Saved profile=%s path=%s: resolution=%d (%dx%d) fullscreen=%d (%s)\n",
           MimitaPaths::runtimeProfileId().c_str(), path.c_str(),
           mIndex, width(), height(), static_cast<int>(mFullscreenMode),
           fullscreenModeName(mFullscreenMode));
}
