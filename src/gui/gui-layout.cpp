// 2026-09-08 10:13 EST
/* purpose
* Loads, saves, and hot-reloads JSON-defined GUI element layouts.
* Supports ordinary layout files and gamemode-specific sections in one metadata file.
* Preserves the last valid layout when a JSON reload fails.
* DOES NOT own gameplay state, gamemode rules, or GUI action behavior.
* DOES NOT detect visual overlap between elements.
* DOES NOT decide which dynamic values are supplied to a rendered element.
*/

#include "gui-layout.h"

#include <cstdio>
#include <filesystem>
#include <fstream>
#include <algorithm>
#include <ctime>

#include <nlohmann/json.hpp>

#include "ui-system.h"
#include "debug/structured-log.h"

using json = nlohmann::json;

UIRect makeRect(float x, float y, float w, float h)
{
    UIRect r;
    r.x = x; r.y = y; r.w = w; r.h = h;
    return r;
}

// ----------------------------------------------------------------
// GuiElement color helper implementations
// ----------------------------------------------------------------
glm::vec4 GuiElement::getTextColorVec() const
{
    if (textColor.size() >= 4)
        return glm::vec4(textColor[0], textColor[1], textColor[2], textColor[3]);
    return glm::vec4(1.0f, 1.0f, 1.0f, 1.0f);
}

glm::vec4 GuiElement::getBackgroundColorVec() const
{
    if (backgroundColor.size() >= 4)
        return glm::vec4(backgroundColor[0], backgroundColor[1], backgroundColor[2], backgroundColor[3]);
    return glm::vec4(0.2f, 0.2f, 0.3f, 1.0f);
}

glm::vec4 GuiElement::getHoverColorVec() const
{
    if (hoverColor.size() >= 4)
        return glm::vec4(hoverColor[0], hoverColor[1], hoverColor[2], hoverColor[3]);
    return glm::vec4(0.0f, 0.0f, 0.0f, 0.0f);
}

glm::vec4 GuiElement::getPressedColorVec() const
{
    if (pressedColor.size() >= 4)
        return glm::vec4(pressedColor[0], pressedColor[1], pressedColor[2], pressedColor[3]);
    return glm::vec4(0.0f, 0.0f, 0.0f, 0.0f);
}

glm::vec4 GuiElement::getOutlineColorVec() const
{
    if (outlineColor.size() >= 4)
        return glm::vec4(outlineColor[0], outlineColor[1], outlineColor[2], outlineColor[3]);
    return glm::vec4(0.0f, 0.0f, 0.0f, 0.0f);
}

void GuiElement::clearColorOverrides()
{
    hoverColor.clear();
    pressedColor.clear();
    outlineColor.clear();
}

// ----------------------------------------------------------------
// File modification time helpers (cross-platform)
// ----------------------------------------------------------------
static int64_t getFileModifiedTime(const std::string& path)
{
    std::error_code ec;
    auto ft = std::filesystem::last_write_time(path, ec);
    if (ec) return 0;
    return std::chrono::duration_cast<std::chrono::nanoseconds>(
        ft.time_since_epoch()).count();
}

// ----------------------------------------------------------------
// GuiLayout
// ----------------------------------------------------------------
bool GuiLayout::load(const std::string& filePath)
{
    return load(filePath, "");
}

