// 08 16 2026, 01 35
#include "input/input-router.h"
#include "input/mouse-lock.h"
/* purpose
* Implements the in-game notification popup system. Rendering is driven by JSON:
* config/gui/notifications.json controls GUI (anchor/offsets/spacing/slide plus
* dynamic-layout keys and the panel/title/text/close/action elements) and
* config/notifications.json controls behavior (max count, durations, fade,
* typewriter speed, enabled). Panels auto-size to content: the message word-wraps
* to the text box width, the box grows with the wrapped lines up to
* max_text_height, and overlong content scrolls (wheel + scrollbar). The message
* types in over revealTicks and the duration timer starts after typing finishes.
* All configs hot-reload; keeps an in-memory log of the last 100 popups.
* Does NOT build notifications for other subsystems or drive any audio.
* Does NOT mutate player settings, network state, or world data.
*/
#include "notifications/notifications.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <fstream>
#include <stdexcept>

#include <nlohmann/json.hpp>
#include <shellapi.h>
#include <windows.h>
#include <GLFW/glfw3.h>

#include "gui/gui-layout.h"
#include "gui/gui-element-render.h"
#include "gui/gui-coord.h"
#include "gui/ui-system-internal.h"
#include "gui/font-stuff/font-loader.h"
#include "utils/tips.h"
#include "debug/debug-log.h"
#include "render/render-command.h"

namespace r = mimita::game::render;
#include "debug/structured-log.h"

using json = nlohmann::json;

namespace {

// Word-wrap `text` to fit `maxWidthPx` at `fontScale`, preserving explicit
// newlines. Greedy wrap: words that fit stay on the current line. A single
// unbreakable word wider than the box hard-breaks across lines so callers can
// keep a fixed font size without overflow or clipping.
std::string wrapTipText(const std::string& text, float maxWidthPx, float fontScale)
{
    std::string out;
    std::string line;
    size_t i = 0;
    while (i < text.size()) {
        size_t start = i;
        while (i < text.size() && text[i] != ' ' && text[i] != '\n') ++i;
        std::string word = text.substr(start, i - start);
        if (i < text.size() && text[i] == ' ') { word += ' '; ++i; }
        const bool forcedBreak = i < text.size() && text[i] == '\n';
        if (forcedBreak) ++i;

        if (uiMeasureText(word.c_str(), fontScale) > maxWidthPx) {
            if (!line.empty()) {
                if (!out.empty()) out += '\n';
                out += line;
                line.clear();
            }
            std::string chunk;
            for (char c : word) {
                if (!chunk.empty() &&
                    uiMeasureText((chunk + c).c_str(), fontScale) > maxWidthPx) {
                    if (!out.empty()) out += '\n';
                    out += chunk;
                    chunk.clear();
                }
                chunk += c;
            }
            if (!chunk.empty()) line = chunk;
        } else if (!line.empty() &&
                   uiMeasureText((line + word).c_str(), fontScale) > maxWidthPx) {
            if (!out.empty()) out += '\n';
            out += line;
            line = word;
        } else {
            line += word;
        }
        if (forcedBreak) {
            if (!out.empty()) out += '\n';
            out += line;
            line.clear();
        }
    }
    if (!line.empty()) {
        if (!out.empty()) out += '\n';
        out += line;
    }
    return out;
}

std::vector<std::string> splitLines(const std::string& text)
{
    std::vector<std::string> lines;
    size_t pos = 0, next;
    while ((next = text.find('\n', pos)) != std::string::npos) {
        lines.push_back(text.substr(pos, next - pos));
        pos = next + 1;
    }
    lines.push_back(text.substr(pos));
    return lines;
}

void replaceAll(std::string& text, const std::string& token, const std::string& value)
{
    size_t pos = 0;
    while ((pos = text.find(token, pos)) != std::string::npos) {
        text.replace(pos, token.size(), value);
        pos += value.size();
    }
}

} // namespace

NotificationSystem& NotificationSystem::instance()
{
    static NotificationSystem sys;
    return sys;
}

void NotificationSystem::loadConfig()
{
    std::ifstream file(mConfigPath);
    if (!file.is_open()) {
        saveConfig();
        return;
    }
    try {
        json j;
        j = nlohmann::json::parse(file, nullptr, true, true);
        mMaxCount = j.value("max_count", 3);
        mDefaultDurationTicks = j.value("default_duration_ticks", 300u);
        mTipDurationTicks = j.value("tip_duration_ticks", 0u);
        mFadeInTicks = j.value("fade_in_ticks", 12u);
        mFadeOutTicks = j.value("fade_out_ticks", 30u);
        mEnabled = j.value("enabled", true);
        mShowInGame = j.value("show_in_game", true);
        mTypewriterEnabled = j.value("typewriter_enabled", true);
        mCharsPerTick = j.value("chars_per_tick", 1u);
        if (mCharsPerTick < 1) mCharsPerTick = 1;
        mTypewriterDelayTicks = j.value("typewriter_delay_ticks", 4u);
        mHotReloadNotice = j.value("hot_reload_notice", true);
        if (j.contains("hot_reload") && j["hot_reload"].is_object()) {
            const auto& hot = j["hot_reload"];
            mHotReloadVerbosity = hot.value("verbosity", mHotReloadVerbosity);
            mHotReloadShowFiles = hot.value("show_files", mHotReloadShowFiles);
            mHotReloadNotice = hot.value("enabled", mHotReloadNotice);
        }
        float hours = j.value("temp_mute_hours", 0.0f);
        mTempMuteUntilTick = hours > 0.0f
            ? nowTick() + (uint64_t)(hours * 3600.0 * 60.0)
            : 0;
        std::error_code ec;
        mConfigLastWrite = std::filesystem::last_write_time(mConfigPath, ec);
        Debug::log(Debug::Category::Gui, "[NOTIFS CONFIG] loaded max=%d durationTicks=%llu enabled=%d showInGame=%d typewriter=%d\n",
                   mMaxCount, (unsigned long long)mDefaultDurationTicks, (int)mEnabled, (int)mShowInGame,
                   (int)mTypewriterEnabled);
    } catch (const std::exception& e) {
        Debug::log(Debug::Category::Gui, "[NOTIFS] config parse error: %s\n", e.what());
    }
}

