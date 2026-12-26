// 08 03 2026, 17 20
#include "avatar/avatar.h"
#include "input/input-router.h"
#include "game/window-bridge-module.h"
/* purpose
* Owns the animated avatar preview shown in game menus.
* Loads preview layout config and renders the preview player camera pass.
* Applies authenticated VIP appearance to the preview nameplate.
* DOES NOT own account authentication, entitlement verification, or website routes.
* DOES NOT mutate live gameplay players outside the preview instance.
* DOES NOT replace the shared healthbar or player rendering systems.
*/

// R-GUI-AVATAR-PREVIEW-01
#include "menu-avatar-preview.h"
#include "gui/gui-coord.h"
#include "gui/ui-input-ownership.h"
#include "debug/structured-log.h"
#include <algorithm>
#include <cmath>
#include "entities/player.h"
#include "camera.h"
#include "render/render-player.h"
#include "render/render-command.h"
#include "renderer/renderer.h"
#include "gui/ui-system.h"
#include "gui/hud/player-nameplates.h"
#include "auth/auth-system.h"
#include "config.h"
#include "config/player-settings.h"
#include "debug/debug-log.h"
#include "vip/vip-name-render.h"

#include <cstdio>
#include <cctype>
#include <filesystem>
#include <fstream>
#include <chrono>
#include <nlohmann/json.hpp>
#include <GLFW/glfw3.h>
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>

using json = nlohmann::json;

extern Renderer* gRenderer;

// Section loaders (defined in menu-avatar-preview-debug.cpp)
bool loadViewportSection(const json& j, MenuCharacterPreviewConfig& cfg);
bool loadCameraSection(const json& j, MenuCharacterPreviewConfig& cfg);
bool loadCharacterSection(const json& j, MenuCharacterPreviewConfig& cfg);
bool loadRotationSection(const json& j, MenuCharacterPreviewConfig& cfg);
bool loadLightingSection(const json& j, MenuCharacterPreviewConfig& cfg);
bool loadRenderSection(const json& j, MenuCharacterPreviewConfig& cfg);
bool loadAnimationSection(const json& j, MenuCharacterPreviewConfig& cfg);
bool loadBackgroundSection(const json& j, MenuCharacterPreviewConfig& cfg);
bool loadModelSection(const json& j, MenuCharacterPreviewConfig& cfg);
bool loadCameraControlsSection(const json& j, MenuCharacterPreviewConfig& cfg);

namespace {

static int64_t getFileModifiedTimeMs(const std::string& path)
{
    std::error_code ec;
    auto ft = std::filesystem::last_write_time(path, ec);
    if (ec) return 0;
    return std::chrono::duration_cast<std::chrono::milliseconds>(
        ft.time_since_epoch()).count();
}

static glm::vec2 projectToScreen(const Camera& camera, glm::vec3 worldPos,
                                  int vpW, int vpH)
{
    glm::mat4 view = camera.getView();
    glm::mat4 proj = camera.getProj((float)vpW, (float)vpH);
    glm::vec4 clip = proj * view * glm::vec4(worldPos, 1.0f);
    if (clip.w <= 0.001f)
        return glm::vec2(-9999.0f, -9999.0f);
    glm::vec3 ndc = glm::vec3(clip) / clip.w;
    float x = (ndc.x * 0.5f + 0.5f) * (float)vpW;
    float y = (1.0f - (ndc.y * 0.5f + 0.5f)) * (float)vpH;
    return glm::vec2(x, y);
}

} // namespace
MenuAvatarPreview& MenuAvatarPreview::instance()
{
    static MenuAvatarPreview preview;
    return preview;
}

