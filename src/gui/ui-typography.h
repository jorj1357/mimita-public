#pragma once

#include <nlohmann/json_fwd.hpp>
#include <string>

namespace UiTypography {

struct RoleSizes {
    float body = 16.0f;
    float label = 16.0f;
    float button = 16.0f;
    float heading = 24.0f;
    float small = 14.0f;
};

// Loads tracked config/gui/typography.json plus optional profile override
// (gui/typography.json). Never throws; invalid JSON retains last-known-good.
void init();
void pollReload();
nlohmann::json status();

// Multiplier applied on top of legacy/Atlas scales and UiScale. Text scale is
// independent from interface geometry scale.
float textScale();
float dpiScale();
void setDpiScale(float scale);
float minimumReadableSize();
std::string fontFamily();

// Resolve a legacy fractional atlas scale (e.g. 0.14, 0.34) using the same
// path for draw and measure. Applies interface scale, text_scale, DPI and the
// minimum readable line-box clamp.
float resolveLegacyScale(float legacyScale, float interfaceScale,
                         float lineHeightPx);
// Resolve a semantic role (body/label/button/heading/small) to an atlas scale.
float resolveRoleScale(const std::string& role, float interfaceScale,
                       float lineHeightPx);
float rolePixelSize(const std::string& role);

bool setTextScale(float value, const char* source, bool persist = true);
bool setRoleSize(const std::string& role, float pixels, const char* source,
                 bool persist = true);
bool setFontFamily(const std::string& family, const char* source,
                   bool persist = true);
bool reloadNow(const char* source);

void registerCommands();

}  // namespace UiTypography
