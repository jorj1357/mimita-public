// 08 03 2026, 17 20
#include "game/window-bridge-module.h"
/* purpose
* Renders the main menu background, avatar preview, account panel, and actions.
* Uses GUI layout data for menu button placement and authenticated account display.
* Applies authenticated VIP appearance to menu account names.
* DOES NOT own backend authentication, entitlement verification, or player networking.
* DOES NOT load website badge assets or full VIP preset JSON.
* DOES NOT mutate gameplay state except explicit menu actions.
*/

// R-GUI-AVATAR-PREVIEW-01
#include "main-menu.h"
#include "account-panel.h"
#include "menu-avatar-preview.h"
#include "../ui-system.h"
#include "../ui-animation.h"
#include "../gui-layout.h"
#include "../gui-element-render.h"
#include "../gui-coord.h"
#include "gui/hud/ui-tick-clock.h"
#include "update/update-client.h"
#include "auth/auth-system.h"
#include "auth/auth-controller.h"
#include "auth/auth-popup.h"
#include "avatar/avatar.h"
#include "entities/player.h"
#include "entities/player.h"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <filesystem>
#include <string>
#include <vector>
#include <shellapi.h>
#include "debug/debug-log.h"
#include "debug/structured-log.h"
#include "world/texture-store.h"
#include "vip/vip-name-render.h"
#include "social/social-client.h"