void MenuAvatarPreview::loadConfig(const std::string& path)
{
    mConfigPath = path;
    std::ifstream file(path);
    if (!file.is_open())
    {
        printf("[MENU PREVIEW] No config file: %s (using defaults)\n", path.c_str());
        return;
    }

    try
    {
        json j;
        j = nlohmann::json::parse(file, nullptr, true, true);
        if (!j.is_object())
        {
            printf("[MENU PREVIEW] Config root is not an object: %s\n", path.c_str());
            return;
        }

        MenuCharacterPreviewConfig prev = mConfig;
        MenuCharacterPreviewConfig cfg = mConfig;

        loadViewportSection(j, cfg);
        loadCameraSection(j, cfg);
        loadCharacterSection(j, cfg);
        loadRotationSection(j, cfg);
        loadLightingSection(j, cfg);
        loadRenderSection(j, cfg);
        loadAnimationSection(j, cfg);
        loadBackgroundSection(j, cfg);
        loadModelSection(j, cfg);
        loadCameraControlsSection(j, cfg);

        mConfig = cfg;
        mLastModified = getFileModifiedTimeMs(path);
        mHotReloadCount++;
        printf("[MENU PREVIEW] Loaded config: %s\n", path.c_str());
        printMenuPreviewConfig(mConfig, prev, mFirstLoad);
        mFirstLoad = false;
    }
    catch (const std::exception& e) {
        printf("[MENU PREVIEW] Error loading %s: %s\n", path.c_str(), e.what());
        printf("[MENU PREVIEW] Previous config preserved.\n");
    }
}
void MenuAvatarPreview::pollHotReload()
{
    if (mConfigPath.empty()) {
        loadConfig("config/gui/menu-avatar-preview.json");
        return;
    }
    int64_t now = std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::steady_clock::now().time_since_epoch()).count();
    if (now - mLastCheckTime < 500) return;
    mLastCheckTime = now;
    int64_t current = getFileModifiedTimeMs(mConfigPath);
    if (current != mLastModified && current != 0)
    {
        printf("[MENU PREVIEW] Config changed, reloading...\n");
        loadConfig(mConfigPath);
    }
}
Player* MenuAvatarPreview::ensurePlayer()
{
    if (!mPlayer)
    {
        printf("[MENU PREVIEW] Creating preview player...\n");
        mPlayer = new Player(false);
    }
    return mPlayer;
}
void MenuAvatarPreview::computeViewport(int fbW, int fbH, int& vpX, int& vpY, int& vpW, int& vpH) const
{
    float scaleX = (float)fbW / 1920.0f;
    float scaleY = (float)fbH / 1080.0f;
    float designW = mConfig.width;
    float designH = mConfig.height;
    vpW = (int)(designW * scaleX);
    vpH = (int)(designH * scaleY);
    vpX = mConfig.anchor == "RightCenter" ? fbW - vpW : (fbW - vpW) / 2;
    vpX += (int)(mConfig.offsetX * scaleX);
    vpY = (fbH - vpH) / 2 + (int)(mConfig.offsetY * scaleY);
}
void MenuAvatarPreview::updateMainMenuInput(GLFWwindow* window, int fbW, int fbH)
{
    auto& ownership = UiInputOwnership::instance();
    const std::string owner = "menu.avatar-preview";
    int x, y, w, h;
    computeViewport(fbW, fbH, x, y, w, h);
    // OpenGL viewport coordinates have their origin at the bottom.
    const UIRect rect{(float)x, (float)(fbH - y - h), (float)w, (float)h};
    ownership.registerRegion(owner, rect, -1);
    double wx = 0.0, wy = 0.0, mx = 0.0, my = 0.0;
    InputRouter::cursorPos(window, &wx, &wy);
    GuiCoordinateSystem::instance().cursorWindowToScreen(wx, wy, mx, my);
    const bool down = InputRouter::mouseDown(GLFW_MOUSE_BUTTON_LEFT) && InputRouter::focused();
    const bool over = ownership.topmostAtScreen((float)mx, (float)my) == owner;
    if (down && !mPreviousMouseDown && over && !uiEditModeEnabled() &&
        ownership.pointerCaptureOwner().empty()) {
        mDragging = true;
        mPreviousMouseX = mx;
        mDragStartYaw = mUserYaw;
        ownership.beginPointerCapture(owner);
    }
    if (mDragging && down) {
        const float dx = (float)(mx - mPreviousMouseX);
        if (dx != 0.0f) {
            mManualView = true;
            mUserYaw = std::remainder(mUserYaw + dx * 0.5f, 360.0f);
        }
        mPreviousMouseX = mx;
    }
    if (mDragging && !down) {
        mDragging = false;
        ownership.endPointerCapture(owner);
        if (mManualView) {
            StructuredLogger::instance().writeEvent(StructuredCategory::Gui, StructuredLevel::Important,
                "gui.avatar_preview.drag", "R-GUI-AVATAR-PREVIEW-01", "drag completed",
                0, {{"start_yaw", mDragStartYaw}, {"end_yaw", mUserYaw}}, __FILE__, __LINE__, __FUNCTION__);
        }
    }
    mPreviousMouseDown = down;
}

