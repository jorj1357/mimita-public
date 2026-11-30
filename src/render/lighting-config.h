#pragma once

#include <string>
#include <glm/glm.hpp>

struct LightingConfigData {
    glm::vec3 ambientColor{0.35f, 0.35f, 0.40f};
    float ambientIntensity = 1.0f;

    glm::vec3 lightDir = glm::normalize(glm::vec3(-0.35f, -0.1f, -1.0f));
    float diffuseStrength = 0.45f;

    float edgeDarkness = 0.10f;
    float edgeWidth = 1.2f;

    float aoDarkness = 0.05f;
    float aoContrast = 0.8f;

    float textureContrast = 1.02f;
    float textureBrightness = 1.35f;

    bool fogEnabled = false;
    float fogDensity = 0.002f;
    glm::vec3 fogColor{0.7f, 0.8f, 1.0f};
    // Distance fog wins over density when fogEndM > fogStartM. Zero/zero keeps
    // the exponential density path used by the Zombie Tower effect.
    float fogStartM = 0.0f;
    float fogEndM = 0.0f;

    float brightness = 1.0f;
    float contrast = 1.0f;
    float saturation = 1.0f;
    float gamma = 2.2f;
    float hueShift = 0.0f;

    bool aoEnabled = false;
    float aoStrength = 1.0f;
};

class LightingConfig {
public:
    static LightingConfig& instance();

    bool load(const std::string& path);
    void reset();

    bool checkFileChanged() const;
    bool pollReload();

    const LightingConfigData& data() const { return mData; }
    const std::string& path() const { return mPath; }

    // Per-map authored override. While active, every getter below resolves
    // through this data instead of the shipped config, so world shading and
    // shadows always agree. The environment runtime refreshes it each frame;
    // clearing it returns to the shipped config.
    void setAuthoredOverride(const LightingConfigData& data) {
        mAuthored = data;
        mAuthoredActive = true;
    }
    void clearAuthoredOverride() { mAuthoredActive = false; }
    bool authoredActive() const { return mAuthoredActive; }

    // Ambient
    glm::vec3 ambientColor() const { return effective().ambientColor * effective().ambientIntensity; }
    float ambientStrength() const { return 0.72f * effective().ambientIntensity; }
    glm::vec3 ambientRaw() const { return effective().ambientColor; }
    float ambientIntensity() const { return effective().ambientIntensity; }

    // Directional light
    glm::vec3 lightDir() const { return effective().lightDir; }
    float diffuseStrength() const { return effective().diffuseStrength; }

    // Edge
    float edgeDarkness() const { return effective().edgeDarkness; }
    float edgeWidth() const { return effective().edgeWidth; }

    // AO
    float aoDarkness() const { return effective().aoDarkness; }
    float aoContrast() const { return effective().aoContrast; }

    // Texture
    float textureContrast() const { return effective().textureContrast; }
    float textureBrightness() const { return effective().textureBrightness; }

    // Fog
    bool fogEnabled() const { return effective().fogEnabled; }
    float fogDensity() const { return effective().fogDensity; }
    glm::vec3 fogColor() const { return effective().fogColor; }
    float fogStartM() const { return effective().fogStartM; }
    float fogEndM() const { return effective().fogEndM; }

    // Post-processing
    float brightness() const { return effective().brightness; }
    float contrast() const { return effective().contrast; }
    float saturation() const { return effective().saturation; }
    float gamma() const { return effective().gamma; }
    float hueShift() const { return effective().hueShift; }

private:
    LightingConfig() = default;

    const LightingConfigData& effective() const {
        return mAuthoredActive ? mAuthored : mData;
    }

    LightingConfigData mData;
    LightingConfigData mAuthored;
    bool mAuthoredActive = false;
    std::string mPath;
    int64_t mLastModified = 0;
};