void NotificationSystem::saveConfig()
{
    try {
        std::error_code ec;
        std::filesystem::create_directories(
            std::filesystem::path(mConfigPath).parent_path(), ec);
        json j;
        j["max_count"] = mMaxCount;
        j["default_duration_ticks"] = mDefaultDurationTicks;
        j["tip_duration_ticks"] = mTipDurationTicks;
        j["fade_in_ticks"] = mFadeInTicks;
        j["fade_out_ticks"] = mFadeOutTicks;
        j["enabled"] = mEnabled;
        j["show_in_game"] = mShowInGame;
        j["typewriter_enabled"] = mTypewriterEnabled;
        j["hot_reload_notice"] = mHotReloadNotice;
        j["hot_reload"] = {
            {"enabled", mHotReloadNotice},
            {"verbosity", mHotReloadVerbosity},
            {"show_files", mHotReloadShowFiles}};
        j["chars_per_tick"] = mCharsPerTick;
        j["typewriter_delay_ticks"] = mTypewriterDelayTicks;
        j["temp_mute_hours"] = (float)tempMuteRemainingTicks() / (3600.0f * 60.0f);
        std::ofstream file(mConfigPath);
        if (file.is_open()) {
            file << j.dump(4);
            file.close();
        }
        mConfigLastWrite = std::filesystem::last_write_time(mConfigPath, ec);
    } catch (const std::exception& e) {
        Debug::log(Debug::Category::Gui, "[NOTIFS] config save error: %s\n", e.what());
    }
}

void NotificationSystem::loadGuiConfig()
{
    std::ifstream file(mGuiConfigPath);
    if (!file.is_open()) return;
    try {
        json j;
        j = nlohmann::json::parse(file, nullptr, true, true);
        if (!j.contains("render")) return;
        const json& r = j["render"];
        mAnchor = r.value("anchor", std::string("bottom_right"));
        mOffsetRight = r.value("offset_right", 20.0f);
        mOffsetBottom = r.value("offset_bottom", 10.0f);
        mOffsetTop = r.value("offset_top", 10.0f);
        mOffsetLeft = r.value("offset_left", 20.0f);
        mSpacing = r.value("spacing", 8.0f);
        mSlideInPx = r.value("slide_in_px", 200.0f);
        mPanelAlpha = r.value("panel_alpha", 0.95f);
        mHoverBrighten = r.value("hover_brighten", 0.15f);
        mPaddingX = r.value("padding_x", 12.0f);
        mPaddingY = r.value("padding_y", 8.0f);
        mGapTitleText = r.value("gap_title_text", 6.0f);
        mGapTextAction = r.value("gap_text_action", 8.0f);
        mMaxTextHeight = r.value("max_text_height", 120.0f);
        if (r.contains("dev_timer_tip")) {
            const auto& tip = r.at("dev_timer_tip");
            auto titleColor = tip.at("title_color").get<std::vector<float>>();
            auto textColor = tip.at("text_color").get<std::vector<float>>();
            if (titleColor.size() != 3 || textColor.size() != 3 ||
                !std::all_of(titleColor.begin(), titleColor.end(), [](float c) { return c >= 0.0f && c <= 1.0f; }) ||
                !std::all_of(textColor.begin(), textColor.end(), [](float c) { return c >= 0.0f && c <= 1.0f; }))
                throw std::runtime_error("dev_timer_tip colors must be RGB values in [0,1]");
            mDevTimerTitleColor = std::move(titleColor);
            mDevTimerTextColor = std::move(textColor);
        }
        if (r.contains("hot_reload")) {
            const auto& warm = r.at("hot_reload");
            auto readColor = [](const json& value, const char* key,
                                std::vector<float> fallback) {
                if (!value.contains(key) || !value[key].is_array())
                    return fallback;
                auto color = value[key].get<std::vector<float>>();
                if (color.size() != 4)
                    return fallback;
                for (float c : color)
                    if (c < 0.0f || c > 1.0f)
                        return fallback;
                return color;
            };
            mHotReloadPanelColor = readColor(
                warm, "panel_color", mHotReloadPanelColor);
            auto title = readColor(warm, "title_color", {0.55f, 1.0f, 0.65f, 1.0f});
            auto text = readColor(warm, "text_color", {0.65f, 1.0f, 0.72f, 1.0f});
            mHotReloadTitleColor = {title[0], title[1], title[2]};
            mHotReloadTextColor = {text[0], text[1], text[2]};
        }
        std::error_code ec;
        mGuiConfigLastWrite = std::filesystem::last_write_time(mGuiConfigPath, ec);
        Debug::log(Debug::Category::Gui,
                   "[NOTIFS GUI] loaded anchor=%s offsets=(%g,%g,%g,%g) spacing=%g slide=%g maxTextH=%g\n",
                   mAnchor.c_str(), mOffsetRight, mOffsetBottom, mOffsetTop, mOffsetLeft,
                   mSpacing, mSlideInPx, mMaxTextHeight);
    } catch (const std::exception& e) {
        Debug::log(Debug::Category::Gui, "[NOTIFS GUI] render config parse error: %s\n", e.what());
    }
}

void NotificationSystem::loadTipsConfig()
{
    std::ifstream file(mTipsConfigPath);
    if (!file.is_open()) {
        saveTipsConfig();
        return;
    }
    try {
        json j;
        j = nlohmann::json::parse(file, nullptr, true, true);
        mTipsEnabled = j.value("enabled", true);
        mTipMinTicks = j.value("minimum_ticks_between_tips", 60u);
        mTipMaxTicks = j.value("maximum_ticks_between_tips", 1800u);
        if (mTipMinTicks < 1) mTipMinTicks = 1;
        if (mTipMaxTicks < mTipMinTicks) mTipMaxTicks = mTipMinTicks;
        std::error_code ec;
        mTipsConfigLastWrite = std::filesystem::last_write_time(mTipsConfigPath, ec);
        Debug::log(Debug::Category::Gui, "[TIPS CONFIG] loaded enabled=%d min=%llu max=%llu\n",
                   (int)mTipsEnabled, (unsigned long long)mTipMinTicks,
                   (unsigned long long)mTipMaxTicks);
    } catch (const std::exception& e) {
        Debug::log(Debug::Category::Gui, "[TIPS CONFIG] parse error: %s\n", e.what());
    }
}

