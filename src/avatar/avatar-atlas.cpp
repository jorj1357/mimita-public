#include "map/map-mesh-types.h"
#include "entities/player-geometry.h"
#include "avatar.h"
#include "game/gl-resource-bridge-module.h"
#include "game/job-bridge-module.h"
#include "entities/player-avatar-animations.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <numeric>
#include <thread>

#include <nlohmann/json.hpp>

#include "avatar/character-manifest.h"
#include "avatar/character-registry.h"
#include "replay/replay-factory-worker.h"
extern nlohmann::json gAvatarBodypartOverrides;
extern bool gAvatarUseModelTransforms;
extern bool gAvatarCanonicalizePlayerModel;
extern std::vector<std::pair<std::string, std::string>> gAvatarRigExtraNodes;
struct Renderer;
extern Renderer* gRenderer;

static void fillAvatarRigExtraNodes(const AvatarRig& rig)
{
    gAvatarRigExtraNodes.clear();
    if (!rig.present) return;
    for (const auto& p : rig.parts) {
        if (p.physical) continue;
        gAvatarRigExtraNodes.emplace_back(p.name, p.node.empty() ? p.name : p.node);
    }
}

#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <GLFW/glfw3.h>

#include "entities/player.h"
#include "world/texture-store.h"
#include "devtools/terminal.h"
#include "debug/debug-log.h"
#include "debug/structured-log.h"
#include "cosmetic-system.h"
#include "stb_image.h"
#include "stb_image_resize2.h"
#include "render/render-command.h"

namespace r = mimita::game::render;

AvatarInstance::~AvatarInstance() {
    if (atlasTexture && gRenderer) {
        mimita::game::deleteTexture(atlasTexture);
    }
    atlasTexture = 0;
}