bool GuiLayout::load(const std::string& filePath, const std::string& sectionId)
{
    mFilePath = filePath;
    mSectionId = sectionId;

    std::ifstream file(filePath);
    if (!file.is_open()) {
        printf("[GUI LAYOUT] No layout file: %s (using defaults)\n", filePath.c_str());
        mLastModified = getFileModifiedTime(filePath);
        return false;
    }

    try {
        json j;
        j = nlohmann::json::parse(file, nullptr, true, true);
        std::unordered_map<std::string, GuiElement> loadedElements;

        // Helper lambda to parse a single element from JSON
        // Helper to parse a single UiEffect from JSON
        auto parseEffect = [](const json& ef) -> UiEffect {
            UiEffect fx;
            fx.type = ef.value("type", "");
            fx.enabled = ef.value("enabled", true);
            fx.amplitudeX = ef.value("amplitudeX", 4.0f);
            fx.amplitudeY = ef.value("amplitudeY", 2.0f);
            fx.speed = ef.value("speed", 0.8f);
            fx.phase = ef.value("phase", 0.0f);
            fx.scale = ef.value("scale", 1.05f);
            fx.radius = ef.value("radius", 120.0f);
            fx.strength = ef.value("strength", 40.0f);
            fx.returnSpeed = ef.value("returnSpeed", 8.0f);
            fx.maxOffset = ef.value("maxOffset", 100.0f);
            return fx;
        };

        // Use std::function for recursive lambda (children can contain elements)
        std::function<GuiElement(const json&)> parseElement = [&](const json& elem) -> GuiElement {
            GuiElement e;
            e.id = elem.value("id", "");
            e.type = elem.value("type", "button");

            e.x = elem.value("x", 0.0f);
            e.y = elem.value("y", 0.0f);
            e.w = elem.value("width", 0.0f);
            e.h = elem.value("height", 0.0f);
            e.textOffsetX = elem.value("textOffsetX", 8.0f);
            e.textOffsetY = elem.value("textOffsetY", 4.0f);
            e.padding = elem.value("padding", 8.0f);
            e.margin = elem.value("margin", 0.0f);
            e.rotation = elem.value("rotation", 0.0f);
            e.anchorX = elem.value("anchorX", "left");
            e.anchorY = elem.value("anchorY", "top");
            e.layer = elem.value("layer", 0);
            // R-GUI-WINDOW-01: floating-window fields are part of the same
            // live-editable layout data as position/size.
            e.title = elem.value("title", "");
            e.minW = elem.value("minWidth", 160.0f);
            e.minH = elem.value("minHeight", 80.0f);
            e.snapPx = elem.value("snapPixels", 12.0f);
            e.open = elem.value("open", false);
            e.draggable = elem.value("draggable", true);
            e.resizable = elem.value("resizable", true);
            e.layoutDirection = elem.value("layoutDirection", "");
            e.layoutSpacing = elem.value("layoutSpacing", 0.0f);
            e.layoutAlign = elem.value("layoutAlign", "");

            e.visible = elem.value("visible", true);
            e.enabled = elem.value("enabled", true);
            e.opacity = elem.value("opacity", 1.0f);
            e.hoverScale = elem.value("hoverScale", 1.0f);
            e.shape = elem.value("shape", "");
            e.cornerRadius = elem.value("cornerRadius", 0.0f);
            e.borderThickness = elem.value("borderThickness", 0.0f);

            e.text = elem.value("text", "");
            e.goText = elem.value("goText", "");
            e.font = elem.value("font", "");
            e.fontSize = elem.value("fontSize", 0.0f);
            e.animationLifetimeTicks = elem.value("lifetimeTicks", 0.0f);
            e.animationRisePixels = elem.value("risePixels", 0.0f);
            e.maxDistance = elem.value("maxDistance", 0.0f);
            e.fadeStartDistance = elem.value("fadeStartDistance", 0.0f);
            e.fadeEndDistance = elem.value("fadeEndDistance", 0.0f);
            e.fadeTicks = elem.value("fadeTicks", 0);
            e.timeoutTicks = elem.value("timeoutTicks", 0);
            e.blinkTicks = elem.value("blinkTicks", 0);
            e.heartbeatTicks = elem.value("heartbeatTicks", 0);
            e.heightOffset = elem.value("heightOffset", 0.0f);
            e.nameFontSize = elem.value("nameFontSize", 0.0f);
            e.lineHeight = elem.value("lineHeight", 0.0f);
            e.maxWidth = elem.value("maxWidth", 0.0f);
            e.maxItems = elem.value("maxItems", 0);
            e.durationBaseTicks = elem.value("durationBaseTicks", 0);
            e.durationPerCharTicks = elem.value("durationPerCharTicks", 0);
            e.showAboveHead = elem.value("showAboveHead", false);
            e.showInChat = elem.value("showInChat", false);
            e.showSelfAboveHead = elem.value("showSelfAboveHead", false);
            e.showSelfInChat = elem.value("showSelfInChat", false);
            e.textAlign = elem.value("textAlign", "left");
            e.verticalAlign = elem.value("verticalAlign", "top");
            e.paddingX = elem.value("paddingX", 8.0f);
            e.paddingY = elem.value("paddingY", 4.0f);
            e.maxLength = elem.value("maxLength", 200);
            e.selectAllOnFocus = elem.value("selectAllOnFocus", false);
            e.submitOnEnter = elem.value("submitOnEnter", false);
            e.characterFilter = elem.value("characterFilter", "");
            e.placeholder = elem.value("placeholder", "");
            if (elem.contains("placeholderColor") && elem["placeholderColor"].is_array())
                e.placeholderColor = elem["placeholderColor"].get<std::vector<float>>();
            if (elem.contains("textRuns") && elem["textRuns"].is_array()) {
                for (const auto& run : elem["textRuns"]) {
                    UiTextRun tr;
                    tr.start = run.value("start", 0);
                    tr.length = run.value("length", 0);
                    if (run.contains("color") && run["color"].is_array())
                        tr.color = run["color"].get<std::vector<float>>();
                    tr.scale = run.value("scale", 1.0f);
                    tr.bold = run.value("bold", false);
                    tr.italic = run.value("italic", false);
                    e.textRuns.push_back(tr);
                }
            }

            if (elem.contains("textColor") && elem["textColor"].is_array())
                e.textColor = elem["textColor"].get<std::vector<float>>();
            if (elem.contains("backgroundColor") && elem["backgroundColor"].is_array())
                e.backgroundColor = elem["backgroundColor"].get<std::vector<float>>();
            if (elem.contains("hoverColor") && elem["hoverColor"].is_array())
                e.hoverColor = elem["hoverColor"].get<std::vector<float>>();
            if (elem.contains("pressedColor") && elem["pressedColor"].is_array())
                e.pressedColor = elem["pressedColor"].get<std::vector<float>>();
            if (elem.contains("outlineColor") && elem["outlineColor"].is_array())
                e.outlineColor = elem["outlineColor"].get<std::vector<float>>();
            if (elem.contains("disabledColor") && elem["disabledColor"].is_array())
                e.disabledColor = elem["disabledColor"].get<std::vector<float>>();
            if (elem.contains("selectedColor") && elem["selectedColor"].is_array())
                e.selectedColor = elem["selectedColor"].get<std::vector<float>>();

            e.backgroundImage = elem.value("backgroundImage", "");
            e.backgroundVideo = elem.value("backgroundVideo", "");
            e.imageOffsetX = elem.value("imageOffsetX", 0.0f);
            e.imageOffsetY = elem.value("imageOffsetY", 0.0f);
            e.imageScaleX = elem.value("imageScaleX", 1.0f);
            e.imageScaleY = elem.value("imageScaleY", 1.0f);
            e.imageRotation = elem.value("imageRotation", 0.0f);
            if (elem.contains("imageColor") && elem["imageColor"].is_array())
                e.imageColor = elem["imageColor"].get<std::vector<float>>();
            e.imageFitMode = elem.value("imageFitMode", "");

            // Action
            if (elem.contains("action") && elem["action"].is_object()) {
                e.action.type = elem["action"].value("type", "");
                if (elem["action"].contains("params"))
                    e.action.paramsJson = elem["action"]["params"].dump();
            }

            // Data binding
            e.binding = elem.value("binding", "");
            e.bindingFallback = elem.value("bindingFallback", "");
            e.bindingItems = elem.value("bindingItems", "");
            e.visibleWhenBinding = elem.value("visibleWhenBinding", "");
            e.visibleWhenOp = elem.value("visibleWhenOp", "");
            e.visibleWhenValue = elem.value("visibleWhenValue", "");

            e.hoverSound = elem.value("hoverSound", "");
            e.clickSound = elem.value("clickSound", "");

            // Effects
            if (elem.contains("effects") && elem["effects"].is_array()) {
                for (const auto& ef : elem["effects"])
                    e.effects.push_back(parseEffect(ef));
            }

            // Children
            if (elem.contains("children") && elem["children"].is_array()) {
                for (const auto& child : elem["children"])
                    e.children.push_back(parseElement(child));
            }

            // State styles (stored as raw JSON)
            if (elem.contains("states") && elem["states"].is_object())
                e.statesJson = elem["states"].dump();

            return e;
        };

        if (!mSectionId.empty()) {
            if (!j.contains("gamemodes") || !j["gamemodes"].is_object() ||
                !j["gamemodes"].contains(mSectionId) ||
                !j["gamemodes"][mSectionId].is_object()) {
                printf("[GUI LAYOUT ERROR] file=%s missing gamemode section=%s\n",
                       filePath.c_str(), mSectionId.c_str());
                return false;
            }
            j = j["gamemodes"][mSectionId];
        }

        // Support both v2 array format and v3 object format (keyed by ID)
        if (j.contains("elements")) {
            if (j["elements"].is_array()) {
                for (const auto& elem : j["elements"]) {
                    GuiElement e = parseElement(elem);
                    if (!e.id.empty())
                        loadedElements[e.id] = e;
                }
            } else if (j["elements"].is_object()) {
                for (auto it = j["elements"].begin(); it != j["elements"].end(); ++it) {
                    // Skip non-object entries (e.g. comments, strings)
                    if (!it->is_object()) {
                        printf("[GUI LAYOUT WARNING] element \"%s\" is type=%s expected=object — skipping\n",
                               it.key().c_str(), it->type_name());
                        continue;
                    }
                    const std::string& id = it.key();
                    json elem = it.value();
                    // If the element already has an "id" field, use it; otherwise use the key
                    GuiElement e = parseElement(elem);
                    if (e.id.empty()) e.id = id;
                    loadedElements[e.id] = e;
                }
            }
        }

        // Preserve previous layout on failure (only replace on success)
        mElements = std::move(loadedElements);
        mLastModified = getFileModifiedTime(filePath);
        mDirty = false;
        invalidateIdsCache();
        printf("[GUI LAYOUT] Loaded %zu elements from %s\n",
               mElements.size(), filePath.c_str());
        return true;

    } catch (const std::exception& e) {
        printf("[GUI LAYOUT ERROR] file=%s message=%s\n",
               filePath.c_str(), e.what());
        // On failure: keep last-known-good layout, do not clear
        // Only log once per unique error
        static std::string lastError;
        if (lastError != e.what()) {
            lastError = e.what();
            printf("[GUI LAYOUT ERROR] Keeping previous valid layout for %s\n", filePath.c_str());
        }
        return false;
    }
}

