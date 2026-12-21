# Editor scrolling and environment authoring

- Session `editor-scroll`
- Status source changes made, runtime verification pending
- Issues `issue-b7a20b157571`, `issue-434565e7bf99`, `issue-09b0becec846`, `issue-736d1583273a`

# Decision record

- Problem and evidence. The user reports stationary text while controls scroll, overlapping property text, a black sky and missing rain. The attached property panel shows overlapping labels and inputs.
- Alternatives. A separate wheel handler for each panel was rejected because multiple panels could consume the same input. GUI-only environment settings were rejected because command tests could not exercise them.
- Chosen option. Route the wheel through the existing input ownership system, align panel drawing coordinates, and use the existing environment command owner for GUI controls.
- Why this option: Shared ownership makes the command and GUI paths observable and keeps scroll routing consistent.
- Falsifiable check: The editor scenario must report the hovered scroll offset, authored sky scale and 210 submitted rain streaks at intensity 0.5. Live review must show aligned text and controls and a visible sky and rain.
- Specifications `docs/specs/gui/guiv2.md` and `docs/specs/visuals/map-environment-authoring.md`.

# Changes

| Path | Change |
| --- | --- |
| `src/gui/ui-input-ownership.cpp` | Scroll ownership |
| `src/gui/ui-system-buttons.cpp` | Scroll input and drawing |
| `src/mapeditor/map-editor.cpp` | Panel layout and environment controls |
| `src/mapeditor/map-editor-commands.cpp` | Environment reporting |
| `src/render/skybox.cpp` | Cubemap loading |
| `src/gamemode/map-config.cpp` | Environment persistence |
| `src/effects/rain-system.cpp` | Rain settings |
| `src/main-systems.cpp` | Agent wheel input |
| `devscripts/scenarios/editor_environment_scroll_v1.json` | Runtime scenario |

- `src/gui/ui-input-ownership.*`, `src/gui/ui-system-buttons.cpp`, `src/gui/ui-system.h`, `src/game/game-input-module.cpp` and `src/mapeditor/map-editor.cpp` route wheel input to hovered scroll areas, highlight scrollbars and align panel content.
- `src/render/skybox.*`, `shaders/skybox.*`, `src/render/environment-runtime.*`, `src/gamemode/map-config.*`, `src/effects/rain-system.*` and `src/engine/engine-tick-render.cpp` add sky texture validation, UV controls and rain settings.
- `src/mapeditor/map-editor-commands.cpp` reports effective values. `src/main-systems.cpp` routes agent wheel input through the game input handler.
- `devscripts/scenarios/editor_environment_scroll_v1.json` defines the runtime assertions.

# Verification and remaining work

- Scenario JSON parses and scoped diff whitespace validation passed.
- Shared build request `build-request-0e75c6d12566` was approved and queued. The dev-loop control path did not respond and its watcher deferred restart while a human client was active. No new generation or runtime proof was obtained. The scenario has not run.
- The exact cause of the reported black sky remains unproven. Visual review and complete button coverage remain open.
- Project-relative custom image selection, per-face UV overrides, and the operating system .mproj Explorer integration remain planned under the environment and world project specifications.