void MenuAvatarPreview::zoomMainMenu(float factor)
{
    const float base = std::max(0.001f, mConfig.zoom);
    const float lo = std::max(0.01f, mConfig.minZoom);
    const float hi = std::max(lo, mConfig.maxZoom);
    mUserZoom = std::clamp(base * mUserZoom * factor, lo, hi) / base;
    StructuredLogger::instance().writeEvent(StructuredCategory::Gui, StructuredLevel::Important,
        "gui.avatar_preview.view", "R-GUI-AVATAR-PREVIEW-01", "zoom",
        0, {{"action", "zoom"}, {"direction", factor < 1.0f ? "in" : "out"}, {"zoom", base * mUserZoom}}, __FILE__, __LINE__, __FUNCTION__);
}

void MenuAvatarPreview::resetMainMenuView()
{
    mUserYaw = 0.0f;
    mUserZoom = 1.0f;
    mRotationAngle = mConfig.rotationStartAngle;
    mManualView = false;
    mDragging = false;
    UiInputOwnership::instance().endPointerCapture("menu.avatar-preview");
    StructuredLogger::instance().writeEvent(StructuredCategory::Gui, StructuredLevel::Important,
        "gui.avatar_preview.view", "R-GUI-AVATAR-PREVIEW-01", "reset",
        0, {{"action", "reset"}, {"zoom", mConfig.zoom}, {"yaw", mUserYaw}}, __FILE__, __LINE__, __FUNCTION__);
}

void MenuAvatarPreview::setupOrbitCamera(Camera& cam, bool mainMenu) const
{
    cam.fov = mConfig.cameraFOV;

    // In the main menu, rotate the model about Z against a fixed camera.
    // Rotating both together hides the turntable motion.
    const float cameraRotation = mainMenu && mConfig.rotationAxis == "z" ? 0.0f : mRotationAngle;
    float yawRad = glm::radians(cameraRotation + mConfig.orbitYaw);
    float pitchRad = glm::radians(mConfig.orbitPitch);
    float dist = mConfig.orbitDistance * mConfig.zoom;
    glm::vec3 orbitOffset(
        std::sin(yawRad) * std::cos(pitchRad) * dist,
        std::cos(yawRad) * std::cos(pitchRad) * dist,
        std::sin(pitchRad) * dist + mConfig.orbitHeight
    );

    glm::vec3 offset = (mConfig.cameraPosition + orbitOffset) * (mainMenu ? mUserZoom : 1.0f);
    glm::vec3 rotationAxis(0.0f, 0.0f, 1.0f);
    if (mConfig.rotationAxis == "x") rotationAxis = glm::vec3(1.0f, 0.0f, 0.0f);
    if (mConfig.rotationAxis == "y") rotationAxis = glm::vec3(0.0f, 1.0f, 0.0f);
    glm::vec3 rotated = glm::rotate(glm::mat4(1.0f), glm::radians(cameraRotation), rotationAxis)
        * glm::vec4(offset, 1.0f);

    cam.pos = mConfig.cameraTarget + rotated;
    glm::vec3 lookTarget = mConfig.cameraTarget;
    cam.front = glm::normalize(lookTarget - cam.pos);
    cam.right = glm::normalize(glm::cross(cam.front, glm::vec3(0.0f, 0.0f, 1.0f)));
    cam.up = glm::normalize(glm::cross(cam.right, cam.front));
}