namespace {

constexpr int ATLAS_SIZE = 2000;
constexpr int CELL_SIZE = 313;
constexpr int GAP = 8;
constexpr int PADDING = 40;
constexpr int INSET = 2;
constexpr int USABLE = CELL_SIZE - INSET * 2;

// Default rotation applied to all avatar face textures.
// Set to 0 since projectedUV now uses consistent face-relative coordinates.
// Previously was 270 to compensate for inconsistent UV axes across faces.
constexpr float DEFAULT_TEXTURE_ROTATION = 0.0f;

// ── Coordinate system (Y-up, Z-forward GLTF convention) ──────────────
//   +Y = top        -Y = bottom
//   +Z = front      -Z = back
//   +X = right      -X = left
//
// faceColumn() maps mesh triangle normals to a canonical column index:
//   0 = top, 1 = bottom, 2 = front, 3 = back, 4 = left, 5 = right
//
// faceToAtlasColumn() remaps the mesh-relative column to the atlas column.
// Empirical testing with a debug avatar (red=front, green=back, blue=left,
// yellow=right, white=top, black=bottom) revealed that the mesh's X and Z
// normals are swapped relative to the logical face names. The side faces
// are rotated 90 degrees around Y. Top and bottom are correct.
//
// Observed mapping (before fix):
//   JSON head_front → mesh right face (+X normal → column 5 → atlas right)
//   JSON head_right → mesh front face (+Z normal → column 2 → atlas front)
//   JSON head_back  → mesh left face  (-X normal → column 4 → atlas left)
//   JSON head_left  → mesh back face  (-Z normal → column 3 → atlas back)
//   JSON head_top   → mesh top face   (+Y normal → column 0 → atlas top)  ✓
//   JSON head_bottom→ mesh bottom face(-Y normal → column 1 → atlas bottom) ✓
//
// Fix: remap side columns so that column 2 (from +Z normal) samples atlas
// column 5 (right), column 5 (from +X normal) samples atlas column 2 (front),
// etc. This produces the correct visual mapping.

int partRow(const std::string& name) {
    if (name == "head") return 0;
    if (name == "torso") return 1;
    if (name == "leftArm") return 2;
    if (name == "rightArm") return 3;
    if (name == "leftLeg") return 4;
    if (name == "rightLeg") return 5;
    return -1;
}

// Maps mesh triangle normal direction to a canonical face column (0-5).
// This function captures what the MESH considers top/bottom/front/back/etc.
int faceColumn(glm::vec3 normal) {
    glm::vec3 a = glm::abs(normal);
    if (a.y >= a.x && a.y >= a.z) return normal.y >= 0.0f ? 0 : 1;
    if (a.z >= a.x) return normal.z >= 0.0f ? 2 : 3;
    return normal.x <= 0.0f ? 4 : 5;
}

// Remaps the mesh-relative face column to the actual atlas column index.
// Top (0) and bottom (1) pass through unchanged.
// Side faces (2-5) are rotated 90 degrees around Y to match the observed
// physical orientation of the character model.
int faceToAtlasColumn(int face) {
    if (face <= 1) return face; // top/bottom: no remap
    // front(2)→right(5), back(3)→left(4), left(4)→back(3), right(5)→front(2)
    const int sideMap[] = {5, 4, 3, 2};
    return sideMap[face - 2];
}

const char* faceName(int column) {
    static const char* names[] = {"top", "bottom", "front", "back", "left", "right"};
    return names[std::clamp(column, 0, 5)];
}

glm::vec2 projectedUV(const Vertex& vertex, int face, glm::vec3 mn, glm::vec3 mx) {
    glm::vec3 size = glm::max(mx - mn, glm::vec3(0.0001f));
    glm::vec2 uv;
    // Each face uses consistent local axes: U along the horizontal, V along the vertical.
    // Top/bottom (0,1): horizontal plane = XZ, front/back (2,3): vertical plane = XY, left/right (4,5): vertical plane = ZY
    if (face <= 1)
        uv = {(vertex.pos.x - mn.x) / size.x, (vertex.pos.z - mn.z) / size.z};
    else if (face <= 3)
        uv = {(vertex.pos.x - mn.x) / size.x, (vertex.pos.y - mn.y) / size.y};
    else
        uv = {(vertex.pos.z - mn.z) / size.z, (vertex.pos.y - mn.y) / size.y};
    if (face == 1 || face == 3 || face == 5)
        uv.x = 1.0f - uv.x;
    return glm::clamp(uv, glm::vec2(0.0f), glm::vec2(1.0f));
}

glm::vec2 atlasUV(int row, int column, glm::vec2 local) {
    float x = (float)(PADDING + column * (CELL_SIZE + GAP) + INSET);
    float y = (float)(PADDING + row * (CELL_SIZE + GAP) + INSET);
    float usable = (float)USABLE;
    return {(x + local.x * usable) / (float)ATLAS_SIZE,
            (y + local.y * usable) / (float)ATLAS_SIZE};
}

int faceIndexForName(const std::string& name) {
    if (name == "top") return 0;
    if (name == "bottom") return 1;
    if (name == "front") return 2;
    if (name == "back") return 3;
    if (name == "left") return 4;
    if (name == "right") return 5;
    return -1;
}

// ── Per-face texture transforms ──────────────────────────────────────
static void applyHSB(unsigned char* pixel, float hueShift, float saturation, float brightness) {
    float r = pixel[0] / 255.0f;
    float g = pixel[1] / 255.0f;
    float b = pixel[2] / 255.0f;

    if (hueShift != 0.0f) {
        float angle = glm::radians(hueShift);
        float c = std::cos(angle);
        float s = std::sin(angle);
        float nr = r * (0.213f + c * 0.787f - s * 0.213f) + g * (0.715f - c * 0.715f - s * 0.715f) + b * (0.072f - c * 0.072f + s * 0.928f);
        float ng = r * (0.213f - c * 0.213f + s * 0.143f) + g * (0.715f + c * 0.285f + s * 0.140f) + b * (0.072f - c * 0.072f - s * 0.283f);
        float nb = r * (0.213f - c * 0.213f - s * 0.787f) + g * (0.715f - c * 0.715f + s * 0.715f) + b * (0.072f + c * 0.928f + s * 0.072f);
        r = nr; g = ng; b = nb;
    }

    if (saturation != 0.0f) {
        float satMul = 1.0f + saturation / 10.0f;
        float gray = 0.299f * r + 0.587f * g + 0.114f * b;
        r = gray + (r - gray) * satMul;
        g = gray + (g - gray) * satMul;
        b = gray + (b - gray) * satMul;
    }

    if (brightness != 0.0f) {
        float briMul = 1.0f + brightness / 10.0f;
        r *= briMul;
        g *= briMul;
        b *= briMul;
    }

    pixel[0] = (unsigned char)std::clamp(r * 255.0f, 0.0f, 255.0f);
    pixel[1] = (unsigned char)std::clamp(g * 255.0f, 0.0f, 255.0f);
    pixel[2] = (unsigned char)std::clamp(b * 255.0f, 0.0f, 255.0f);
}

static void applyContrast(unsigned char* pixel, float contrast) {
    if (std::abs(contrast - 1.0f) < 0.0001f) return;
    for (int channel = 0; channel < 3; ++channel) {
        const float normalized = pixel[channel] / 255.0f;
        const float adjusted = (normalized - 0.5f) * contrast + 0.5f;
        pixel[channel] = (unsigned char)std::clamp(adjusted * 255.0f, 0.0f, 255.0f);
    }
}

static void rotateImage(std::vector<unsigned char>& pixels, int size, float rotationDeg) {
    float rot = fmod(rotationDeg, 360.0f);
    if (rot < 0.0f) rot += 360.0f;
    if (rot < 0.001f || rot > 359.999f) return;

    float rad = glm::radians(rot);
    float cosA = std::cos(rad);
    float sinA = std::sin(rad);
    float half = size * 0.5f;

    std::vector<unsigned char> tmp = pixels;
    for (int y = 0; y < size; ++y) {
        for (int x = 0; x < size; ++x) {
            float sx = (x - half) * cosA - (y - half) * sinA + half;
            float sy = (x - half) * sinA + (y - half) * cosA + half;

            // Bilinear interpolation with clamp-to-edge
            int ix = (int)sx;
            int iy = (int)sy;
            float fx = sx - ix;
            float fy = sy - iy;
            if (ix < 0) { ix = 0; fx = 0.0f; }
            if (iy < 0) { iy = 0; fy = 0.0f; }
            if (ix >= size - 1) { ix = size - 2; fx = 1.0f; }
            if (iy >= size - 1) { iy = size - 2; fy = 1.0f; }

            const unsigned char* p00 = &tmp[(iy * size + ix) * 4];
            const unsigned char* p10 = &tmp[(iy * size + (ix + 1)) * 4];
            const unsigned char* p01 = &tmp[((iy + 1) * size + ix) * 4];
            const unsigned char* p11 = &tmp[((iy + 1) * size + (ix + 1)) * 4];

            unsigned char* dst = &pixels[(y * size + x) * 4];
            for (int c = 0; c < 4; ++c) {
                float v = (1.0f - fx) * (1.0f - fy) * p00[c]
                        + fx * (1.0f - fy) * p10[c]
                        + (1.0f - fx) * fy * p01[c]
                        + fx * fy * p11[c];
                dst[c] = (unsigned char)std::clamp(std::round(v), 0.0f, 255.0f);
            }
        }
    }
}

// Apply scale and offset by sampling a sub-rect from the source image.
// Scale operates around the center of the face. Offset shifts the sampling window.
// Applied BEFORE rotation and HSB in the rendering pipeline.
static void applyScaleAndOffset(std::vector<unsigned char>& pixels,
                                 int srcW, int srcH,
                                 float scaleX, float scaleY,
                                 float offsetX, float offsetY)
{
    if (scaleX < 0.001f) scaleX = 0.001f;
    if (scaleY < 0.001f) scaleY = 0.001f;

    int sampW = std::max(1, (int)(srcW / scaleX));
    int sampH = std::max(1, (int)(srcH / scaleY));

    int cx = srcW / 2 + (int)offsetX;
    int cy = srcH / 2 + (int)offsetY;

    int sx = cx - sampW / 2;
    int sy = cy - sampH / 2;
    if (sx < 0) sx = 0;
    if (sy < 0) sy = 0;
    if (sx + sampW > srcW) sampW = srcW - sx;
    if (sy + sampH > srcH) sampH = srcH - sy;
    if (sampW <= 0 || sampH <= 0) {
        pixels.assign(USABLE * USABLE * 4, 0);
        return;
    }

    if (sx == 0 && sy == 0 && sampW == srcW && sampH == srcH) {
        if (srcW != USABLE || srcH != USABLE) {
            std::vector<unsigned char> resized(USABLE * USABLE * 4);
            stbir_resize_uint8_linear(pixels.data(), srcW, srcH, 0, resized.data(), USABLE, USABLE, 0, STBIR_RGBA);
            pixels = std::move(resized);
        }
        return;
    }

    std::vector<unsigned char> cropped(sampW * sampH * 4);
    for (int y = 0; y < sampH; ++y)
        std::memcpy(&cropped[y * sampW * 4], &pixels[(sy + y) * srcW * 4 + sx * 4], sampW * 4);

    if (sampW == USABLE && sampH == USABLE) {
        pixels.resize(USABLE * USABLE * 4);
        std::memcpy(pixels.data(), cropped.data(), USABLE * USABLE * 4);
    } else {
        std::vector<unsigned char> resized(USABLE * USABLE * 4);
        stbir_resize_uint8_linear(cropped.data(), sampW, sampH, 0, resized.data(), USABLE, USABLE, 0, STBIR_RGBA);
        pixels = std::move(resized);
    }
}

static void applyCrop(std::vector<unsigned char>& pixels, int srcW, int srcH) {
    if (srcW == USABLE && srcH == USABLE) return;
    float scale = std::max((float)USABLE / srcW, (float)USABLE / srcH);
    int newW = (int)(srcW * scale);
    int newH = (int)(srcH * scale);
    std::vector<unsigned char> scaled(newW * newH * 4);
    stbir_resize_uint8_linear(pixels.data(), srcW, srcH, 0, scaled.data(), newW, newH, 0, STBIR_RGBA);

    int cropX = (newW - USABLE) / 2;
    int cropY = (newH - USABLE) / 2;
    std::vector<unsigned char> cropped(USABLE * USABLE * 4, 0);
    for (int y = 0; y < USABLE && cropY + y < newH; ++y)
        for (int x = 0; x < USABLE && cropX + x < newW; ++x)
            for (int c = 0; c < 4; ++c)
                cropped[(y * USABLE + x) * 4 + c] = scaled[((cropY + y) * newW + (cropX + x)) * 4 + c];
    pixels.assign(cropped.begin(), cropped.end());
}

} // anonymous namespace