bool GuiLayout::save(const std::string& filePath) const
{
    json j;
    j["format"] = "mimita-gui-layout";
    j["version"] = 3;

    json elementsJson = json::object();
    // Sort elements by ID for stable output
    std::vector<std::string> ids;
    for (const auto& pair : mElements)
        ids.push_back(pair.first);
    std::sort(ids.begin(), ids.end());

    for (const std::string& id : ids) {
        const GuiElement& e = mElements.at(id);
        json obj;
        if (e.type != "button") obj["type"] = e.type;

        // Layout
        obj["x"] = e.x;
        obj["y"] = e.y;
        obj["width"] = e.w;
        obj["height"] = e.h;
        if (e.textOffsetX != 8.0f) obj["textOffsetX"] = e.textOffsetX;
        if (e.textOffsetY != 4.0f) obj["textOffsetY"] = e.textOffsetY;
        if (e.padding != 8.0f) obj["padding"] = e.padding;
        if (e.margin != 0.0f) obj["margin"] = e.margin;
        if (e.rotation != 0.0f) obj["rotation"] = e.rotation;
        if (e.anchorX != "left") obj["anchorX"] = e.anchorX;
        if (e.anchorY != "top") obj["anchorY"] = e.anchorY;
        if (e.layer != 0) obj["layer"] = e.layer;
        if (e.type == "window") {
            if (!e.title.empty()) obj["title"] = e.title;
            obj["minWidth"] = e.minW;
            obj["minHeight"] = e.minH;
            if (e.snapPx != 12.0f) obj["snapPixels"] = e.snapPx;
            if (!e.draggable) obj["draggable"] = false;
            if (!e.resizable) obj["resizable"] = false;
        }

        // Appearance
        if (!e.visible) obj["visible"] = false;
        if (!e.enabled) obj["enabled"] = false;
        if (e.opacity != 1.0f) obj["opacity"] = e.opacity;
        if (e.hoverScale != 1.0f) obj["hoverScale"] = e.hoverScale;

        // Text
        if (!e.text.empty()) obj["text"] = e.text;
        if (!e.goText.empty()) obj["goText"] = e.goText;
        if (!e.font.empty()) obj["font"] = e.font;
        if (e.fontSize != 0.0f) obj["fontSize"] = e.fontSize;
        if (e.animationLifetimeTicks != 0.0f) obj["lifetimeTicks"] = e.animationLifetimeTicks;
        if (e.animationRisePixels != 0.0f) obj["risePixels"] = e.animationRisePixels;
        if (e.maxDistance != 0.0f) obj["maxDistance"] = e.maxDistance;
        if (e.fadeStartDistance != 0.0f) obj["fadeStartDistance"] = e.fadeStartDistance;
        if (e.fadeEndDistance != 0.0f) obj["fadeEndDistance"] = e.fadeEndDistance;
        if (e.fadeTicks != 0) obj["fadeTicks"] = e.fadeTicks;
        if (e.timeoutTicks != 0) obj["timeoutTicks"] = e.timeoutTicks;
        if (e.blinkTicks != 0) obj["blinkTicks"] = e.blinkTicks;
        if (e.heartbeatTicks != 0) obj["heartbeatTicks"] = e.heartbeatTicks;
        if (e.heightOffset != 0.0f) obj["heightOffset"] = e.heightOffset;
        if (e.nameFontSize != 0.0f) obj["nameFontSize"] = e.nameFontSize;
        if (e.lineHeight != 0.0f) obj["lineHeight"] = e.lineHeight;
        if (e.maxWidth != 0.0f) obj["maxWidth"] = e.maxWidth;
        if (e.maxItems != 0) obj["maxItems"] = e.maxItems;
        if (e.durationBaseTicks != 0) obj["durationBaseTicks"] = e.durationBaseTicks;
        if (e.durationPerCharTicks != 0) obj["durationPerCharTicks"] = e.durationPerCharTicks;
        if (e.showAboveHead) obj["showAboveHead"] = e.showAboveHead;
        if (e.showInChat) obj["showInChat"] = e.showInChat;
        if (e.showSelfAboveHead) obj["showSelfAboveHead"] = e.showSelfAboveHead;
        if (e.showSelfInChat) obj["showSelfInChat"] = e.showSelfInChat;
        if (e.textAlign != "left") obj["textAlign"] = e.textAlign;

        // Colors
        obj["textColor"] = e.textColor;
        obj["backgroundColor"] = e.backgroundColor;
        if (!e.hoverColor.empty()) obj["hoverColor"] = e.hoverColor;
        if (!e.pressedColor.empty()) obj["pressedColor"] = e.pressedColor;
        if (!e.outlineColor.empty()) obj["outlineColor"] = e.outlineColor;

        // Media
        if (!e.backgroundImage.empty()) obj["backgroundImage"] = e.backgroundImage;
        if (!e.backgroundVideo.empty()) obj["backgroundVideo"] = e.backgroundVideo;

        // Sound
        if (!e.hoverSound.empty()) obj["hoverSound"] = e.hoverSound;
        if (!e.clickSound.empty()) obj["clickSound"] = e.clickSound;

        elementsJson[id] = obj;
    }
    j["elements"] = elementsJson;

    std::error_code ec;
    const std::filesystem::path outputPath(filePath);
    if (outputPath.has_parent_path())
        std::filesystem::create_directories(outputPath.parent_path(), ec);

    std::ofstream file(filePath);
    if (!file.is_open()) {
        printf("[GUI LAYOUT] Failed to write %s\n", filePath.c_str());
        return false;
    }
    file << j.dump(2);
    file.close();
    mLastModified = getFileModifiedTime(filePath);
    mDirty = false;
    printf("[GUI LAYOUT] Saved %d elements to %s\n", (int)mElements.size(), filePath.c_str());
    return true;
}