void NotificationSystem::loadDevTimerTipsConfig()
{
    std::ifstream file(mDevTimerTipsConfigPath);
    if (!file.is_open()) return;
    std::error_code ec;
    mDevTimerTipsConfigLastWrite = std::filesystem::last_write_time(mDevTimerTipsConfigPath, ec);
    try {
        const json j = json::parse(file, nullptr, true, true);
        const bool enabled = j.at("enabled").get<bool>();
        const auto title = j.at("title").get<std::string>();
        const auto format = j.at("text_format").get<std::string>();
        const auto duration = j.at("duration_ticks").get<uint64_t>();
        const auto mode = j.value("mode", std::string("random"));
        const auto repeatMessage = j.value("repeat_message", std::string());
        const auto messages = j.value("messages", std::vector<std::string>());
        if (title.empty() || format.find("{seconds}") == std::string::npos ||
            format.find("{message}") == std::string::npos || duration == 0 ||
            (mode != "random" && mode != "repeat") ||
            (mode == "random" && messages.empty()) ||
            (mode == "repeat" && repeatMessage.empty()) ||
            std::any_of(messages.begin(), messages.end(), [](const std::string& s) { return s.empty(); }))
            throw std::runtime_error("invalid timer title, format, duration, mode, or messages");
        if (enabled && !mDevTimerTipsEnabled) mDevTimerLoggedTips = 0;
        mDevTimerTipsEnabled = enabled;
        mDevTimerTitle = title;
        mDevTimerTextFormat = format;
        mDevTimerDurationTicks = duration;
        mDevTimerMode = mode;
        mDevTimerRepeatMessage = repeatMessage;
        mDevTimerMessages = messages;
        mLastDevTimerMessage = -1;
        StructuredLogger::instance().writeEvent(
            StructuredCategory::Gui, StructuredLevel::Important,
            "dev_timer_tips.config_loaded", "", "validated local timer tip configuration",
            (uint32_t)nowTick(), {{"enabled", enabled}, {"mode", mode},
                                  {"message_count", messages.size()},
                                  {"duration_ticks", duration}}, __FILE__, __LINE__, __func__);
    } catch (const std::exception& e) {
        StructuredLogger::instance().writeEvent(
            StructuredCategory::Gui, StructuredLevel::Errors,
            "dev_timer_tips.config_rejected", "", e.what(), (uint32_t)nowTick(),
            {{"path", mDevTimerTipsConfigPath}}, __FILE__, __LINE__, __func__);
    }
}

bool NotificationSystem::saveDevTimerTipsConfig()
{
    try {
        json j = {{"enabled", mDevTimerTipsEnabled}, {"title", mDevTimerTitle},
                  {"text_format", mDevTimerTextFormat},
                  {"duration_ticks", mDevTimerDurationTicks}, {"mode", mDevTimerMode},
                  {"repeat_message", mDevTimerRepeatMessage}, {"messages", mDevTimerMessages}};
        std::ofstream file(mDevTimerTipsConfigPath);
        if (!file.is_open()) return false;
        file << j.dump(2) << '\n';
        file.close();
        if (!file.good()) return false;
        std::error_code ec;
        mDevTimerTipsConfigLastWrite = std::filesystem::last_write_time(mDevTimerTipsConfigPath, ec);
        return !ec;
    } catch (const std::exception& e) {
        StructuredLogger::instance().writeEvent(
            StructuredCategory::Gui, StructuredLevel::Errors,
            "dev_timer_tips.config_save_failed", "", e.what(), (uint32_t)nowTick(),
            {{"path", mDevTimerTipsConfigPath}}, __FILE__, __LINE__, __func__);
        return false;
    }
}

void NotificationSystem::saveTipsConfig()
{
    try {
        json j;
        j["enabled"] = mTipsEnabled;
        j["minimum_ticks_between_tips"] = mTipMinTicks;
        j["maximum_ticks_between_tips"] = mTipMaxTicks;
        std::ofstream file(mTipsConfigPath);
        if (file.is_open()) {
            file << j.dump(4);
            file.close();
        }
        std::error_code ec;
        mTipsConfigLastWrite = std::filesystem::last_write_time(mTipsConfigPath, ec);
    } catch (const std::exception& e) {
        Debug::log(Debug::Category::Gui, "[TIPS CONFIG] save error: %s\n", e.what());
    }
}

void NotificationSystem::pollReload()
{
    {
        std::error_code ec;
        auto wt = std::filesystem::last_write_time(mConfigPath, ec);
        if (!ec && wt != mConfigLastWrite) {
            mConfigLastWrite = wt;
            loadConfig();
        }
    }
    {
        std::error_code ec;
        auto wt = std::filesystem::last_write_time(mTipsConfigPath, ec);
        if (!ec && wt != mTipsConfigLastWrite) {
            mTipsConfigLastWrite = wt;
            loadTipsConfig();
        }
    }
    {
        std::error_code ec;
        auto wt = std::filesystem::last_write_time(mDevTimerTipsConfigPath, ec);
        if (!ec && wt != mDevTimerTipsConfigLastWrite)
            loadDevTimerTipsConfig();
    }
    {
        std::error_code ec;
        auto wt = std::filesystem::last_write_time(mGuiConfigPath, ec);
        if (!ec && wt != mGuiConfigLastWrite) {
            mGuiConfigLastWrite = wt;
            loadGuiConfig();
        }
    }
}

void NotificationSystem::advanceTicks()
{
    mClock.tick();
}

void NotificationSystem::updateTips()
{
    if (!mTipsEnabled || Tips::count() <= 0) return;
    if (mNextTipTick == 0) {
        scheduleNextTip();
        return;
    }
    if (nowTick() >= mNextTipTick) {
        pushTip();
        scheduleNextTip();
    }
}

