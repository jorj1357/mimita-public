// Bridge from persistent map-authored GUI objects to Luau object callbacks.
#pragma once

#include <string>

namespace LuauScriptHost {
void notifyAuthoredGuiButtonClicked(const std::string& objectId);
void notifyAuthoredGuiObjectEvent(const std::string& objectId,
                                  const std::string& event);
}
