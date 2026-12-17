#include "music-manager.h"

#include <cstdio>
#include <algorithm>

#include "gui/ui-system.h"
#include "gui/ui-input-ownership.h"
#include "game/window-bridge-module.h"
#include "gui/gui-coord.h"
#include "gui/gui-layout.h"
#include "gui/gui-element-render.h"
#include "gui/overlay-placement.h"

// Reserved notification area is kept only as a safe-area hint; placement is
// now computed by UiOverlay::place with essential navigation zones.
static constexpr float NOTIF_RESERVE = 380.0f;

/** 2026 10 18 1134 jorj todo deaed code review
 * is this 
 * can we do this better
 * not sure
 * like no hardcoded numebrs maybe
 * just like
 * make a function that gets the screen size and hten scale things 
 * from that function getting screen size maybe 
 */
void MusicManager::drawNowPlayingPopup()
{
    if (!mPopupEnabled || !mTrackJustChanged) return;

    float sw = uiScreenW();
    float sh = uiScreenH();

    float pw = 340.0f;
    float ph = 72.0f;
    const UIRect viewport = {0.0f, 0.0f, sw, sh};
    const UIRect desired = {sw - pw - 20.0f, 20.0f, pw, ph};
    const std::vector<UIRect> avoid = UiOverlay::essentialZones(viewport);
    UIRect popupRect = UiOverlay::place("top-right", desired, avoid, viewport);
    float px = popupRect.x;
    float py = popupRect.y;
    GuiLayout& mLayout = GuiLayoutManager::instance().getLayout("config/gui/music-widget.json");

    // Popup panel with alpha
    const GuiElement* ppEl = mLayout.get("nowPlayingPopup");
    if (ppEl) {
        GuiElement tmp = *ppEl;
        if (tmp.backgroundColor.size() >= 4) tmp.backgroundColor[3] = mPopupAlpha * 0.92f;
        drawGuiElement(nullptr, tmp, nullptr, &popupRect);
    }

    UIRect hdrRect = {px + 14.0f, py + 8.0f, 200, 20};
    const GuiElement* hdrEl = mLayout.get("nowPlayingHeader");
    if (hdrEl) {
        GuiElement tmp = *hdrEl;
        tmp.textColor = {0.5f, 0.8f, 1.0f, mPopupAlpha};
        drawGuiElement(nullptr, tmp, nullptr, &hdrRect);
    }

    UIRect trkRect = {px + 14.0f, py + 36.0f, 300, 20};
    const GuiElement* trkEl = mLayout.get("nowPlayingTrack");
    if (trkEl) {
        GuiElement tmp = *trkEl;
        tmp.text = currentTrackInfo();
        tmp.textColor = {0.9f, 0.9f, 1.0f, mPopupAlpha};
        drawGuiElement(nullptr, tmp, nullptr, &trkRect);
    }
}