void NotificationSystem::updateDevTimerTips()
{
    if (!mDevTimerTipsEnabled ||
        (mDevTimerMode == "random" && mDevTimerMessages.empty())) return;
    const auto seconds = (uint64_t)std::chrono::duration_cast<std::chrono::seconds>(
        std::chrono::steady_clock::now() - mSessionStart).count();
    if (seconds == 0 || seconds == mLastDevTimerSecond) return;
    mLastDevTimerSecond = seconds;

    int index = -1;
    std::string selectedMessage = mDevTimerRepeatMessage;
    if (mDevTimerMode == "random") {
        std::uniform_int_distribution<int> dist(0, (int)mDevTimerMessages.size() - 1);
        index = dist(mDevTimerRng);
        if (mDevTimerMessages.size() > 1 && index == mLastDevTimerMessage)
            index = (index + 1) % (int)mDevTimerMessages.size();
        mLastDevTimerMessage = index;
        selectedMessage = mDevTimerMessages[index];
    }
    std::string message = mDevTimerTextFormat;
    replaceAll(message, "{seconds}", std::to_string(seconds));
    replaceAll(message, "{message}", selectedMessage);
    const bool posted = pushWithAccent(mDevTimerTitle, message, mDevTimerDurationTicks,
                                       {}, Accent::DevTimer, true);
    if (++mDevTimerLoggedTips <= 3 || seconds % 60 == 0) {
        StructuredLogger::instance().writeEvent(
            StructuredCategory::Gui, StructuredLevel::Important,
            "dev_timer_tips.tick", "", posted ? "notification posted" : "notifications disabled or muted",
            (uint32_t)nowTick(), {{"elapsed_seconds", seconds}, {"mode", mDevTimerMode},
                                  {"message_index", index},
                                  {"posted", posted}}, __FILE__, __LINE__, __func__);
    }
}

void NotificationSystem::scheduleNextTip()
{
    static bool seeded = false;
    if (!seeded) {
        std::srand((unsigned)std::time(nullptr));
        seeded = true;
    }
    uint64_t range = mTipMaxTicks - mTipMinTicks;
    uint64_t extra = range > 0 ? (uint64_t)(std::rand() % (int)(range + 1)) : 0;
    mNextTipTick = nowTick() + mTipMinTicks + extra;
}

void NotificationSystem::push(const std::string& title, const std::string& message,
                              uint64_t durationTicks, const Action& action)
{
    pushWithAccent(title, message, durationTicks, action, Accent::Default);
}

bool NotificationSystem::pushWithAccent(const std::string& title,
                                        const std::string& message,
                                        uint64_t durationTicks,
                                        const Action& action, Accent accent,
                                        bool instantText)
{
    if (!mEnabled || tempMuted()) return false;
    pruneExpired();

    Notification n;
    n.title = title;
    n.message = message;
    n.startTick = nowTick();
    n.durationTicks = durationTicks > 0 ? durationTicks : mDefaultDurationTicks;
    n.action = action;
    n.accent = accent;

    // Typewriter: reveal the message over revealTicks and start the lifetime
    // timer AFTER typing finishes so the full text stays visible for the
    // requested duration.
    n.revealTicks = 0;
    if (mTypewriterEnabled && !instantText && !n.message.empty()) {
        uint64_t typeTicks =
            (uint64_t)((n.message.size() + mCharsPerTick - 1) / mCharsPerTick) +
            mTypewriterDelayTicks;
        n.revealTicks = typeTicks;
        n.durationTicks += typeTicks;
    }

    if (accent == Accent::DevTimer && (int)mNotifications.size() >= mMaxCount) {
        auto oldTimer = std::find_if(mNotifications.begin(), mNotifications.end(),
            [](const Notification& existing) { return existing.accent == Accent::DevTimer; });
        if (oldTimer == mNotifications.end()) return false;
        mNotifications.erase(oldTimer);
    }
    mNotifications.push_back(n);
    recordHistory(n);

    if ((int)mNotifications.size() > mMaxCount)
        mNotifications.erase(mNotifications.begin());
    return true;
}

void NotificationSystem::pushCritical(const std::string& title,
                                      const std::string& message,
                                      uint64_t durationTicks)
{
    pushWithAccent(title, message, durationTicks, {}, Accent::Critical);
}

void NotificationSystem::pushHostCommand(const std::string& title,
                                         const std::string& message,
                                         uint64_t durationTicks)
{
    pushWithAccent(title, message, durationTicks, {}, Accent::HostCommand);
}

void NotificationSystem::pushImportant(const std::string& title,
                                       const std::string& message,
                                       uint64_t durationTicks)
{
    pushWithAccent(title, message, durationTicks, {}, Accent::Important);
}

bool NotificationSystem::pushImportantAction(const std::string& title,
                                             const std::string& message,
                                             uint64_t durationTicks,
                                             const Action& action,
                                             bool instantText)
{
    return pushWithAccent(title, message, durationTicks, action,
                          Accent::Important, instantText);
}

void NotificationSystem::pushHotReload(const std::string& title,
                                       const std::string& message,
                                       uint64_t durationTicks)
{
    if (!mHotReloadNotice)
        return;
    pushWithAccent(title, message, durationTicks, {}, Accent::HotReload);
}

void NotificationSystem::pushHotReloadFailure(const std::string& title,
                                              const std::string& message,
                                              uint64_t durationTicks)
{
    if (!mHotReloadNotice)
        return;
    pushWithAccent(title, message, durationTicks, {}, Accent::Critical);
}

void NotificationSystem::setHotReloadVerbosity(const std::string& verbosity)
{
    mHotReloadVerbosity = (verbosity == "minimal" || verbosity == "none")
        ? verbosity : "all";
}

void NotificationSystem::setHotReloadShowFiles(bool show)
{
    mHotReloadShowFiles = show;
}

void NotificationSystem::pushBuildNotice()
{
    char exePath[MAX_PATH];
    std::string buildTime = "unknown";
    if (GetModuleFileNameA(nullptr, exePath, MAX_PATH) != 0) {
        WIN32_FILE_ATTRIBUTE_DATA data;
        if (GetFileAttributesExA(exePath, GetFileExInfoStandard, &data)) {
            SYSTEMTIME st;
            if (FileTimeToSystemTime(&data.ftLastWriteTime, &st)) {
                char buf[32];
                snprintf(buf, sizeof(buf), "%02u-%02u-%04u %02u:%02u",
                         st.wMonth, st.wDay, st.wYear, st.wHour, st.wMinute);
                buildTime = buf;
            }
        }
    }

    Action a;
    a.type = ActionType::OpenUrl;
    a.payload = "https://www.mimita.fun";
    a.label = "mimita.fun";
    push("mimita.exe", std::string("build ") + buildTime,
         mDefaultDurationTicks, a);
}