void MenuAvatarPreview::setupCamera(Camera& cam, const glm::vec3& target, int vpW, int vpH,
                                    bool allowAvatarFreecam) const
{
    (void)target;
    (void)vpW;
    (void)vpH;
    if (allowAvatarFreecam && mAvatarFreecamEnabled) {
        cam = mAvatarFreecamCamera;
        return;
    }
    setupOrbitCamera(cam);
}

void MenuAvatarPreview::setAvatarFreecam(bool enabled)
{
    if (enabled && !mAvatarFreecamEnabled) {
        setupOrbitCamera(mAvatarFreecamCamera);
        mAvatarFreecamCamera.yaw = glm::degrees(std::atan2(
            mAvatarFreecamCamera.front.y, mAvatarFreecamCamera.front.x));
        mAvatarFreecamCamera.pitch = glm::degrees(std::asin(
            glm::clamp(mAvatarFreecamCamera.front.z, -1.0f, 1.0f)));
        mAvatarFreecamCamera.firstMouse = true;
    }
    mAvatarFreecamEnabled = enabled;
}

void MenuAvatarPreview::updateAvatarFreecamInput(GLFWwindow* window, float dt, bool acceptsInput)
{
    if (!window || !mAvatarFreecamEnabled) return;
    if (!acceptsInput) {
        if (mimita::game::hostCursorMode() != 0)
            mimita::game::hostSetCursorMode(0);
        mAvatarFreecamCamera.firstMouse = true;
        return;
    }

    if (mimita::game::hostCursorMode() != 2) {
        mimita::game::hostSetCursorMode(2);
        mAvatarFreecamCamera.firstMouse = true;
    }

    double mouseX = 0.0, mouseY = 0.0;
    mimita::game::hostCursorPos(mouseX, mouseY);
    mAvatarFreecamCamera.updateMouse(mouseX, mouseY);

    glm::vec3 flatForward = mAvatarFreecamCamera.front;
    flatForward.z = 0.0f;
    if (glm::length(flatForward) > 0.001f)
        flatForward = glm::normalize(flatForward);
    glm::vec3 flatRight = glm::normalize(glm::cross(flatForward, glm::vec3(0.0f, 0.0f, 1.0f)));
    glm::vec3 move(0.0f);
    float speed = GetPlayerSettings().freecamSpeed;
    if (InputRouter::keyDown(GLFW_KEY_LEFT_SHIFT) ||
        InputRouter::keyDown(GLFW_KEY_RIGHT_SHIFT)) speed *= 3.0f;
    if (InputRouter::keyDown(GLFW_KEY_LEFT_CONTROL) ||
        InputRouter::keyDown(GLFW_KEY_RIGHT_CONTROL)) speed *= 0.3f;
    if (InputRouter::keyDown(GLFW_KEY_W)) move += flatForward;
    if (InputRouter::keyDown(GLFW_KEY_S)) move -= flatForward;
    if (InputRouter::keyDown(GLFW_KEY_D)) move += flatRight;
    if (InputRouter::keyDown(GLFW_KEY_A)) move -= flatRight;
    if (InputRouter::keyDown(GLFW_KEY_E)) move.z += 1.0f;
    if (InputRouter::keyDown(GLFW_KEY_Q)) move.z -= 1.0f;
    if (glm::length(move) > 0.001f)
        mAvatarFreecamCamera.pos += glm::normalize(move) * speed * dt;
}
void MenuAvatarPreview::update(float dt, const glm::vec3& camForward, bool mainMenu)
{
    Player* p = ensurePlayer();
    if (!p) return;

    // Check if async model + atlas build finished
    p->finalizeModelIfReady();
    AvatarSystem::instance().finalizeAtlasIfReady(*p);

    float speedDt = dt * mConfig.animationSpeed;
    p->proceduralTime += speedDt * mConfig.idleSpeed;

    if (mConfig.rotationEnabled && (!mainMenu || !mManualView))
    {
        float dir = mConfig.rotationClockwise ? 1.0f : -1.0f;
        float speed = mConfig.rotationDegreesPerSecond;
        if (mConfig.rotationAcceleration > 0.0f)
            speed += mConfig.rotationAcceleration * (float)mHotReloadCount;
        mRotationAngle += speed * dir * speedDt;
        if (mRotationAngle > 360.0f) mRotationAngle -= 360.0f;
        if (mRotationAngle < 0.0f) mRotationAngle += 360.0f;
    }

    p->pos.z = mConfig.floorOffset;
    p->ground.onGround = true;
    p->updateProceduralAnimation(speedDt, camForward, glm::vec3(0.0f), false);

    p->username = AuthSystem::instance().displayName();
    p->vipAppearance() = AuthSystem::instance().user().vipAppearance;
    p->vipStyleDetail() = AuthSystem::instance().user().vipStyleDetail;
    Debug::logThrottled(Debug::Category::Gui, "avatar-username", 3.0f,
        "username=%s source=AuthSystem.displayName()\n", p->username.c_str());
    if (DebugConfig::DEBUG_MENU_PREVIEW)
    {
        static float logTimer = 0.0f;
        logTimer -= dt;
        if (logTimer <= 0.0f)
        {
            logTimer = 1.0f;
            printf("[MENU PREVIEW] rot=%.1f fov=%.0f cam=(%.1f,%.1f,%.1f) "
                   "target=(%.1f,%.1f,%.1f) speed=%.0f reloads=%d zoom=%.2f\n",
                   mRotationAngle, mConfig.cameraFOV,
                   mConfig.cameraPosition.x, mConfig.cameraPosition.y, mConfig.cameraPosition.z,
                   mConfig.cameraTarget.x, mConfig.cameraTarget.y, mConfig.cameraTarget.z,
                   mConfig.rotationDegreesPerSecond, mHotReloadCount, mConfig.zoom);
        }
    }
}