// CPU-only phase: build atlas pixels without any GL calls.
// Thread-safe if avatar def and basePath are not mutated during the call.
static std::vector<unsigned char> buildAtlasPixels(const AvatarDefinition& avatar, const std::string& basePath) {
    AvatarDefinition mutableAvatar = avatar;
    if (!mutableAvatar.advancedMode) {
        mutableAvatar.expandSimple();
    }

    std::vector<unsigned char> atlasPixels(ATLAS_SIZE * ATLAS_SIZE * 4, 0);

    const std::string parts[] = {"head", "torso", "leftArm", "rightArm", "leftLeg", "rightLeg"};
    const std::string faces[] = {"top", "bottom", "front", "back", "left", "right"};
    FaceVector AvatarDefinition::*partPtrs[] = {
        &AvatarDefinition::head, &AvatarDefinition::torso,
        &AvatarDefinition::leftArm, &AvatarDefinition::rightArm,
        &AvatarDefinition::leftLeg, &AvatarDefinition::rightLeg
    };

    for (int pi = 0; pi < 6; ++pi) {
        const FaceVector& part = mutableAvatar.*partPtrs[pi];
        for (int fi = 0; fi < 6; ++fi) {
            const FaceSettings& fs = part.byName(faces[fi]);
            std::string path = fs.texture;
            if (path.empty()) continue;

            std::string fullPath = path;
            if (!std::filesystem::path(fullPath).is_absolute())
                fullPath = basePath + "/" + path;
            if (!std::filesystem::exists(fullPath)) continue;

            int w, h, n;
            unsigned char* data = stbi_load(fullPath.c_str(), &w, &h, &n, 4);
            if (!data) continue;

            bool hasScaleOffset = (fs.transform.scaleX != 1.0f || fs.transform.scaleY != 1.0f ||
                                   fs.transform.offsetX != 0.0f || fs.transform.offsetY != 0.0f);

            std::vector<unsigned char> cellPixels;
            if (hasScaleOffset) {
                cellPixels.assign(data, data + w * h * 4);
                stbi_image_free(data);
                applyScaleAndOffset(cellPixels, w, h,
                                    fs.transform.scaleX, fs.transform.scaleY,
                                    fs.transform.offsetX, fs.transform.offsetY);
            } else if (fs.transform.stretchMode == 1) {
                cellPixels.assign(data, data + w * h * 4);
                stbi_image_free(data);
                applyCrop(cellPixels, w, h);
            } else {
                std::vector<unsigned char> scaled(USABLE * USABLE * 4);
                if (w != USABLE || h != USABLE)
                    stbir_resize_uint8_linear(data, w, h, 0, scaled.data(), USABLE, USABLE, 0, STBIR_RGBA);
                else
                    std::memcpy(scaled.data(), data, USABLE * USABLE * 4);
                stbi_image_free(data);
                cellPixels = std::move(scaled);
            }

            float totalRotation = DEFAULT_TEXTURE_ROTATION;
            if (fs.transform.rotation != 0.0f)
                totalRotation = fmod(totalRotation + fs.transform.rotation, 360.0f);
            if (totalRotation != 0.0f)
                rotateImage(cellPixels, USABLE, totalRotation);

            float opacity = 1.0f - std::clamp(fs.transform.transparency, 0.0f, 1.0f);
            if (fs.transform.color != glm::vec3(1.0f) || opacity < 1.0f) {
                for (int py = 0; py < USABLE; ++py)
                    for (int px = 0; px < USABLE; ++px) {
                        unsigned char* p = &cellPixels[(py * USABLE + px) * 4];
                        p[0] = (unsigned char)std::clamp(p[0] * fs.transform.color.r, 0.0f, 255.0f);
                        p[1] = (unsigned char)std::clamp(p[1] * fs.transform.color.g, 0.0f, 255.0f);
                        p[2] = (unsigned char)std::clamp(p[2] * fs.transform.color.b, 0.0f, 255.0f);
                        if (opacity < 1.0f)
                            p[3] = (unsigned char)((float)p[3] * opacity);
                    }
            }

            if (fs.transform.hueShift != 0.0f || fs.transform.saturation != 0.0f || fs.transform.brightness != 0.0f ||
                fs.transform.contrast != 1.0f) {
                for (int py = 0; py < USABLE; ++py)
                    for (int px = 0; px < USABLE; ++px)
                    {
                        unsigned char* pixel = &cellPixels[(py * USABLE + px) * 4];
                        applyHSB(pixel, fs.transform.hueShift, fs.transform.saturation, fs.transform.brightness);
                        applyContrast(pixel, fs.transform.contrast);
                    }
            }

            int cellX = PADDING + fi * (CELL_SIZE + GAP) + INSET;
            int cellY = PADDING + pi * (CELL_SIZE + GAP) + INSET;
            for (int y = 0; y < USABLE; ++y) {
                std::memcpy(
                    &atlasPixels[((cellY + y) * ATLAS_SIZE + cellX) * 4],
                    &cellPixels[y * USABLE * 4],
                    USABLE * 4
                );
            }
        }
    }
    return atlasPixels;
}