UIRect GuiLayout::getRect(const std::string& id, const UIRect& fallback) const
{
    auto it = mElements.find(id);
    if (it == mElements.end())
        return fallback;
    return makeRect(it->second.x, it->second.y, it->second.w, it->second.h);
}

UIRect GuiLayout::getRectDesign(const std::string& id, const UIRect& fallback) const
{
    auto it = mElements.find(id);
    if (it == mElements.end())
        return fallback;
    return makeRect(it->second.x, it->second.y, it->second.w, it->second.h);
}

UIRect GuiLayout::getRectCentered(const std::string& id, const UIRect& fallback,
                                   float cx, float cy) const
{
    auto it = mElements.find(id);
    if (it == mElements.end())
        return fallback;
    // Stored x,y are offsets from center (cx, cy)
    return makeRect(cx + it->second.x, cy + it->second.y,
                    it->second.w, it->second.h);
}

const GuiElement* GuiLayout::get(const std::string& id) const
{
    auto it = mElements.find(id);
    return it == mElements.end() ? nullptr : &it->second;
}

void GuiLayout::set(const std::string& id, float x, float y, float w, float h)
{
    mElements[id].id = id;
    mElements[id].x = x;
    mElements[id].y = y;
    mElements[id].w = w;
    mElements[id].h = h;
    mDirty = true;
    invalidateIdsCache();
}

