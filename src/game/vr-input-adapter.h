// In-game VR input/UI adapter: reads the resident XR frame snapshot, maps raw
// controls to shared VR binding tokens, drives the shared UI pointer/text
// owners, and applies head look once to the gameplay camera.
#pragma once

namespace mimita::game {

// Called once per game frame before simulation/render. Safe when VR is absent.
void updateVrInputFrame();

// Called from the terminal UI pass while VR is running and the console is open.
void renderVrOnScreenKeyboard();

}  // namespace mimita::game