bool AvatarSystem::buildAtlas(Player& player, bool reloadTextures) {
    // Reuse the existing atlas texture when the avatar definition has not
    // changed since it was built. Multiple remote-player replicas share the
    // same avatar, so recreating one should not rebuild the whole atlas.
    if (!reloadTextures && mAtlasTexture != 0 &&
        mLastAtlasAvatarName == mAvatarName &&
        mLastAtlasBuildGeneration == mAtlasGeneration)
    {
        printf("[AVATAR CACHE] atlas=%s generation=%d result=hit\n",
               mAvatarName.c_str(), mAtlasGeneration);
        return true;
    }

    mAtlasGeneration++;
    mLastAtlasAvatarName = mAvatarName;
    mLastAtlasBuildGeneration = mAtlasGeneration;
    printf("[AVATAR ATLAS] buildAtlas: advancedMode=%d relayTextures=%d generation=%d\n",
           (int)mAvatar.advancedMode, (int)reloadTextures, mAtlasGeneration);

    std::vector<unsigned char> atlasPixels = buildAtlasPixels(mAvatar, mBasePath);

    // Dedicated servers have no resident renderer — skip GPU texture upload.
    // The hot DLL's static GLFW cannot see the resident context, so gRenderer is
    // the reliable availability signal.
    if (!gRenderer) {
        printf("[AVATAR ATLAS] headless server, skipping GL texture upload for %s\n", mAvatarName.c_str());
        return true;
    }

    if (mAtlasTexture) {
        mimita::game::deleteTexture(mAtlasTexture);
        mAtlasTexture = 0;
    }

    mAtlasTexture = mimita::game::genTexture();
    r::bindTexture(r::TextureTarget::Texture2D, mAtlasTexture);
    r::texParameteri(r::TextureTarget::Texture2D, r::TextureParameter::WrapS,
                     r::TextureValue::ClampToEdge);
    r::texParameteri(r::TextureTarget::Texture2D, r::TextureParameter::WrapT,
                     r::TextureValue::ClampToEdge);
    r::texParameteri(r::TextureTarget::Texture2D, r::TextureParameter::MinFilter,
                     r::TextureValue::LinearMipmapLinear);
    r::texParameteri(r::TextureTarget::Texture2D, r::TextureParameter::MagFilter,
                     r::TextureValue::Nearest);
    r::pixelStorei(r::PixelStoreParameter::UnpackAlignment, 1);
    r::texImage2D(r::TextureTarget::Texture2D, 0, r::TextureFormat::RGBA,
                  ATLAS_SIZE, ATLAS_SIZE, 0, r::PixelFormat::RGBA,
                  r::PixelType::UnsignedByte, atlasPixels.data());
    r::generateMipmap(r::TextureTarget::Texture2D);
    r::pixelStorei(r::PixelStoreParameter::UnpackAlignment, 4);

    printf("[AVATAR ATLAS] Built atlas texture ID=%u for %s\n", mAtlasTexture, mAvatarName.c_str());
    Terminal::instance().addLog("[AVATAR] Built atlas texture for: " + mAvatarName);
    return true;
}

void AvatarSystem::requestAtlasBuild(Player& player) {
    if (!mHasAvatar || mAvatarName.empty()) return;
    if (mAtlasThreadRunning.load()) return;
    if (mPendingAtlas && mPendingAtlas->ready.load()) return;

    mPendingAtlas = std::make_unique<PendingAtlasResult>();
    mPendingAvatarName = mAvatarName;
    mPendingAtlasGeneration = mAtlasGeneration;

    AvatarDefinition avatarCopy = mAvatar;
    std::string basePathCopy = mBasePath;
    PendingAtlasResult* result = mPendingAtlas.get();

    mAtlasThreadRunning = true;
    mimita::game::runDetached([result, avatarCopy, basePathCopy]() {
        result->pixels = buildAtlasPixels(avatarCopy, basePathCopy);
        result->ready = true;
    }, "avatar-atlas");
}

void AvatarSystem::finalizeAtlasIfReady(Player& player) {
    if (!mPendingAtlas || !mPendingAtlas->ready.load()) return;

    // Discard stale pending atlas if a synchronous build happened since build was requested
    if (mPendingAtlasGeneration != mAtlasGeneration) {
        mPendingAtlas.reset();
        // The edit that made this result stale may have happened while the
        // worker was running.  Start a replacement immediately from the
        // newest in-memory avatar instead of leaving the preview on the old
        // atlas or blocking future requests behind the completed result.
        mAtlasThreadRunning = false;
        requestAtlasBuild(player);
        return;
    }

    // Upload atlas texture to GPU once (when thread is done)
    if (mAtlasThreadRunning.load()) {
        mAtlasThreadRunning = false;

        if (mAtlasTexture) {
            mimita::game::deleteTexture(mAtlasTexture);
            mAtlasTexture = 0;
        }

        mAtlasTexture = mimita::game::genTexture();
        r::bindTexture(r::TextureTarget::Texture2D, mAtlasTexture);
        r::texParameteri(r::TextureTarget::Texture2D, r::TextureParameter::WrapS,
                         r::TextureValue::ClampToEdge);
        r::texParameteri(r::TextureTarget::Texture2D, r::TextureParameter::WrapT,
                         r::TextureValue::ClampToEdge);
        r::texParameteri(r::TextureTarget::Texture2D, r::TextureParameter::MinFilter,
                         r::TextureValue::LinearMipmapLinear);
        r::texParameteri(r::TextureTarget::Texture2D, r::TextureParameter::MagFilter,
                         r::TextureValue::Nearest);
        r::pixelStorei(r::PixelStoreParameter::UnpackAlignment, 1);
        r::texImage2D(r::TextureTarget::Texture2D, 0, r::TextureFormat::RGBA,
                      ATLAS_SIZE, ATLAS_SIZE, 0, r::PixelFormat::RGBA,
                      r::PixelType::UnsignedByte, mPendingAtlas->pixels.data());
        r::generateMipmap(r::TextureTarget::Texture2D);
        r::pixelStorei(r::PixelStoreParameter::UnpackAlignment, 4);

        printf("[AVATAR ATLAS] Async atlas texture ready ID=%u for %s\n", mAtlasTexture, mAvatarName.c_str());
    }

    // Retry application every frame until model is ready
    if (player.modelLoaded && !player.geometry().physicalBody.parts.empty()) {
        applyAtlasToPlayer(player);
        mPendingAtlas.reset();
    }
}