namespace {

void openBrowser(const char* url)
{
    printf("[MAIN MENU] opening %s\n", url);
    HINSTANCE h = ShellExecuteA(nullptr, "open", url, nullptr, nullptr, SW_SHOWNORMAL);
    if ((INT_PTR)h <= 32)
        printf("[MAIN MENU] ShellExecuteA failed: result=%lld\n", (long long)(INT_PTR)h);
}

UiTickClock& mainMenuUiTickClock()
{
    // Main menu has no client-tick argument; tick the shared fixed-step 60 Hz
    // clock once per rendered menu frame so the 1000+ outline pulse is not
    // tied to render FPS.
    static UiTickClock clock;
    return clock;
}

std::string sanitizeMenuText(const std::string& input, std::size_t maxChars)
{
    std::string out;
    out.reserve(std::min(input.size(), maxChars));
    bool lastSpace = true;
    for (unsigned char c : input) {
        if (c == '\t' || c == '\n' || c == '\r') c = ' ';
        if (c < 0x20 || c > 0x7e) continue;
        if (c == ' ') {
            if (lastSpace) continue;
            lastSpace = true;
        } else {
            lastSpace = false;
        }
        out.push_back(static_cast<char>(c));
        if (out.size() > maxChars) break;
    }
    while (!out.empty() && out.back() == ' ') out.pop_back();
    if (out.size() > maxChars) {
        if (maxChars > 3) out.resize(maxChars - 3);
        out += "...";
    }
    return out;
}

void drawOutlinedMenuText(const char* text, float x, float y, float scale,
                          glm::vec4 fill, glm::vec4 outline, float offset)
{
    if (!text || !*text) return;
    const float o = std::max(1.0f, offset);
    const float offsets[8][2] = {
        {-o, 0.0f}, {o, 0.0f}, {0.0f, -o}, {0.0f, o},
        {-o, -o}, {o, -o}, {-o, o}, {o, o}
    };
    for (const auto& d : offsets)
        uiDrawText(text, x + d[0], y + d[1], scale, outline);
    uiDrawText(text, x, y, scale, fill);
}

void drawMainMenuBuildPanel(uint64_t clientTick)
{
    const UpdateClient::BuildInfo& info = UpdateClient::buildInfo();
    GuiCoordinateSystem& cs = GuiCoordinateSystem::instance();

    struct Row {
        std::string text;
        float scale = 0.24f;
        glm::vec4 color{0.78f, 0.88f, 0.92f, 0.95f};
        bool outlined = false;
    };
    std::vector<Row> rows;

    const glm::vec4 turquoise{0.10f, 0.78f, 0.80f, 1.0f};
    const glm::vec4 headerColor{0.62f, 0.95f, 0.97f, 0.95f};
    const glm::vec4 bodyColor{0.80f, 0.89f, 0.93f, 0.95f};
    const glm::vec4 unavailableColor{0.65f, 0.68f, 0.72f, 0.95f};

    rows.push_back({"BUILD", 0.26f, headerColor, false});
    if (!info.available) {
        rows.push_back({"Status unavailable", 0.27f, unavailableColor, false});
    } else {
        const std::string channel = info.channel.empty() ? "unknown" : info.channel;
        const std::string buildTime = info.buildTime.empty() ? "unknown" : info.buildTime;
        std::string shortCommit = info.commit.empty() ? "unknown" : info.commit;
        if (shortCommit.size() > 7) shortCommit.resize(7);
        const std::string publisher = info.publisher.empty() ? "unknown" : info.publisher;

        rows.push_back({"Channel: " + sanitizeMenuText(channel, 36), 0.24f, bodyColor, false});
        rows.push_back({"Build time: " + sanitizeMenuText(buildTime, 36), 0.24f, bodyColor, false});
        rows.push_back({"Commit: " + sanitizeMenuText(shortCommit, 16), 0.24f, bodyColor, false});
        rows.push_back({"Publisher: " + sanitizeMenuText(publisher, 32), 0.24f, bodyColor, false});

        const bool sameChannel = !info.channel.empty() &&
            (info.latestChannel.empty() || info.latestChannel == info.channel);
        const bool comparable = info.hasInstalledSequence && info.hasLatestSequence &&
            sameChannel;
        if (!comparable) {
            rows.push_back({"Status unavailable", 0.27f, unavailableColor, false});
        } else {
            const long long behind = std::max(0LL, info.latestSequence - info.installedSequence);
            std::string status;
            glm::vec4 color;
            bool outlined = false;
            if (behind == 0) {
                status = "Up to date";
                color = {0.35f, 1.0f, 0.45f, 1.0f};
            } else if (behind < 10) {
                status = std::to_string(behind) + " published builds behind";
                color = {1.0f, 0.90f, 0.22f, 1.0f};
            } else if (behind < 100) {
                status = std::to_string(behind) + " published builds behind";
                color = {1.0f, 0.55f, 0.12f, 1.0f};
            } else if (behind < 1000) {
                status = std::to_string(behind) + " published builds behind";
                color = {1.0f, 0.22f, 0.20f, 1.0f};
            } else {
                status = std::to_string(behind) + " published builds behind";
                color = {0.0f, 0.0f, 0.0f, 1.0f};
                outlined = true;
            }
            rows.push_back({status, 0.27f, color, outlined});
        }

        rows.push_back({"Changes:", 0.25f, headerColor, false});
        if (info.notes.empty()) {
            rows.push_back({"- No release notes", 0.22f, bodyColor, false});
        } else {
            constexpr std::size_t kMaxNotes = 6;
            const std::size_t count = std::min(info.notes.size(), kMaxNotes);
            for (std::size_t i = 0; i < count; ++i) {
                std::string note = sanitizeMenuText(info.notes[i], 64);
                if (note.empty()) note = "(empty note)";
                rows.push_back({"- " + note, 0.22f, bodyColor, false});
            }
            if (info.notes.size() > count)
                rows.push_back({"- ...", 0.22f, bodyColor, false});
        }
    }

    constexpr float panelDesignX = 28.0f;
    constexpr float panelDesignY = 380.0f;
    constexpr float panelDesignW = 440.0f;
    constexpr float rowDesignH = 25.0f;
    const float panelDesignH = 22.0f + static_cast<float>(rows.size()) * rowDesignH + 16.0f;

    UIRect panel = cs.designToScreen({panelDesignX, panelDesignY, panelDesignW, panelDesignH});
    uiDrawRect(panel, {0.02f, 0.07f, 0.09f, 0.86f}, "main-menu-build-panel");
    uiDrawRect(cs.designToScreen({panelDesignX, panelDesignY, 5.0f, panelDesignH}),
               turquoise, "main-menu-build-accent");
    uiDrawRectOutline(panel, {0.10f, 0.72f, 0.76f, 0.90f}, "main-menu-build-panel-border");

    float designY = panelDesignY + 20.0f;
    const float textX = cs.designToScreenX(panelDesignX + 22.0f);
    for (const Row& row : rows) {
        const float textY = cs.designToScreenY(designY);
        if (row.outlined) {
            const glm::vec3 pulse = uiPulseContrastOutline(clientTick);
            const glm::vec4 outline{pulse.r, pulse.g, pulse.b, 1.0f};
            const float offset = std::max(1.5f, 2.0f * cs.scaleY());
            drawOutlinedMenuText(row.text.c_str(), textX, textY, row.scale,
                                 row.color, outline, offset);
        } else {
            uiDrawText(row.text.c_str(), textX, textY, row.scale, row.color);
        }
        designY += rowDesignH;
    }
}

}