void NotificationSystem::pushTip(bool force)
{
    if ((!force && !mTipsEnabled) || Tips::count() <= 0) return;
    std::string tip = Tips::getRandomTip();
    if (tip.empty()) return;

    char title[32];
    snprintf(title, sizeof(title), "TIP #%d", Tips::lastIndex() + 1);

    Action a;
    a.type = ActionType::Callback;
    a.label = "NEW TIP";
    a.callback = [this] { pushTip(); };

    const uint64_t duration = mTipDurationTicks > 0 ? mTipDurationTicks : mDefaultDurationTicks;
    push(title, tip, duration, a);
}

bool NotificationSystem::hasVisibleAction(const std::string& actionId) const
{
    if (!mEnabled || tempMuted()) return false;
    const uint64_t now = nowTick();
    for (auto it = mNotifications.rbegin(); it != mNotifications.rend(); ++it) {
        if (it->action.id != actionId || it->action.type == ActionType::None)
            continue;
        if (!it->visibleActionable) continue;
        if (it->lastRenderedTick != 0 && now - it->lastRenderedTick <= 30)
            return true;
    }
    return false;
}

bool NotificationSystem::withdrawNotice(const std::string& noticeId,
                                        const std::string& reason)
{
    if (noticeId.empty()) return false;
    const size_t before = mNotifications.size();
    mNotifications.erase(
        std::remove_if(mNotifications.begin(), mNotifications.end(),
            [&](const Notification& n) { return n.action.noticeId == noticeId; }),
        mNotifications.end());
    const bool removed = mNotifications.size() != before;
    if (removed)
    {
        StructuredLogger::instance().writeEvent(
            StructuredCategory::Gui, StructuredLevel::Important,
            "ui.server-notice.withdrawn", noticeId,
            "server notice withdrawn before activation", 0,
            {{"notice_id", noticeId}, {"reason", reason}},
            __FILE__, __LINE__, __func__);
    }
    return removed;
}

bool NotificationSystem::activateLatestJoinAction()
{
    pruneExpired();
    if (!mEnabled || tempMuted()) return false;
    const uint64_t now = nowTick();
    for (size_t idx = mNotifications.size(); idx > 0; --idx) {
        Notification& n = mNotifications[idx - 1];
        if (n.action.id != "join_server" || n.action.type != ActionType::Callback)
            continue;
        const bool recentRender = n.visibleActionable &&
            n.lastRenderedTick != 0 && now - n.lastRenderedTick <= 30;
        if (!recentRender) {
            StructuredLogger::instance().writeEvent(
                StructuredCategory::Gui, StructuredLevel::Errors,
                "ui.server-notice.activation-rejected",
                n.action.noticeId, "join hotkey ignored for non-visible notice",
                n.lastRenderedTick, {{"notice_id", n.action.noticeId},
                                     {"room_code", n.action.payload},
                                     {"reason_code", "not_visible"},
                                     {"key", "K"}},
                __FILE__, __LINE__, __func__);
            return false;
        }
        const std::string noticeId = n.action.noticeId;
        const std::string roomCode = n.action.payload;
        auto callback = n.action.callback;
        const uint64_t displayedTick = n.startTick;
        mNotifications.erase(mNotifications.begin() + (long)(idx - 1));
        StructuredLogger::instance().writeEvent(
            StructuredCategory::Gui, StructuredLevel::Important,
            "ui.server-notice.activated", noticeId,
            "K selected the displayed join notice", now,
            {{"notice_id", noticeId},
             {"room_code", roomCode},
             {"action_id", "join_server"},
             {"input_source", "key"},
             {"key", "K"},
             {"displayed", true},
             {"display_to_activation_ms",
              (uint64_t)((now >= displayedTick ? now - displayedTick : 0) * 1000 / 60)}},
            __FILE__, __LINE__, __func__);
        if (callback) callback();
        return true;
    }
    return false;
}

void NotificationSystem::recordHistory(const Notification& n)
{
    HistoryEntry e;
    e.title = n.title;
    e.message = n.message;
    e.tick = n.startTick;
    mHistory.push_back(e);
    if (mHistory.size() > kMaxHistory)
        mHistory.erase(mHistory.begin(), mHistory.begin() + (long)(mHistory.size() - kMaxHistory));
}

void NotificationSystem::setEnabled(bool on)
{
    mEnabled = on;
    saveConfig();
    if (!on) clear();
}

void NotificationSystem::setShowInGame(bool on)
{
    mShowInGame = on;
    saveConfig();
}

void NotificationSystem::setTipsEnabled(bool on)
{
    mTipsEnabled = on;
    saveTipsConfig();
}

bool NotificationSystem::setDevTimerTipsEnabled(bool on)
{
    if (mDevTimerTitle.empty() ||
        (mDevTimerMode == "random" && mDevTimerMessages.empty()) ||
        (mDevTimerMode == "repeat" && mDevTimerRepeatMessage.empty())) return false;
    const bool previous = mDevTimerTipsEnabled;
    mDevTimerTipsEnabled = on;
    if (!saveDevTimerTipsConfig()) {
        mDevTimerTipsEnabled = previous;
        return false;
    }
    mLastDevTimerSecond = (uint64_t)std::chrono::duration_cast<std::chrono::seconds>(
        std::chrono::steady_clock::now() - mSessionStart).count();
    if (on) mDevTimerLoggedTips = 0;
    StructuredLogger::instance().writeEvent(
        StructuredCategory::Gui, StructuredLevel::Important,
        "dev_timer_tips.toggled", "", "saved local preference", (uint32_t)nowTick(),
        {{"enabled", on}, {"elapsed_seconds", mLastDevTimerSecond}}, __FILE__, __LINE__, __func__);
    return true;
}

void NotificationSystem::setTempMuteHours(float hours)
{
    mTempMuteUntilTick = hours > 0.0f
        ? nowTick() + (uint64_t)(hours * 3600.0 * 60.0)
        : 0;
    saveConfig();
}

uint64_t NotificationSystem::tempMuteRemainingTicks() const
{
    return mTempMuteUntilTick > nowTick() ? mTempMuteUntilTick - nowTick() : 0;
}