bool AvatarSystem::applyAtlasToPlayer(Player& player) {
    printf("[AVATAR ATLAS] applyAtlasToPlayer: mAtlasTexture=%u parts=%zu partMeshes=%zu\n",
           mAtlasTexture, player.geometry().physicalBody.parts.size(), player.geometry().physicalBody.partMeshes.size());
    if (!mAtlasTexture) {
        printf("[AVATAR ATLAS] No atlas texture to apply!\n");
        return false;
    }

    for (size_t partIndex = 0; partIndex < player.geometry().physicalBody.parts.size(); ++partIndex) {
        if (partIndex >= player.geometry().physicalBody.partMeshes.size())
            break;
        const std::string& name = player.geometry().physicalBody.parts[partIndex].name;
        const int row = partRow(name);
        printf("[AVATAR ATLAS]  part[%zu] name='%s' row=%d verts=%zu\n",
               partIndex, name.c_str(), row, player.geometry().physicalBody.partMeshes[partIndex].verts.size());
        if (row < 0) {
            printf("[AVATAR ATLAS]  SKIP: unknown part name\n");
            continue;
        }

        Mesh& mesh = player.geometry().physicalBody.partMeshes[partIndex];
        if (mesh.verts.empty()) continue;

        glm::vec3 mn = mesh.verts[0].pos;
        glm::vec3 mx = mesh.verts[0].pos;
        for (const Vertex& v : mesh.verts) {
            mn = glm::min(mn, v.pos);
            mx = glm::max(mx, v.pos);
        }

        for (size_t i = 0; i + 2 < mesh.verts.size(); i += 3) {
            glm::vec3 normal = mesh.verts[i].normal + mesh.verts[i + 1].normal + mesh.verts[i + 2].normal;
            if (glm::dot(normal, normal) < 0.000001f)
                normal = glm::cross(mesh.verts[i + 1].pos - mesh.verts[i].pos,
                                    mesh.verts[i + 2].pos - mesh.verts[i].pos);
            // Get the mesh-relative face column from the triangle normal
            const int meshFace = faceColumn(normal);
            // Remap to atlas column to correct for mesh coordinate system offset
            const int atlasCol = faceToAtlasColumn(meshFace);
            for (size_t v = i; v < i + 3; ++v)
                mesh.verts[v].uv = atlasUV(row, atlasCol, projectedUV(mesh.verts[v], meshFace, mn, mx));
        }

        for (Mesh::Batch& batch : mesh.batches)
            batch.texture = mAtlasTexture;
    }

    printf("[AVATAR ATLAS] bodyPartMeshes copied (%zu parts)\n", player.geometry().physicalBody.partMeshes.size());
    player.geometry().bodyPartMeshes = player.geometry().physicalBody.partMeshes;
    player.markAvatarAtlasUvsApplied();
    Terminal::instance().addLog("[AVATAR] Applied atlas to player");
    return true;
}

void AvatarSystem::requestModelLoad(Player& player) {
    if (!mHasAvatar || mAvatarName.empty()) return;
    if (player.modelLoaded) return;
    if (player.mPendingModel) return; // thread already started

    // Startup loads avatar metadata before the renderer starts the async
    // model request.  Attach the cached identity and cosmetic slots here so
    // the model-ready callback can finalize them without avatar.reload.
    if (!player.avatarInstance) {
        player.avatarInstance = getOrLoadAvatar(mAvatarName);
        if (player.avatarInstance)
            player.setCosmetics(player.avatarInstance->definition.cosmetics);
    }

    // The startup renderer reaches this lazy path directly, without first
    // calling applyToPlayer(). Preserve the avatar's body-part transforms for
    // both default and custom model loads.
    if (!mAvatar.bodypartOverrides.is_null())
        gAvatarBodypartOverrides = mAvatar.bodypartOverrides;

    // Use avatar's custom model path, or fall back to default character GLB
    std::string modelPath;
    if (!mAvatar.playerModel.empty()) {
        modelPath = mAvatar.playerModel;
        printf("[AVATAR] Requesting async model load: %s\n", modelPath.c_str());
    } else {
        // Resolve default character's GLB path for async loading
        std::string charName = player.mCharacterName;
        if (charName.empty()) charName = "DefaultGuy";
        const CharacterManifest* manifest = CharacterRegistry::instance().get(charName);
        if (manifest) {
            modelPath = "Characters/" + charName + "/" + manifest->model;
            printf("[AVATAR] Requesting async default model load: %s\n", modelPath.c_str());
        } else {
            modelPath = "assets/entity/player/default/mimita-char-no-animations-v4.glb";
        }
    }

    if (modelPath.empty() ||
        !std::filesystem::exists(std::filesystem::path(modelPath)))
    {
        modelPath = "assets/entity/player/default/mimita-char-no-animations-v4.glb";
    }

    if (!modelPath.empty())
        player.requestModelLoad(modelPath);
}

// ── Per-instance avatar system ────────────────────────────────────────

std::string AvatarSystem::resolveAvatarName(const std::string& name) const {
    if (name.empty())
        return name;
    const std::string direct = AvatarSystem::avatarPath(name);
    std::error_code directError;
    if (std::filesystem::exists(direct, directError))
        return name;
    // The snapshot wire field is intentionally compact. Remote avatar ids are
    // longer than the wire field, so resolve a unique local folder by prefix.
    if (name.rfind("remote_", 0) != 0)
        return name;
    std::error_code rootError;
    const std::filesystem::path root("assets/avatars");
    if (!std::filesystem::is_directory(root, rootError))
        return name;
    std::string match;
    for (const auto& entry : std::filesystem::directory_iterator(root, rootError)) {
        if (rootError || !entry.is_directory())
            continue;
        const std::string candidate = entry.path().filename().string();
        if (candidate.size() <= name.size() ||
            candidate.compare(0, name.size(), name) != 0)
            continue;
        if (!match.empty()) {
            StructuredLogger::instance().writeEvent(
                StructuredCategory::Avatar, StructuredLevel::Important,
                "npc.avatar.resolve", name,
                "remote avatar prefix matched multiple local folders",
                0,
                nlohmann::json{{"requested", name}, {"first", match},
                               {"second", candidate}, {"resolved", false}},
                __FILE__, __LINE__, __FUNCTION__);
            return name;
        }
        match = candidate;
    }
    if (!match.empty()) {
        StructuredLogger::instance().writeEvent(
            StructuredCategory::Avatar, StructuredLevel::Important,
            "npc.avatar.resolve", name,
            "resolved truncated remote avatar name by unique folder prefix",
            0,
            nlohmann::json{{"requested", name}, {"resolved_name", match},
                           {"resolved", true}},
            __FILE__, __LINE__, __FUNCTION__);
        return match;
    }
    return name;
}

AvatarInstance* AvatarSystem::getOrLoadAvatar(const std::string& name) {
    if (name.empty()) return nullptr;
    const std::string resolvedName = resolveAvatarName(name);
    auto it = mCache.find(resolvedName);
    if (it != mCache.end()) {
        Debug::log(Debug::Category::Avatar, "[AVATAR CACHE] hit: %s atlas=%u\n",
                   name.c_str(), it->second->atlasTexture);
        return it->second.get();
    }
    auto stateIt = mLoadStates.find(resolvedName);
    if (stateIt != mLoadStates.end())
    {
        const int attempts = mAvatarLoadAttempts[resolvedName];
        const auto retryIt = mAvatarRetryAfter.find(resolvedName);
        long long retryInMs = 0;
        if (retryIt != mAvatarRetryAfter.end()) {
            const auto remaining = std::chrono::duration_cast<std::chrono::milliseconds>(
                retryIt->second - std::chrono::steady_clock::now()).count();
            retryInMs = std::max<long long>(0, remaining);
        }
        StructuredLogger::instance().writeEvent(
            StructuredCategory::Avatar, StructuredLevel::Important,
            "avatar.cache.pending-or-failed", resolvedName,
            "avatar requested while cache state is not ready",
            0,
            {{"avatar", resolvedName},
             {"load_state", static_cast<int>(stateIt->second)},
             {"cache_ready", false},
             {"attempts", attempts},
             {"retry_in_ms", retryInMs},
             {"failure_reason", mAvatarLoadFailureReason[resolvedName]}},
            __FILE__, __LINE__, __FUNCTION__);
        return nullptr;
    }
    Debug::warn(Debug::Category::Avatar, "[AVATAR CACHE] miss: %s (queued)\n", resolvedName.c_str());
    queueAvatarLoad(resolvedName, false);
    return nullptr;
}

