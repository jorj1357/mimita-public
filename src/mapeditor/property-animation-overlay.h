// Authored-vs-animated property separation for map editor PropertyTrack
// evaluation. Serialization temporarily restores the authored map values so a
// save during playback cannot bake a sampled animation value into map.json.
#pragma once

#include <string>

namespace MapEditorPropertyOverlay {

void prepareSerialization();
void finishSerialization();
std::string serializeAuthoredMapJson(bool pretty = true);
void resetOverlay();

}  // namespace MapEditorPropertyOverlay