void NotificationSystem::pruneExpired()
{
    mNotifications.erase(
        std::remove_if(mNotifications.begin(), mNotifications.end(),
            [&](const Notification& n) {
                return mClock.getElapsedTicks(n.startTick) >= n.durationTicks;
            }),
        mNotifications.end());
}

NotificationSystem::NotificationLayout
NotificationSystem::computeLayout(size_t index, uint64_t elapsed)
{
    const Notification& notif = mNotifications[index];
    GuiCoordinateSystem& cs = GuiCoordinateSystem::instance();
    GuiLayout& layout = GuiLayoutManager::instance().getLayout(mGuiConfigPath);
    const GuiElement* panelEl = layout.get("notifPanel");
    const GuiElement* titleEl = layout.get("notifTitle");
    const GuiElement* textEl = layout.get("notifText");
    const GuiElement* actionEl = layout.get("notifAction");

    NotificationLayout L;

    if (elapsed < mFadeInTicks) {
        float t = mFadeInTicks > 0 ? (float)elapsed / (float)mFadeInTicks : 1.0f;
        L.alpha = t;
        L.slide = (1.0f - t) * mSlideInPx;
    } else if (elapsed >= notif.durationTicks - mFadeOutTicks) {
        float t = mFadeOutTicks > 0
            ? (float)(elapsed - (notif.durationTicks - mFadeOutTicks)) / (float)mFadeOutTicks
            : 1.0f;
        L.alpha = 1.0f - t;
    }

    // Typewriter reveal: the message is progressively exposed over revealTicks.
    // The reveal window is linear so the whole message is shown exactly when
    // revealTicks elapses.
    const size_t len = notif.message.size();
    size_t revealCount = len;
    if (notif.revealTicks > 0) {
        uint64_t prog = std::min<uint64_t>(elapsed, notif.revealTicks);
        revealCount = (size_t)(len * (double)prog / (double)notif.revealTicks);
        if (revealCount > len) revealCount = len;
    }
    const std::string revealed = notif.message.substr(0, revealCount);

    // Message box width comes from notifText.width (X); fallback near-full.
    const float w = panelEl && panelEl->w > 0.0f ? panelEl->w : 360.0f;
    L.padX = mPaddingX;
    L.boxW = textEl && textEl->w > 0.0f ? textEl->w : (w - 56.0f);
    const float availWPx = cs.designToScreenX(L.boxW - L.padX * 2.0f);

    // Always render at the configured font size; over-wide words are broken
    // across lines by wrapTipText so nothing shrinks or clips.
    L.fontSize = textEl && textEl->fontSize > 0.0f ? textEl->fontSize : 0.34f;
    L.lines = splitLines(wrapTipText(revealed, availWPx, L.fontSize));
    L.lineHPx = (float)fontLineHeight * L.fontSize;
    L.contentHPx = (float)L.lines.size() * L.lineHPx;

    // The message area grows with the wrapped content, capped, then scrolls.
    L.textH = std::min(L.contentHPx / cs.scaleY(), mMaxTextHeight);
    L.scrollable = L.contentHPx > cs.designToScreenY(L.textH) + 0.5f;
    L.hasAction = actionEl && notif.action.type != ActionType::None;

    const float padY = mPaddingY;
    const float titleH = titleEl && titleEl->h > 0.0f ? titleEl->h : 18.0f;
    const float actionH = actionEl && actionEl->h > 0.0f ? actionEl->h : 22.0f;
    L.textY = padY + titleH + mGapTitleText;
    L.panelH = L.textY + L.textH + padY;
    if (L.hasAction) L.panelH += mGapTextAction + actionH;
    return L;
}

void NotificationSystem::drawMessage(size_t index, const UIRect& box,
                                     const NotificationLayout& L,
                                     bool mouseUnlocked, float cursorX, float cursorY)
{
    Notification& notif = mNotifications[index];
    const uint64_t elapsed = mClock.getElapsedTicks(notif.startTick);
    GuiCoordinateSystem& cs = GuiCoordinateSystem::instance();
    const GuiElement* textEl = GuiLayoutManager::instance()
        .getLayout(mGuiConfigPath).get("notifText");
    if (!textEl) return;

    // Scissored box, wheel scroll, and auto-follow the newest text while the
    // typewriter is still revealing.
    const float drawX = box.x + L.padX;
    const float drawY = box.y + L.textY;
    const float drawW = (textEl->w > 0.0f ? textEl->w : L.boxW) - L.padX * 2.0f;
    const float sx = cs.designToScreenX(drawX);
    const float sy = cs.designToScreenY(drawY);
    const float clipW = cs.designToScreenX(drawW);
    const float clipH = cs.designToScreenY(L.textH);

    float maxScroll = std::max(0.0f, L.contentHPx - clipH);
    UIScrollState& sc = notif.scroll;

    // Wheel scroll while hovering the message area.
    if (mouseUnlocked && maxScroll > 0.0f &&
        pointIn(cursorX, cursorY, UIRect{sx, sy, clipW, clipH})) {
        double delta = UISys::gScrollYOffset;
        UISys::gScrollYOffset = 0.0;
        sc.scrollY = std::clamp(sc.scrollY - (float)(delta * 40.0), 0.0f, maxScroll);
    }

    // Auto-follow the newest text unless the user scrolled up.
    const bool typing = notif.revealTicks > 0 && elapsed < notif.revealTicks;
    const bool atBottom = sc.scrollY >= maxScroll - 1.0f;
    if ((typing || elapsed >= notif.revealTicks) && atBottom)
        sc.scrollY = maxScroll;
    sc.scrollY = std::clamp(sc.scrollY, 0.0f, maxScroll);

    // Vertical alignment only applies when the content fits the box.
    float vShift = 0.0f;
    if (!L.scrollable) {
        if (textEl->verticalAlign == "middle")
            vShift = (clipH - L.contentHPx) * 0.5f;
        else if (textEl->verticalAlign == "bottom")
            vShift = clipH - L.contentHPx;
    }

    // Scissor the message to its box so scrolled text stays clipped.
    r::pushState();
    r::enable(r::Capability::ScissorTest);
    r::scissor((int)sx, (int)((float)UISys::gFbH - sy - clipH),
               std::max(0, (int)clipW), std::max(0, (int)clipH));

    glm::vec4 color = textEl->getTextColorVec();
    color.a *= L.alpha;
    if (notif.accent == Accent::Critical)
    {
        color.r = 1.0f;
        color.g = 0.30f;
        color.b = 0.25f;
    }
    else if (notif.accent == Accent::Important)
    {
        color.r = 1.0f;
        color.g = 0.86f;
        color.b = 0.15f;
    }
    else if (notif.accent == Accent::HostCommand)
    {
        color.r = 0.78f;
        color.g = 0.62f;
        color.b = 1.0f;
    }
    else if (notif.accent == Accent::DevTimer) {
        color.r = mDevTimerTextColor[0];
        color.g = mDevTimerTextColor[1];
        color.b = mDevTimerTextColor[2];
    }
    else if (notif.accent == Accent::HotReload &&
             mHotReloadTextColor.size() >= 3) {
        color.r = mHotReloadTextColor[0];
        color.g = mHotReloadTextColor[1];
        color.b = mHotReloadTextColor[2];
    }
    float yPx = sy + vShift - sc.scrollY;
    for (const std::string& ln : L.lines) {
        float lx = sx;
        if (textEl->textAlign == "center")
            lx += (clipW - uiMeasureText(ln.c_str(), L.fontSize)) * 0.5f;
        else if (textEl->textAlign == "right")
            lx += clipW - uiMeasureText(ln.c_str(), L.fontSize);
        uiDrawText(ln.c_str(), lx, yPx, L.fontSize, color);
        yPx += L.lineHPx;
    }

    // Restore scissor.
    r::popState();

    // Scrollbar, drawn only when the content overflows the box.
    if (maxScroll > 0.0f) {
        const float sbW = 6.0f;
        const float sbX = sx + clipW - sbW - 2.0f;
        const float thumbH = std::min(clipH, std::max(24.0f, clipH * (clipH / L.contentHPx)));
        const float track = clipH - thumbH;
        const float thumbY = sy + (track > 0.0f ? (sc.scrollY / maxScroll) * track : 0.0f);
        uiDrawRect({sbX, sy, sbW, clipH}, {0.10f, 0.12f, 0.16f, 0.35f}, "notif-scroll-track");
        uiDrawRect({sbX, thumbY, sbW, thumbH}, {0.3f, 0.5f, 0.7f, 0.6f}, "notif-scroll-thumb");
    }
}