void GuiLayout::set(const std::string& id, float x, float y, float w, float h, float tx, float ty)
{
    mElements[id].id = id;
    mElements[id].x = x;
    mElements[id].y = y;
    mElements[id].w = w;
    mElements[id].h = h;
    mElements[id].textOffsetX = tx;
    mElements[id].textOffsetY = ty;
    mDirty = true;
    invalidateIdsCache();
}

void GuiLayout::setElement(const GuiElement& element)
{
    if (element.id.empty()) return;
    mElements[element.id] = element;
    mDirty = true;
    invalidateIdsCache();
}

void GuiLayout::clear()
{
    mElements.clear();
    mDirty = true;
    invalidateIdsCache();
}

bool GuiLayout::checkFileChanged() const
{
    if (mFilePath.empty()) return false;
    int64_t current = getFileModifiedTime(mFilePath);
    return current != mLastModified && current != 0;
}

const std::vector<std::string>& GuiLayout::elementIds() const
{
    if (mIdsCacheDirty) {
        mCachedIds.clear();
        mCachedIds.reserve(mElements.size());
        for (const auto& pair : mElements)
            mCachedIds.push_back(pair.first);
        // The element store is an unordered_map. Drawing in hash order lets a
        // full-screen background panel cover a text input or button. Keep
        // explicit layers authoritative, then draw backgrounds before content
        // and inputs last. The id is a stable final tie-breaker.
        auto drawPriority = [](const std::string& type) {
            if (type == "panel") return 0;
            if (type == "container") return 1;
            if (type == "text" || type == "label") return 2;
            if (type == "button") return 3;
            if (type == "text_input" || type == "number_input" ||
                type == "password_input") return 4;
            return 5;
        };
        std::sort(mCachedIds.begin(), mCachedIds.end(),
                  [this, &drawPriority](const std::string& a,
                                        const std::string& b) {
                      const GuiElement& ea = mElements.at(a);
                      const GuiElement& eb = mElements.at(b);
                      if (ea.layer != eb.layer) return ea.layer < eb.layer;
                      const int pa = drawPriority(ea.type);
                      const int pb = drawPriority(eb.type);
                      if (pa != pb) return pa < pb;
                      return a < b;
                  });
        mIdsCacheDirty = false;
    }
    return mCachedIds;
}