MainMenuResult drawMainMenu(GLFWwindow* win)
{
    MainMenuResult r{};
    AuthSystem& auth = AuthSystem::instance();

    int fbW = 0, fbH = 0;
    mimita::game::hostFramebufferSize(fbW, fbH);
    GuiLayout& layout = GuiLayoutManager::instance().getLayout("config/gui/main-menu.json");

    const char* bgPath = "assets/ui/backgrounds/main-menu-bg.png";
    bool bgLoaded = false;
    {
        std::string testPath = bgPath;
        size_t dot = testPath.rfind('.');
        if (dot != std::string::npos) {
            std::string base = testPath.substr(0, dot);
            for (const char* ext : {".png", ".jpg", ".jpeg", ".gif", ".mp4"}) {
                std::string full = base + ext;
                if (std::filesystem::exists(full)) {
                    uiDrawMedia(full.c_str(), {(float)0, (float)0, (float)fbW, (float)fbH});
                    bgLoaded = true;
                    break;
                }
            }
        }
    }
    if (!bgLoaded)
        uiDrawRect({0, 0, (float)fbW, (float)fbH}, {0.035f, 0.04f, 0.052f, 1.0f}, "main-menu-background");

    // Cover image from layout (editable in main-menu.json)
    {
        const GuiElement* cover = layout.get("coverImage");
        if (cover && cover->visible && !cover->backgroundImage.empty())
        {
            float screenW = (float)fbW;
            float screenH = (float)fbH;
            float scaleX = screenW / 1920.0f;
            float scaleY = screenH / 1080.0f;
            float ix = cover->x * scaleX;
            float iy = cover->y * scaleY;
            float iw = cover->w * scaleX;
            float ih = cover->h * scaleY;
            DBG(Gui, "cover rect=(%.0f,%.0f,%.0f,%.0f) fb=(%d,%d)", ix, iy, iw, ih, fbW, fbH);
            // Draw bright red rect first to confirm UI rendering works here
            uiDrawRect({ix, iy, iw, ih}, {1.0f, 0.0f, 0.0f, 1.0f}, "cover-test");
            uiDrawImage(cover->backgroundImage.c_str(), {ix, iy, iw, ih});
            uiDrawRectOutline({ix, iy, iw, ih}, {0.0f, 1.0f, 0.0f, 1.0f}, "cover-bounds");
        } else {
            DBG(Gui, "cover missing: cover=%p visible=%d bg='%s'",
                (void*)cover, cover ? (int)cover->visible : -1,
                cover ? cover->backgroundImage.c_str() : "null");
        }
    }

    // ── Avatar preview (right side, configurable) ────────────────
    MenuAvatarPreview& avatarPreview = MenuAvatarPreview::instance();
    avatarPreview.pollHotReload();
    avatarPreview.updateMainMenuInput(win, fbW, fbH);
    avatarPreview.update(0.016f, glm::vec3(0.0f, 1.0f, 0.0f), true);
    avatarPreview.draw(fbW, fbH);

    // Apply current avatar to preview player if it changed (async model + atlas)
    {
        Player* previewPlayer = avatarPreview.player();
        if (previewPlayer)
        {
            AvatarSystem& av = AvatarSystem::instance();
            static std::string lastAvatar;
            std::string current = av.hasAvatar() ? av.currentName() : "";
            if (!current.empty() && current != lastAvatar)
            {
                av.requestModelLoad(*previewPlayer);
                av.requestAtlasBuild(*previewPlayer);
                lastAvatar = current;
                printf("[MAIN MENU] Requested async load for: %s\n", current.c_str());
            }
            // Finalize model + atlas if worker threads are done
            previewPlayer->finalizeModelIfReady();
            av.finalizeAtlasIfReady(*previewPlayer);
        }
    }

    // Account panel (right side)
    AccountPanelAction account = drawAccountPanel(win);

    // Buttons from layout (positions/sizes/colors editable in main-menu.json)
    const char* btnIds[] = {"playButton", "createButton", "myCreationsButton", "settingsButton", "replaysButton", "avatarButton", "helpButton", "friendsButton", "enterSignInCodeButton", "exitButton", nullptr};
    for (int i = 0; btnIds[i]; ++i)
    {
        const GuiElement* elem = layout.get(btnIds[i]);
        if (!elem || !elem->visible) continue;

        // uiButton() applies GuiCoordinateSystem::designToScreen() to its
        // rect, so pass the layout design coordinates directly. Pre-scaling
        // here scaled the buttons a second time at non-1080p viewports.
        UIButtonState s = uiButton(win, elem->text.c_str(),
            {elem->x, elem->y, elem->w, elem->h},
            elem->getBackgroundColorVec(), elem->id.c_str());
        if (!s.clicked) continue;

        printf("[MAIN MENU] %s pressed\n", elem->id.c_str());
        if (elem->id == "playButton") r.goPlay = true;
        else if (elem->id == "createButton") r.goCreate = true;
        else if (elem->id == "myCreationsButton") r.goMyCreations = true;
        else if (elem->id == "settingsButton") r.goSettings = true;
        else if (elem->id == "replaysButton") r.goReplays = true;
        else if (elem->id == "avatarButton") r.goAvatarCreator = true;
        else if (elem->id == "helpButton") r.goHelp = true;
        else if (elem->id == "friendsButton") r.goFriends = true;
        else if (elem->id == "enterSignInCodeButton") r.enterSignInCode = true;
        else if (elem->id == "exitButton") r.goExit = true;
    }

    if (account.logIn)
    {
        printf("[MAIN MENU] go to in-game login screen\n");
        r.goLogin = true;
    }
    else if (account.signUp)
    {
        openBrowser("https://www.mimita.fun/signup");
    }
    else if (account.switchAccount || r.switchAccount)
    {
        r.switchAccount = true;
        AuthSystem::instance().logout();
        openBrowser("https://www.mimita.fun/clientsignin");
    }
    else if (account.logOut || r.logOut)
    {
        r.logOut = true;
        AuthSystem::instance().logout();
    }

    // ── Account actions for authenticated users ─────────────────────────────
    bool mainMenuSignedIn = (AuthSystem::instance().state() == AuthState::Authenticated ||
                             AuthController::instance().runtime().state == AuthState::SignedIn);
    if (mainMenuSignedIn)
    {
        const GuiElement* accountSection = layout.get("accountSection");
        if (accountSection && accountSection->visible)
        {
            // Draw static labels from layout
            const GuiElement* contLabel = layout.get("accountContinueLabel");
            if (contLabel) drawGuiElement(win, *contLabel);

            // Draw buttons from layout
            const char* actBtnIds[] = {"accountPlayButton", "accountSwitchButton", "accountLogoutButton"};
            for (int i = 0; i < 3; ++i) {
                const GuiElement* be = layout.get(actBtnIds[i]);
                if (!be || !be->visible) continue;
                UIButtonState bs = drawGuiElement(win, *be);
                if (!bs.clicked) continue;
                if (i == 0) r.goPlay = true;
                else if (i == 1) r.switchAccount = true;
                else r.logOut = true;
            }

            // Dynamic username (centered, from layout label position if available)
            {
                GuiCoordinateSystem& cs = GuiCoordinateSystem::instance();
                std::string display = AuthSystem::instance().displayName();
                Debug::logThrottled(Debug::Category::Gui, "menu-username", 3.0f,
                    "username being displayed=%s source=AuthSystem.displayName()\n",
                    display.c_str());
                float nameSize = 0.40f;
                float cx = cs.designToScreenX(accountSection->x + accountSection->w * 0.5f);
                float cy = cs.designToScreenY(150.0f);
                VipNameDrawOptions nameOptions;
                nameOptions.scale = nameSize;
                nameOptions.alpha = 1.0f;
                nameOptions.phase = 0.0f;
                nameOptions.detail = &AuthSystem::instance().user().vipStyleDetail;
                vipDrawStyledNameCentered(
                    display, AuthSystem::instance().user().vipAppearance,
                    cx, cy, nameOptions);

                // MMR
                char mmrBuf[64];
                snprintf(mmrBuf, sizeof(mmrBuf), "MMR: %d",
                         AuthSystem::instance().user().stats.currentMmr);
                float mmrW = uiMeasureText(mmrBuf, 0.28f);
                uiDrawText(mmrBuf, cx - mmrW * 0.5f, cy + 30.0f, 0.28f,
                           {0.4f, 0.7f, 0.9f, 0.8f});
            }
        }
    }

    // Layout owns the controls' labels, placement and colors.
    for (const char* id : {"avatarZoomIn", "avatarZoomOut", "avatarViewReset"}) {
        const GuiElement* element = layout.get(id);
        if (!element || !element->visible) continue;
        if (!drawGuiElement(win, *element).clicked) continue;
        if (std::string(id) == "avatarZoomIn") avatarPreview.zoomMainMenu(0.8f);
        else if (std::string(id) == "avatarZoomOut") avatarPreview.zoomMainMenu(1.25f);
        else avatarPreview.resetMainMenuView();
    }

    // Live social counts (authoritative website lease projection, cached by client).
    {
        SocialSnapshot social = socialClientSnapshot();
        GuiCoordinateSystem& cs = GuiCoordinateSystem::instance();
        char line[192];
        snprintf(line, sizeof(line), "ONLINE: %d players  |  %d friends  |  %d Discord  |  %d playing",
                 social.onlinePlayers, social.mimitaFriendsOnline, social.discordFriendsOnline,
                 social.friendsPlayingMimita);
        uiDrawText(line, cs.designToScreenX(850.0f), cs.designToScreenY(777.0f),
                   0.25f, {0.55f, 0.85f, 0.68f, 1.0f});
        if (!social.backendAvailable && !social.lastError.empty()) {
            uiDrawText(("Social: " + social.lastError).c_str(),
                       cs.designToScreenX(850.0f), cs.designToScreenY(807.0f),
                       0.21f, {0.75f, 0.55f, 0.3f, 1.0f});
        }
    }

    UiTickClock& uiClock = mainMenuUiTickClock();
    uiClock.tick();
    drawMainMenuBuildPanel(uiClock.getTick());

    return r;
}