static void drawNameplateUI(const Player& p, const Camera& cam, int vpX, int vpY, int vpW, int vpH)
{
    glm::vec3 headTop = playerHealthbarAnchor(p);
    glm::vec2 screen = projectToScreen(cam, headTop, vpW, vpH);
    if (screen.x < -5000.0f) return;
    float sx = screen.x + (float)vpX;
    float sy = screen.y + (float)vpY;
    VipNameDrawOptions nameOptions;
    nameOptions.scale = 0.28f;
    nameOptions.alpha = 1.0f;
    nameOptions.phase = 0.0f;
    nameOptions.detail = &p.vipStyleDetail();
    vipDrawStyledNameCentered(p.username, p.vipAppearance(), sx, sy - 28.0f,
                              nameOptions);
}

static void drawHealthbarUI(const Player& p, const Camera& cam, int vpX, int vpY, int vpW, int vpH)
{
    glm::vec3 headTop = playerHealthbarAnchor(p);
    glm::vec2 screen = projectToScreen(cam, headTop, vpW, vpH);
    if (screen.x < -5000.0f) return;
    float sx = screen.x + (float)vpX;
    float sy = screen.y + (float)vpY;
    float ratio = p.maxHp > 0
        ? std::clamp((float)p.currentHp / (float)p.maxHp, 0.0f, 1.0f) : 1.0f;
    float barW = 130.0f, barH = 11.0f;
    uiDrawRect({sx - barW * 0.5f, sy - 5.0f, barW, barH},
               {0.55f, 0.03f, 0.03f, 0.9f}, "menu-avatar-hp-bg");
    uiDrawRect({sx - barW * 0.5f, sy - 5.0f, barW * ratio, barH},
               {0.05f, 0.8f, 0.15f, 0.9f}, "menu-avatar-hp-fg");
    char hpText[48];
    snprintf(hpText, sizeof(hpText), "%d/%d", p.currentHp, p.maxHp);
    float hpTextW = uiMeasureText(hpText, 0.25f);
    uiDrawText(hpText, sx - hpTextW * 0.5f, sy + barH + 2.0f,
               0.25f, {1.0f, 1.0f, 1.0f, 0.85f});
}