// ----------------------------------------------------------------
// GuiLayoutManager
// ----------------------------------------------------------------
GuiLayoutManager& GuiLayoutManager::instance()
{
    static GuiLayoutManager manager;
    return manager;
}

GuiLayout& GuiLayoutManager::getLayout(const std::string& filePath)
{
    auto it = mLayouts.find(filePath);
    if (it == mLayouts.end()) {
        GuiLayout layout;
        layout.load(filePath);
        mLayouts[filePath] = std::move(layout);
        it = mLayouts.find(filePath);
    }
    return it->second;
}

GuiLayout& GuiLayoutManager::getGamemodeLayout(const std::string& gamemodeId)
{
    std::string sectionId = gamemodeId;
    if (sectionId == "team_deathmatch") sectionId = "tdm";
    else if (sectionId == "free_for_all") sectionId = "ffa";
    else if (sectionId == "bomb_tag") sectionId = "bombtag";

    // Some presentation paths ask for the layout before a mode is known.
    // Keep that empty request out of the journal; the real mode logs on use.
    if (sectionId.empty())
        return mGamemodeLayouts[sectionId];

    auto it = mGamemodeLayouts.find(sectionId);
    if (it == mGamemodeLayouts.end()) {
        GuiLayout layout;
        const bool loaded = layout.load("config/gui/gamemode-meta-gui.json", sectionId);
        nlohmann::json elementIds = nlohmann::json::array();
        for (const std::string& id : layout.elementIds())
            elementIds.push_back(id);
        StructuredLogger::instance().writeEvent(
            StructuredCategory::Gui, loaded ? StructuredLevel::Important
                                            : StructuredLevel::Errors,
            "hud.layout.loaded", sectionId,
            loaded ? "gamemode HUD layout section loaded"
                   : "gamemode HUD layout section missing or failed to load",
            0,
            {{"mode", gamemodeId},
             {"section", sectionId},
             {"loaded", loaded},
             {"element_count", layout.elementIds().size()},
             {"element_ids", elementIds}});
        mGamemodeLayouts[sectionId] = std::move(layout);
        it = mGamemodeLayouts.find(sectionId);
    }
    return it->second;
}