bool AvatarSystem::queueAvatarLoad(const std::string& name, bool retry) {
    mLoadStates[name] = AvatarLoadState::Loading;
    const int attempt = ++mAvatarLoadAttempts[name];
    mAvatarRetryAfter.erase(name);
    if (!mBackgroundWorker) {
        mLoadStates[name] = AvatarLoadState::Failed;
        mAvatarLoadFailureReason[name] = "no_worker";
        Debug::warn(Debug::Category::Avatar, "[AVATAR ASYNC] unavailable avatar='%s' reason=no_worker\n", name.c_str());
        return false;
    }
    const std::string basePath = AvatarSystem::avatarPath(name);
    const std::string jsonPath = basePath + "/avatar.json";
    const bool accepted = mBackgroundWorker->enqueue([this, name, basePath, jsonPath, attempt]() {
        PendingAvatarLoad pending;
        pending.name = name;
        pending.definition.clear();
        pending.definition.name = name;
        pending.definition.basePath = basePath;
        pending.success = parseAvatarJson(jsonPath, basePath, pending.definition);
        if (pending.success)
        {
            pending.atlasPixels = buildAtlasPixels(pending.definition, basePath);
        }
        else
        {
            std::error_code ec;
            const auto size = std::filesystem::exists(jsonPath, ec)
                ? std::filesystem::file_size(jsonPath, ec) : 0ull;
            pending.error = std::filesystem::exists(jsonPath, ec)
                ? "avatar_json_parse_failed" : "avatar_json_missing";
            pending.error += " path=" + jsonPath + " bytes=" + std::to_string(size);
        }
        std::lock_guard<std::mutex> lock(mPendingAvatarMutex);
        mPendingAvatarLoads.push_back(std::move(pending));
    });
    if (!accepted) {
        mLoadStates[name] = AvatarLoadState::Failed;
        mRetryableAvatarLoads.insert(name);
        mAvatarRetryAfter[name] = std::chrono::steady_clock::now() + std::chrono::milliseconds(500);
        mAvatarLoadFailureReason[name] = "worker_queue_full";
        Debug::warn(Debug::Category::Avatar, "[AVATAR ASYNC] queue rejected avatar='%s' reason=worker_queue_full\n", name.c_str());
        StructuredLogger::instance().writeEvent(
            StructuredCategory::Avatar, StructuredLevel::Important,
            "avatar.load.queue-rejected", name,
            "avatar load will retry after background worker capacity is available", 0,
            nlohmann::json{{"avatar", name}, {"retry", true},
                           {"retry_attempt", retry},
                           {"attempt", attempt},
                           {"queue_depth", mBackgroundWorker->queueDepth()},
                           {"queue_limit", ReplaySaveWorker::kMaxQueuedJobs},
                           {"reason", "worker_queue_full"}});
    } else {
        Debug::log(Debug::Category::Avatar, "[AVATAR ASYNC] queued avatar='%s' attempt=%d retry=%d worker=low_priority\n", name.c_str(), attempt, (int)retry);
        StructuredLogger::instance().writeEvent(
            StructuredCategory::Avatar, StructuredLevel::Verbose,
            "avatar.load.queued", name,
            retry ? "retryable avatar load queued" : "avatar load queued", 0,
            nlohmann::json{{"avatar", name}, {"retry", retry},
                           {"attempt", attempt},
                           {"queue_depth", mBackgroundWorker->queueDepth()},
                           {"queue_limit", ReplaySaveWorker::kMaxQueuedJobs}});
    }
    return accepted;
}

bool AvatarSystem::isAvatarLoadPending(const std::string& name) const {
    auto it = mLoadStates.find(name);
    return it != mLoadStates.end() &&
        (it->second == AvatarLoadState::Queued ||
         it->second == AvatarLoadState::Loading);
}