void NotificationSystem::render(bool inGameplay)
{
    if (!mEnabled) { clear(); return; }
    if (inGameplay && !mShowInGame) return;
    pruneExpired();
    if (tempMuted() || mNotifications.empty()) return;

    GuiLayout& layout = GuiLayoutManager::instance().getLayout(mGuiConfigPath);
    const GuiElement* panelEl = layout.get("notifPanel");
    const GuiElement* titleEl = layout.get("notifTitle");
    const GuiElement* closeEl = layout.get("notifClose");
    const GuiElement* actionEl = layout.get("notifAction");

    GuiCoordinateSystem& cs = GuiCoordinateSystem::instance();

    const float w = panelEl && panelEl->w > 0.0f ? panelEl->w : 360.0f;
    const float gap = mSpacing;
    const bool anchoredBottom = mAnchor == "bottom_right" || mAnchor == "bottom_left";
    const bool anchoredLeft = mAnchor == "bottom_left" || mAnchor == "top_left";
    const float x = anchoredLeft ? mOffsetLeft : (1920.0f - w - mOffsetRight);
    const float stackEdge = anchoredBottom ? (1080.0f - mOffsetBottom) : mOffsetTop;

    // Only honor clicks when the mouse is unlocked (menus/chat open). During
    // gameplay the locked cursor sits at screen center, far from these boxes.
    const bool mouseUnlocked = !MouseLock::locked();

    // Cursor position in screen space for hover detection.
    double mx = 0.0, my = 0.0;
    double cursorX = 0.0, cursorY = 0.0;
    if (mouseUnlocked) {
        InputRouter::cursorPos(nullptr, &mx, &my);
        cs.cursorWindowToScreen(mx, my, cursorX, cursorY);
    }

    // Title/action/close geometry derived from the layout elements.
    const float padX = mPaddingX;
    const float padY = mPaddingY;
    const float titleH = titleEl && titleEl->h > 0.0f ? titleEl->h : 18.0f;
    const float closeW = closeEl && closeEl->w > 0.0f ? closeEl->w : 26.0f;
    const float closeH = closeEl && closeEl->h > 0.0f ? closeEl->h : 26.0f;
    const float actionW = actionEl && actionEl->w > 0.0f ? actionEl->w : 100.0f;
    const float actionH = actionEl && actionEl->h > 0.0f ? actionEl->h : 22.0f;

    // ── Pass 1: layout each notification. Panel height grows with the wrapped
    // message lines (capped by max_text_height) plus title and optional action
    // row, so each panel sizes itself to its content. ──
    const size_t n = mNotifications.size();
    std::vector<NotificationLayout> info(n);
    for (size_t i = 0; i < n; ++i) {
        const uint64_t elapsed = mClock.getElapsedTicks(mNotifications[i].startTick);
        info[i] = computeLayout(i, elapsed);
    }

    // ── Stack panels from the anchor edge using each panel's own height. ──
    std::vector<float> boxY(n);
    {
        float yCursor = stackEdge;
        for (size_t k = n; k-- > 0;) { // newest (i = n-1) sits nearest the anchor edge
            if (anchoredBottom) {
                boxY[k] = yCursor - info[k].panelH;
                yCursor = boxY[k] - gap;
            } else {
                boxY[k] = yCursor;
                yCursor = boxY[k] + info[k].panelH + gap;
            }
        }
    }

    std::vector<size_t> toRemove;
    for (size_t i = 0; i < n; ++i) {
        Notification& notif = mNotifications[i];
        NotificationLayout& L = info[i];
        if (L.alpha < 0.01f) continue;

        const UIRect box = {x + L.slide, boxY[i], w, L.panelH};

        const bool hovered = mouseUnlocked && pointIn(cursorX, cursorY,
            cs.designToScreen(box));

        if (panelEl) {
            GuiElement tmp = *panelEl;
            if (tmp.backgroundColor.size() >= 4) {
                tmp.backgroundColor[3] = L.alpha * mPanelAlpha;
                if (notif.accent == Accent::HotReload &&
                    mHotReloadPanelColor.size() >= 4) {
                    tmp.backgroundColor[0] = mHotReloadPanelColor[0];
                    tmp.backgroundColor[1] = mHotReloadPanelColor[1];
                    tmp.backgroundColor[2] = mHotReloadPanelColor[2];
                }
                if (hovered) {
                    tmp.backgroundColor[0] = std::min(1.0f, tmp.backgroundColor[0] + mHoverBrighten);
                    tmp.backgroundColor[1] = std::min(1.0f, tmp.backgroundColor[1] + mHoverBrighten);
                    tmp.backgroundColor[2] = std::min(1.0f, tmp.backgroundColor[2] + mHoverBrighten);
                }
            }
            if (hovered && tmp.outlineColor.size() >= 4)
                tmp.outlineColor[3] = 1.0f;
            drawGuiElement(nullptr, tmp, nullptr, &box);
        }

        if (titleEl) {
            GuiElement tmp = *titleEl;
            tmp.text = notif.title;
            if (tmp.textColor.size() >= 4) {
                tmp.textColor[3] = L.alpha;
                if (notif.accent == Accent::Critical) {
                    tmp.textColor[0] = 1.0f;
                    tmp.textColor[1] = 0.30f;
                    tmp.textColor[2] = 0.25f;
                } else if (notif.accent == Accent::Important) {
                    tmp.textColor[0] = 1.0f;
                    tmp.textColor[1] = 0.86f;
                    tmp.textColor[2] = 0.15f;
                } else if (notif.accent == Accent::HostCommand) {
                    tmp.textColor[0] = 0.78f;
                    tmp.textColor[1] = 0.62f;
                    tmp.textColor[2] = 1.0f;
                } else if (notif.accent == Accent::DevTimer) {
                    tmp.textColor[0] = mDevTimerTitleColor[0];
                    tmp.textColor[1] = mDevTimerTitleColor[1];
                    tmp.textColor[2] = mDevTimerTitleColor[2];
                } else if (notif.accent == Accent::HotReload &&
                           mHotReloadTitleColor.size() >= 3) {
                    tmp.textColor[0] = mHotReloadTitleColor[0];
                    tmp.textColor[1] = mHotReloadTitleColor[1];
                    tmp.textColor[2] = mHotReloadTitleColor[2];
                }
            }
            UIRect r = {box.x + padX, box.y + padY,
                        w - padX * 2.0f - closeW - 6.0f, titleH};
            drawGuiElement(nullptr, tmp, nullptr, &r);
        }

        // Message area: scissored box, wheel scroll, and auto-follow while the
        // typewriter reveals (see drawMessage).
        drawMessage(i, box, L, mouseUnlocked, cursorX, cursorY);

        if (closeEl) {
            GuiElement tmp = *closeEl;
            UIRect r = {box.x + w - padX - closeW, box.y + padY, closeW, closeH};
            UIButtonState s = drawGuiElement(nullptr, tmp, nullptr, &r);
            if (mouseUnlocked && s.clicked) toRemove.push_back(i);
        }

        if (actionEl && notif.action.type != ActionType::None) {
            GuiElement tmp = *actionEl;
            if (!notif.action.id.empty())
                tmp.id = "notification_" + notif.action.id +
                    (notif.action.noticeId.empty() ? "" : "_" + notif.action.noticeId);
            tmp.text = notif.action.label.empty() ? "OPEN" : notif.action.label;
            UIRect r = {box.x + w - padX - actionW,
                        box.y + L.panelH - padY - actionH, actionW, actionH};
            UIButtonState s = drawGuiElement(nullptr, tmp, nullptr, &r);
            notif.visibleActionable = true;
            notif.lastRenderedTick = nowTick();
            if (!notif.displayedLogged) {
                notif.displayedLogged = true;
                const uint64_t elapsedTicks = nowTick() >= notif.startTick
                    ? nowTick() - notif.startTick : 0;
                StructuredLogger::instance().writeEvent(
                    StructuredCategory::Gui, StructuredLevel::Important,
                    "ui.server-notice.displayed", notif.action.noticeId,
                    "server notice rendered with a working action", nowTick(),
                    {{"notice_id", notif.action.noticeId},
                     {"room_code", notif.action.payload},
                     {"action_id", notif.action.id.empty() ? "open" : notif.action.id},
                     {"hotkey", notif.action.hotkey},
                     {"widget_id", tmp.id},
                     {"clickable", mouseUnlocked},
                     {"in_gameplay", inGameplay},
                     {"action_rect", {{"x", r.x}, {"y", r.y}, {"w", r.w}, {"h", r.h}}},
                     {"display_delay_ms", elapsedTicks * 1000 / 60},
                     {"message_bytes", notif.message.size()}},
                    __FILE__, __LINE__, __func__);
            }
            if (mouseUnlocked && s.clicked) {
                const Action action = notif.action;
                const uint64_t elapsedTicks = nowTick() >= notif.startTick
                    ? nowTick() - notif.startTick : 0;
                StructuredLogger::instance().writeEvent(
                    StructuredCategory::Gui, StructuredLevel::Important,
                    "ui.server-notice.activated", action.noticeId,
                    "click selected the displayed server notice action", nowTick(),
                    {{"notice_id", action.noticeId},
                     {"room_code", action.payload},
                     {"action_id", action.id.empty() ? "open" : action.id},
                     {"input_source", "click"},
                     {"displayed", true},
                     {"display_to_activation_ms", elapsedTicks * 1000 / 60}},
                    __FILE__, __LINE__, __func__);
                if (action.type == ActionType::OpenUrl && !action.payload.empty())
                    ShellExecuteA(nullptr, "open", action.payload.c_str(),
                                  nullptr, nullptr, SW_SHOWNORMAL);
                else if (action.type == ActionType::Callback && action.callback)
                    action.callback();
                toRemove.push_back(i);
            }
        } else {
            notif.visibleActionable = false;
        }
    }

    if (!toRemove.empty()) {
        for (auto it = toRemove.rbegin(); it != toRemove.rend(); ++it)
            mNotifications.erase(mNotifications.begin() + (long)*it);
    }
}
