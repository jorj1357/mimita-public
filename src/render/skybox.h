#pragma once

#include <cstdint>
#include <string>
#include <filesystem>
#include <glm/glm.hpp>

#include "render/shader-program.h"

class Camera;

// ── Face order: 0=+X(right), 1=-X(left), 2=+Y(top), 3=-Y(bottom), 4=+Z(front), 5=-Z(back)

struct SkyboxFaceConfig {
    std::string path;
    glm::vec3 color{1.0f, 1.0f, 1.0f};
    float alpha = 1.0f;
    float rotationSpeed = 0.0f;
    float hueSpeed = 0.0f;
    float stretchXSpeed = 0.0f;
    float stretchYSpeed = 0.0f;
    float uvScrollX = 0.0f;
    float uvScrollY = 0.0f;
};

struct SkyboxFaceAnim {
    float rotation = 0.0f;
    float hue = 0.0f;
    float stretchX = 1.0f;
    float stretchY = 1.0f;
    float uvOffX = 0.0f;
    float uvOffY = 0.0f;
};

static constexpr const char* SKYBOX_FACE_NAMES[6] = {
    "right", "left", "top", "bottom", "front", "back"
};

class Skybox {
public:
    Skybox();
    ~Skybox();

    void init();
    bool loadConfig(const std::string& path = "config/skybox.json");
    void pollReload();
    void update(float dt);
    void render(const Camera& camera);

    bool isEnabled();

    // Per-map authored override owned by the environment runtime. `folder`
    // names a directory under assets/skybox; empty keeps the shipped config
    // faces. Returns false (and keeps the previous skybox) when the folder is
    // missing or does not contain all six face images.
    bool setFolderOverride(const std::string& folder, bool enabled);
    void setAuthoredSettings(bool enabled, float rotationSpeed, float hueSpeed,
                             float sx, float sy, float ox, float oy) {
        mAuthoredSettings = enabled;
        mAuthoredRotationSpeed = rotationSpeed;
        mAuthoredHueSpeed = hueSpeed;
        mUVScale = {sx, sy};
        mUVOffset = {ox, oy};
    }
    void clearOverride();
    bool overrideActive() const { return mOverrideActive; }
    const std::string& overrideFolder() const { return mOverrideFolder; }

private:
    bool loadCubemap();
    void destroyCubemap();
    void compileShader();
    void createMesh();
    void destroyMesh();
    void setUniforms();
    bool applyFolder(const std::string& folder);

    bool mEnabled = true;
    bool mInitialized = false;
    bool mOverrideActive = false;
    bool mOverrideEnabled = true;
    bool mOverrideFailed = false;
    bool mAuthoredSettings = false;
    float mAuthoredRotationSpeed = 0.0f;
    float mAuthoredHueSpeed = 0.0f;
    glm::vec2 mUVScale{1.0f}, mUVOffset{0.0f};
    std::string mOverrideFolder;
    std::string mFolder;
    float mGlobalRotationSpeed = 0.0f;
    float mGlobalHueSpeed = 0.0f;
    float mGlobalScaleX = 1.0f;
    float mGlobalScaleY = 1.0f;
    float mGlobalRotation = 0.0f;
    float mGlobalHue = 0.0f;

    SkyboxFaceConfig mFaces[6];
    SkyboxFaceAnim mFaceAnim[6];

    std::uint32_t mCubemapTex = 0;
    std::uint32_t mVAO = 0;
    std::uint32_t mVBO = 0;
    mimita::game::render::ShaderProgram mProgram;

    std::string mConfigPath;
    std::filesystem::file_time_type mConfigLastWrite;
};

extern Skybox gSkybox;