void AvatarSystem::pollBackgroundAvatarLoads() {
    if (mBackgroundWorker &&
        mBackgroundWorker->queueDepth() < ReplaySaveWorker::kMaxQueuedJobs &&
        !mRetryableAvatarLoads.empty())
    {
        const auto now = std::chrono::steady_clock::now();
        std::vector<std::string> due;
        for (const std::string& name : mRetryableAvatarLoads)
        {
            const auto retryIt = mAvatarRetryAfter.find(name);
            if (retryIt == mAvatarRetryAfter.end() || retryIt->second <= now)
                due.push_back(name);
            if ((int)due.size() >= 4)
                break;
        }
        for (const std::string& name : due)
        {
            mRetryableAvatarLoads.erase(name);
            mAvatarRetryAfter.erase(name);
            mLoadStates.erase(name);
            queueAvatarLoad(name, true);
        }
    }

    PendingAvatarLoad pending;
    {
        std::lock_guard<std::mutex> lock(mPendingAvatarMutex);
        if (mPendingAvatarLoads.empty()) return;
        pending = std::move(mPendingAvatarLoads.front());
        mPendingAvatarLoads.pop_front();
    }
    if (!pending.success) {
        constexpr int kMaxAvatarLoadAttempts = 5;
        const int attempts = mAvatarLoadAttempts[pending.name];
        mAvatarLoadFailureReason[pending.name] = pending.error;
        if (attempts < kMaxAvatarLoadAttempts)
        {
            const int backoffMs = std::min(4000, 500 << std::max(0, attempts - 1));
            mLoadStates[pending.name] = AvatarLoadState::Failed;
            mRetryableAvatarLoads.insert(pending.name);
            mAvatarRetryAfter[pending.name] =
                std::chrono::steady_clock::now() + std::chrono::milliseconds(backoffMs);
            Debug::warn(Debug::Category::Avatar,
                "[AVATAR ASYNC] failed avatar='%s' attempt=%d reason=%s retry_in_ms=%d\n",
                pending.name.c_str(), attempts, pending.error.c_str(), backoffMs);
            StructuredLogger::instance().writeEvent(
                StructuredCategory::Avatar, StructuredLevel::Important,
                "avatar.load.retry-scheduled", pending.name,
                "avatar metadata or atlas preparation failed; retry scheduled", 0,
                nlohmann::json{{"avatar", pending.name}, {"reason", pending.error},
                               {"attempt", attempts},
                               {"max_attempts", kMaxAvatarLoadAttempts},
                               {"retry_in_ms", backoffMs},
                               {"fallback", true}});
            return;
        }

        mRetryableAvatarLoads.erase(pending.name);
        mAvatarRetryAfter.erase(pending.name);
        mLoadStates[pending.name] = AvatarLoadState::Failed;
        Debug::warn(Debug::Category::Avatar,
            "[AVATAR ASYNC] failed avatar='%s' attempt=%d reason=%s fallback=1 permanent=1\n",
            pending.name.c_str(), attempts, pending.error.c_str());
        StructuredLogger::instance().writeEvent(
            StructuredCategory::Avatar, StructuredLevel::Important,
            "avatar.load.failed", pending.name, "avatar metadata or atlas preparation failed", 0,
            nlohmann::json{{"avatar", pending.name}, {"reason", pending.error},
                           {"attempt", attempts},
                           {"max_attempts", kMaxAvatarLoadAttempts},
                           {"fallback", true}, {"permanent", true}});
        return;
    }
    auto inst = std::make_unique<AvatarInstance>();
    inst->name = pending.name;
    inst->basePath = pending.definition.basePath;
    inst->definition = std::move(pending.definition);
    inst->preparedAtlasPixels = std::move(pending.atlasPixels);
    mCache[pending.name] = std::move(inst);
    mLoadStates[pending.name] = AvatarLoadState::Ready;
    mRetryableAvatarLoads.erase(pending.name);
    mAvatarRetryAfter.erase(pending.name);
    mAvatarLoadAttempts.erase(pending.name);
    mAvatarLoadFailureReason.erase(pending.name);
    Debug::log(Debug::Category::Avatar,
        "[AVATAR ASYNC] ready avatar='%s' atlas_pixels=%zu\n",
        pending.name.c_str(), mCache[pending.name]->preparedAtlasPixels.size());
    StructuredLogger::instance().writeEvent(
        StructuredCategory::Avatar, StructuredLevel::Important,
        "avatar.load.ready", pending.name, "avatar metadata and atlas prepared", 0,
        nlohmann::json{{"avatar", pending.name},
                       {"atlas_pixels", mCache[pending.name]->preparedAtlasPixels.size()}});
}

bool AvatarSystem::buildAtlasForInstance(AvatarInstance& inst, bool reloadTextures) {
    if (!reloadTextures && inst.atlasTexture != 0 && inst.atlasGeneration >= 0) {
        Debug::log(Debug::Category::Avatar, "[AVATAR ATLAS] instance cache hit: %s atlas=%u gen=%d\n",
                   inst.name.c_str(), inst.atlasTexture, inst.atlasGeneration);
        return true;
    }

    inst.atlasGeneration++;
    Debug::warn(Debug::Category::Avatar, "[AVATAR ATLAS] buildAtlasForInstance: %s gen=%d reload=%d\n",
                inst.name.c_str(), inst.atlasGeneration, (int)reloadTextures);

    std::vector<unsigned char> atlasPixels = std::move(inst.preparedAtlasPixels);
    if (atlasPixels.empty())
        atlasPixels = buildAtlasPixels(inst.definition, inst.basePath);

    if (!gRenderer) return true;

    if (inst.atlasTexture) {
        mimita::game::deleteTexture(inst.atlasTexture);
        inst.atlasTexture = 0;
    }

    inst.atlasTexture = mimita::game::genTexture();
    r::bindTexture(r::TextureTarget::Texture2D, inst.atlasTexture);
    r::texParameteri(r::TextureTarget::Texture2D, r::TextureParameter::WrapS,
                     r::TextureValue::ClampToEdge);
    r::texParameteri(r::TextureTarget::Texture2D, r::TextureParameter::WrapT,
                     r::TextureValue::ClampToEdge);
    r::texParameteri(r::TextureTarget::Texture2D, r::TextureParameter::MinFilter,
                     r::TextureValue::LinearMipmapLinear);
    r::texParameteri(r::TextureTarget::Texture2D, r::TextureParameter::MagFilter,
                     r::TextureValue::Nearest);
    r::pixelStorei(r::PixelStoreParameter::UnpackAlignment, 1);
    r::texImage2D(r::TextureTarget::Texture2D, 0, r::TextureFormat::RGBA,
                  ATLAS_SIZE, ATLAS_SIZE, 0, r::PixelFormat::RGBA,
                  r::PixelType::UnsignedByte, atlasPixels.data());
    r::generateMipmap(r::TextureTarget::Texture2D);
    r::pixelStorei(r::PixelStoreParameter::UnpackAlignment, 4);

    Debug::warn(Debug::Category::Avatar, "[AVATAR ATLAS] built atlas=%u for '%s'\n", inst.atlasTexture, inst.name.c_str());
    return true;
}

bool AvatarSystem::applyAtlasFromInstance(AvatarInstance& inst, Player& player) {
    if (!inst.atlasTexture) return false;

    for (size_t partIndex = 0; partIndex < player.geometry().physicalBody.parts.size(); ++partIndex) {
        if (partIndex >= player.geometry().physicalBody.partMeshes.size()) break;
        const std::string& name = player.geometry().physicalBody.parts[partIndex].name;
        const int row = partRow(name);
        if (row < 0) continue;

        Mesh& mesh = player.geometry().physicalBody.partMeshes[partIndex];
        if (mesh.verts.empty()) continue;

        glm::vec3 mn = mesh.verts[0].pos;
        glm::vec3 mx = mesh.verts[0].pos;
        for (const Vertex& v : mesh.verts) {
            mn = glm::min(mn, v.pos);
            mx = glm::max(mx, v.pos);
        }

        for (size_t i = 0; i + 2 < mesh.verts.size(); i += 3) {
            glm::vec3 normal = mesh.verts[i].normal + mesh.verts[i + 1].normal + mesh.verts[i + 2].normal;
            if (glm::dot(normal, normal) < 0.000001f)
                normal = glm::cross(mesh.verts[i + 1].pos - mesh.verts[i].pos,
                                    mesh.verts[i + 2].pos - mesh.verts[i].pos);
            const int meshFace = faceColumn(normal);
            const int atlasCol = faceToAtlasColumn(meshFace);
            for (size_t v = i; v < i + 3; ++v)
                mesh.verts[v].uv = atlasUV(row, atlasCol, projectedUV(mesh.verts[v], meshFace, mn, mx));
        }

        for (Mesh::Batch& batch : mesh.batches)
            batch.texture = inst.atlasTexture;
    }

    player.geometry().bodyPartMeshes = player.geometry().physicalBody.partMeshes;
    player.markAvatarAtlasUvsApplied();
    return true;
}