void MusicManager::drawMusicWidget()
{
    if (!mPopupEnabled) return;
    GuiCoordinateSystem& cs = GuiCoordinateSystem::instance();
    GuiLayout& mLayout = GuiLayoutManager::instance().getLayout("config/gui/music-widget.json");

    // Get cursor in design coordinates
    double mx = 0.0, my = 0.0;
    mimita::game::hostCursorPos(mx, my);
    double fbx, fby;
    cs.cursorWindowToScreen(mx, my, fbx, fby);
    float cdx = cs.screenToDesignX((float)fbx);
    float cdy = cs.screenToDesignY((float)fby);

    // Safe-area placement in design coordinates (1920x1080). Essential
    // navigation zones (bottom strip and top-left back affordance) are avoided
    // instead of relying on a hardcoded bottom-right offset.
    const UIRect screenViewport = {0.0f, 0.0f, 1920.0f, 1080.0f};
    const std::vector<UIRect> avoid = UiOverlay::essentialZones(screenViewport);
    const float iconS = 36.0f;
    const UIRect desiredIcon = {1920.0f - iconS - 12.0f, 12.0f, iconS, iconS};
    const UIRect iconRect = UiOverlay::place("top-right", desiredIcon, avoid,
                                             screenViewport);
    const float panelW = 300.0f;
    const float panelH = 210.0f;
    const float panelTop = iconRect.y + iconS + 6.0f;
    const UIRect panelViewport = {0.0f, panelTop, 1920.0f,
                                  1080.0f - panelTop};
    const UIRect desiredPanel = {iconRect.x + iconS - panelW, panelTop + 2.0f,
                                 panelW, panelH};
    const UIRect panelRect = UiOverlay::place("top-right", desiredPanel, avoid,
                                              panelViewport);
    UiInputOwnership::instance().registerDesignRegion(
        "music.icon", iconRect, 2);
    if (mWidgetPanelOpen)
        UiInputOwnership::instance().registerDesignRegion(
            "music.panel", panelRect, 2);

    // Hover detection
    bool hoverIcon = cdx >= iconRect.x && cdx <= iconRect.x + iconRect.w &&
                     cdy >= iconRect.y && cdy <= iconRect.y + iconRect.h;
    bool hoverPanel = cdx >= panelRect.x && cdx <= panelRect.x + panelRect.w &&
                      cdy >= panelRect.y && cdy <= panelRect.y + panelRect.h;
    bool hoverAny = hoverIcon || hoverPanel;

    if (hoverAny) {
        mWidgetCloseTimer = 2.0f;
        mWidgetPanelOpen = true;
    } else if (mWidgetPanelOpen) {
        mWidgetCloseTimer -= mWidgetDt;
        if (mWidgetCloseTimer <= 0.0f) {
            mWidgetPanelOpen = false;
            mWidgetCloseTimer = 0.0f;
        }
    }

    // Helpers: draw element with dynamic position
    auto dynEl = [&](const std::string& id, UIRect designRect) -> bool {
        const GuiElement* el = mLayout.get(id);
        return el && drawGuiElement(nullptr, *el, nullptr, &designRect).clicked;
    };
    auto dynText = [&](const std::string& id, UIRect designRect, const std::string& text) {
        const GuiElement* el = mLayout.get(id);
        if (!el) return;
        GuiElement tmp = *el;
        tmp.text = text;
        drawGuiElement(nullptr, tmp, nullptr, &designRect);
    };

    // Icon
    drawGuiElement(nullptr, *mLayout.get("icon"), nullptr, &iconRect);
    uiDrawText("♪", uiScaleX(iconRect.x + 7.0f), uiScaleY(iconRect.y + 5.0f), 0.5f,
               {0.7f, 0.85f, 1.0f, 0.9f});

    if (!mWidgetPanelOpen) return;

    // Panel
    drawGuiElement(nullptr, *mLayout.get("panel"), nullptr, &panelRect);

    float y = panelRect.y + 10.0f;
    UIRect headerRect = {panelRect.x + 12.0f, y, 200, 24};
    dynText("musicPlayerHeader", headerRect, "MUSIC PLAYER");
    y += 26.0f;

    UIRect trackRect = {panelRect.x + 12.0f, y, 280, 20};
    dynText("trackInfo", trackRect, currentTrackInfo());
    y += 26.0f;

    // Transport buttons
    const float btnW = 50.0f;
    const float btnH = 26.0f;
    const float gap = 8.0f;
    UIRect pauseRect = {panelRect.x + 12.0f, y, btnW, btnH};
    if (dynEl("musicPause", pauseRect)) {
        if (isPlaying()) pause(); else resume();
    }
    UIRect skipRect = {panelRect.x + 12.0f + (btnW + gap), y, btnW, btnH};
    if (dynEl("musicSkip", skipRect)) skip();
    UIRect prevRect = {panelRect.x + 12.0f + (btnW + gap) * 2, y, btnW, btnH};
    if (dynEl("musicPrev", prevRect)) previous();
    y += btnH + 14.0f;

    // Volume slider
    if (uiSlider(nullptr, "", {panelRect.x + 12.0f, y, panelW - 24.0f, 20.0f}, &mVolume, 0.0f, 1.0f))
        applyVolume();
    y += 28.0f;

    // Mute toggle
    UIRect muteRect = {panelRect.x + 12.0f, y, 80.0f, 24.0f};
    {
        const GuiElement* muteEl = mLayout.get("musicMute");
        if (muteEl) {
            GuiElement tmp = *muteEl;
            tmp.text = mMuted ? "MUTED" : "MUTE ON";
            if (drawGuiElement(nullptr, tmp, nullptr, &muteRect).clicked)
                setMuted(!mMuted);
        }
    }
    UIRect orderRect = {panelRect.x + 100.0f, y, 82.0f, 24.0f};
    {
        const GuiElement* orderEl = mLayout.get("musicOrder");
        if (orderEl) {
            GuiElement tmp = *orderEl;
            tmp.text = playlistMode() == PlaylistMode::Shuffle ? "SHUFFLE" : "LINEAR";
            if (drawGuiElement(nullptr, tmp, nullptr, &orderRect).clicked)
                setPlaylistMode(playlistMode() == PlaylistMode::Shuffle
                    ? PlaylistMode::Linear : PlaylistMode::Shuffle);
        }
    }
    UIRect personalRect = {panelRect.x + 190.0f, y, 98.0f, 24.0f};
    {
        const GuiElement* personalEl = mLayout.get("musicPersonal");
        if (personalEl) {
            GuiElement tmp = *personalEl;
            tmp.text = personalMusicOverride() ? "PERSONAL" : "MODE MUSIC";
            if (drawGuiElement(nullptr, tmp, nullptr, &personalRect).clicked)
                setPersonalMusicOverride(!personalMusicOverride());
        }
    }
    y += 30.0f;

    // Speed controls
    {
        char spBuf[64];
        snprintf(spBuf, sizeof(spBuf), "Speed: %.2fx", mPlaybackSpeed);
        UIRect spLabelRect = {panelRect.x + 12.0f, y, 200, 20};
        dynText("speedLabel", spLabelRect, spBuf);
        y += 22.0f;

        const float spBtnW = 60.0f;
        const float spBtnH = 22.0f;
        UIRect slowRect = {panelRect.x + 12.0f, y, spBtnW, spBtnH};
        if (dynEl("musicSlow", slowRect))
            setPlaybackSpeed(mPlaybackSpeed - 0.1f);
        UIRect resetRect = {panelRect.x + 12.0f + (spBtnW + 6.0f), y, spBtnW, spBtnH};
        if (dynEl("musicReset", resetRect))
            setPlaybackSpeed(1.0f);
        UIRect fastRect = {panelRect.x + 12.0f + (spBtnW + 6.0f) * 2, y, spBtnW, spBtnH};
        if (dynEl("musicFast", fastRect))
            setPlaybackSpeed(mPlaybackSpeed + 0.1f);
    }
}

void MusicManager::drawAllOverlay()
{
    drawNowPlayingPopup();
    drawMusicWidget();
}