void GuiLayoutManager::pollReload()
{
    // Throttle polling to ~2x/sec to avoid excessive stat calls
    std::time_t now = std::time(nullptr);
    if (now - mLastPollTime < 1) return;
    mLastPollTime = now;

    for (auto& pair : mLayouts) {
        if (pair.second.checkFileChanged()) {
            bool ok = pair.second.load(pair.first);
            if (!ok)
            {
                // On failure: track the failed content hash so we don't retry
                // until the actual file content changes again
                static std::unordered_map<std::string, int64_t> failedModTimes;
                int64_t mod = getFileModifiedTime(pair.first);
                auto fit = failedModTimes.find(pair.first);
                if (fit == failedModTimes.end() || fit->second != mod) {
                    failedModTimes[pair.first] = mod;
                    printf("[GUI LAYOUT ERROR] file=%s load=FAILED keeping previous layout\n",
                           pair.first.c_str());
                }
            }
        }
    }

    for (auto& pair : mGamemodeLayouts) {
        if (pair.second.checkFileChanged()) {
            const std::string modeId = pair.first;
            bool ok = pair.second.load("config/gui/gamemode-meta-gui.json", modeId);
            if (!ok)
                printf("[GUI LAYOUT ERROR] file=config/gui/gamemode-meta-gui.json section=%s load=FAILED keeping previous layout\n",
                       modeId.c_str());
        }
    }
}

void GuiLayoutManager::saveAll()
{
    int saved = 0;
    for (auto& pair : mLayouts) {
        if (pair.second.isDirty() || !pair.second.elementIds().empty()) {
            pair.second.save(pair.first);
            saved++;
        }
    }
    printf("[GUI LAYOUT] Saved %d layout(s)\n", saved);
}

bool GuiLayoutManager::saveLayout(const std::string& filePath)
{
    auto it = mLayouts.find(filePath);
    if (it == mLayouts.end()) {
        printf("[GUI LAYOUT] No layout loaded for %s\n", filePath.c_str());
        return false;
    }
    return it->second.save(filePath);
}

bool GuiLayoutManager::reloadLayout(const std::string& filePath)
{
    auto it = mLayouts.find(filePath);
    if (it == mLayouts.end()) {
        printf("[GUI LAYOUT] No layout loaded for %s\n", filePath.c_str());
        return false;
    }
    printf("[GUI LAYOUT] Reloading %s\n", filePath.c_str());
    return it->second.load(filePath);
}

void GuiLayoutManager::resetLayout(const std::string& filePath)
{
    auto it = mLayouts.find(filePath);
    if (it == mLayouts.end()) return;
    it->second.clear();

    // Delete the saved file so next launch uses defaults
    std::error_code ec;
    std::filesystem::remove(filePath, ec);
    printf("[GUI LAYOUT] Reset %s (file deleted, will use defaults)\n", filePath.c_str());
}

void GuiLayoutManager::resetAll()
{
    for (auto& pair : mLayouts) {
        pair.second.clear();
        std::error_code ec;
        std::filesystem::remove(pair.first, ec);
    }
    printf("[GUI LAYOUT] Reset all layouts\n");
}

bool GuiLayoutManager::hasUnsaved() const
{
    for (const auto& pair : mLayouts) {
        if (pair.second.isDirty()) return true;
    }
    return false;
}

std::vector<std::string> GuiLayoutManager::unsavedLayouts() const
{
    std::vector<std::string> result;
    for (const auto& pair : mLayouts) {
        if (pair.second.isDirty())
            result.push_back(pair.first);
    }
    return result;
}