bool AvatarSystem::applyAvatarToPlayer(Player& player, const std::string& avatarName, bool reloadTextures) {
    const std::string resolvedAvatar = resolveAvatarName(avatarName);
    AvatarInstance* inst = getOrLoadAvatar(resolvedAvatar);
    if (!inst) return false;

    player.setAvatarName(resolvedAvatar);
    player.avatarInstance = inst;
    player.avatarAtlasFinalizeAttempted = false;

    // A newly-created replica may not have a model yet.  Bind the avatar
    // identity now, but defer model/texture/cosmetic loading to the existing
    // async model-ready path so network/NPC creation cannot hitch.
    if (!player.modelLoaded && !reloadTextures) {
        gAvatarUseModelTransforms = !inst->definition.playerModel.empty() &&
            inst->definition.bodyTransformSource == "model";
        gAvatarCanonicalizePlayerModel = gAvatarUseModelTransforms &&
            inst->definition.bodyFramePolicy == "player_canonical";
        if (!inst->definition.bodypartOverrides.is_null())
            gAvatarBodypartOverrides = inst->definition.bodypartOverrides;
        else
            gAvatarBodypartOverrides = nullptr;
        fillAvatarRigExtraNodes(inst->definition.rig);
        {
            std::vector<CosmeticSlot> playerCosmetics = inst->definition.cosmetics;
            for (CosmeticSlot& slot : playerCosmetics) {
                if (!slot.texture.image.empty() &&
                    slot.texture.image.find('/') == std::string::npos &&
                    slot.texture.image.find('\\') == std::string::npos)
                    slot.texture.image = inst->basePath + "/" + slot.texture.image;
            }
            player.setCosmetics(playerCosmetics);
        }
        std::string modelPath = !inst->definition.playerModel.empty()
            ? inst->definition.playerModel
            : "assets/entity/player/default/mimita-char-no-animations-v4.glb";
        if (!std::filesystem::exists(std::filesystem::path(modelPath)))
            modelPath = "assets/entity/player/default/mimita-char-no-animations-v4.glb";
        player.requestModelLoad(modelPath);
        Debug::log(Debug::Category::Avatar,
            "[AVATAR ASYNC] queued avatar='%s' player='%s' cosmetics=%zu",
            avatarName.c_str(), player.username.c_str(),
            inst->definition.cosmetics.size());
        return true;
    }

    // Load model from THIS avatar's definition, NOT from the singleton
    if (!inst->definition.playerModel.empty()) {
        gAvatarUseModelTransforms = inst->definition.bodyTransformSource == "model";
        gAvatarCanonicalizePlayerModel = gAvatarUseModelTransforms &&
            inst->definition.bodyFramePolicy == "player_canonical";
        if (!inst->definition.bodypartOverrides.is_null())
            gAvatarBodypartOverrides = inst->definition.bodypartOverrides;
        fillAvatarRigExtraNodes(inst->definition.rig);
        player.loadModel(inst->definition.playerModel.c_str());
    } else {
        gAvatarUseModelTransforms = false;
        gAvatarCanonicalizePlayerModel = false;
        gAvatarBodypartOverrides = nullptr;
        gAvatarRigExtraNodes.clear();
        player.loadModel("assets/entity/player/default/mimita-char-no-animations-v4.glb");
    }

    // Cosmetics belong to the player identity, not to the model-ready event.
    // Store them immediately so an async model load cannot silently lose them.
    if (!inst->definition.cosmetics.empty()) {
        CosmeticSystem::instance().loadCosmetics(inst->definition.cosmetics);
        std::vector<CosmeticSlot> playerCosmetics = inst->definition.cosmetics;
        for (CosmeticSlot& slot : playerCosmetics) {
            if (!slot.texture.image.empty() &&
                slot.texture.image.find('/') == std::string::npos &&
                slot.texture.image.find('\\') == std::string::npos)
                slot.texture.image = inst->basePath + "/" + slot.texture.image;
        }
        player.setCosmetics(playerCosmetics);
    } else {
        player.clearCosmetics();
    }

    const bool applied = player.modelLoaded && finalizeAvatarForPlayer(player);

    Debug::warn(Debug::Category::Avatar,
        "[AVATAR] applyAvatarToPlayer: '%s' -> '%s' atlas=%u model=%s ready=%d reload=%d\n",
        avatarName.c_str(), player.username.c_str(), inst->atlasTexture,
        inst->definition.playerModel.c_str(), (int)applied, (int)reloadTextures);
    return true;
}

bool AvatarSystem::finalizeAvatarForPlayer(Player& player)
{
    AvatarInstance* inst = player.avatarInstance;
    if (!inst || !player.modelLoaded)
        return false;
    const bool built = buildAtlasForInstance(*inst, false);
    if (!built || !inst->atlasTexture) {
        StructuredLogger::instance().writeEvent(
            StructuredCategory::Avatar, StructuredLevel::Important,
            "avatar.atlas.finalize.failed", player.username,
            "avatar atlas finalize could not create a texture", 0,
            {{"player", player.username}, {"avatar", inst->name},
             {"atlas", inst->atlasTexture}, {"built", built},
             {"gl_context", gRenderer != nullptr}},
            __FILE__, __LINE__, __FUNCTION__);
        return false;
    }
    if (!applyAtlasFromInstance(*inst, player))
        return false;
    player.avatarAtlasFinalizeAttempted = true;

    // Bind the per-avatar rig + animation set for the visible player.
    {
        AvatarAnimationRegistry& reg = AvatarAnimationRegistry::instance();
        const std::string& name = inst->definition.name;
        player.animationSet = reg.getAnimationSet(name);
        const AvatarRig* r = reg.getRig(name);
        player.applyAvatarMovementCap(r ? *r : AvatarRig{});
    }

    if (!inst->definition.cosmetics.empty()) {
        CosmeticSystem::instance().loadCosmetics(inst->definition.cosmetics);
        std::vector<CosmeticSlot> playerCosmetics = inst->definition.cosmetics;
        for (CosmeticSlot& slot : playerCosmetics) {
            if (!slot.texture.image.empty() &&
                slot.texture.image.find('/') == std::string::npos &&
                slot.texture.image.find('\\') == std::string::npos)
                slot.texture.image = inst->basePath + "/" + slot.texture.image;
        }
        player.setCosmetics(playerCosmetics);
    } else {
        player.clearCosmetics();
    }

    Debug::log(Debug::Category::Avatar,
        "[AVATAR READY] player='%s' avatar='%s' atlas=%u cosmetics=%zu\n",
        player.username.c_str(), inst->name.c_str(), inst->atlasTexture,
        player.getCosmetics().size());
    return true;
}