void MenuAvatarPreview::draw(int fbW, int fbH)
{
    Player* p = ensurePlayer();
    if (!p) return;

    glm::vec3 basePos = mConfig.characterPosition + mConfig.modelOffset;
    float yaw = mConfig.characterRotationDeg.z;
    if (mConfig.rotationAxis == "z") yaw += mRotationAngle;
    if (mConfig.lookAtCamera) yaw = 180.0f + mRotationAngle;
    yaw += mUserYaw;

    p->pos = basePos;
    p->yaw = yaw;
    p->meshScale = mConfig.characterScale;

    int vpX, vpY, vpW, vpH;
    computeViewport(fbW, fbH, vpX, vpY, vpW, vpH);
    if (vpW <= 0 || vpH <= 0) return;

    Camera previewCam;
    setupOrbitCamera(previewCam, true);

    namespace r = mimita::game::render;
    r::pushState();
    r::viewport(vpX, vpY, vpW, vpH);
    r::enable(r::Capability::ScissorTest);
    r::scissor(vpX, vpY, vpW, vpH);
    r::enable(r::Capability::DepthTest);

    // renderPlayer projects using sceneWidth/sceneHeight. Match the active
    // viewport so NDC maps to square pixels in the preview.
    int prevRW = gRenderer->width, prevRH = gRenderer->height;
    int prevSW = gRenderer->sceneWidth, prevSH = gRenderer->sceneHeight;
    gRenderer->width = vpW; gRenderer->height = vpH;
    gRenderer->sceneWidth = vpW; gRenderer->sceneHeight = vpH;
    static int lastVpW = 0, lastVpH = 0;
    if (lastVpW != vpW || lastVpH != vpH) {
        lastVpW = vpW; lastVpH = vpH;
        StructuredLogger::instance().writeEvent(StructuredCategory::Gui, StructuredLevel::Important,
            "gui.avatar_preview.viewport", "R-GUI-AVATAR-PREVIEW-01", "preview projection",
            0, {{"viewport_width", vpW}, {"viewport_height", vpH},
                {"projection_width", vpW}, {"projection_height", vpH}}, __FILE__, __LINE__, __FUNCTION__);
    }

    if (mConfig.backgroundEnabled)
        r::clearColor(mConfig.ambientColor.r, mConfig.ambientColor.g,
                      mConfig.ambientColor.b, mConfig.backgroundOpacity);
    else
        r::clearColor(0.0f, 0.0f, 0.0f, 0.0f);
    r::clear(true, true, false);

    renderPlayer(*p, previewCam);

    gRenderer->width = prevRW; gRenderer->height = prevRH;
    gRenderer->sceneWidth = prevSW; gRenderer->sceneHeight = prevSH;
    r::popState();

    if (p->dead || p->currentHp <= 0) return;
    if (mConfig.drawNameplate) drawNameplateUI(*p, previewCam, vpX, fbH - vpY - vpH, vpW, vpH);
    if (mConfig.drawHealthbar) drawHealthbarUI(*p, previewCam, vpX, fbH - vpY - vpH, vpW, vpH);
}
