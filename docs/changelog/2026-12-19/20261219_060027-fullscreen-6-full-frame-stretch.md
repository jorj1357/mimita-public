# Fullscreen 6 full-frame stretch

- Session ID: work-c98ffa50665c
- Owner: fullscreen-stretch
- Status: runtime verified at 1024x768 to 1920x1080
- Issue: issue-8237d36d84d0

# Decision record

## Change: Shared full-frame presentation policy

- Problem and observed evidence: Run 20261219_052659 applied mode 6 but the game-side renderer accessor reported mode 1920. The resident EXE and game DLL disagreed on private renderer field offsets.
- Options considered
  1. Rebuild the EXE alone. Rejected because it leaves the private layout dependency in place.
  2. Read the applied mode through VideoSettings and compose the whole frame before presentation. Chosen.
- Why this option: World, UI and crosshair share one scene and one final stretch.
- Falsifiable check: Scenario fullscreen_full_frame_v1 must pass with mode 6, scene dimensions and full-frame presentation events.
- Rollback: Revert only the fullscreen policy and presentation changes identified below after checking shared edits.

# Specification alignment

- docs/specs/graphics/graphics-resolution.md, R-FULLFRAME-01 and decision log.

# Implementation

- src/video/video-presentation.h and src/video/video-settings.cpp use the applied video mode and report policy.
- src/engine/engine-tick-render.cpp, src/engine/engine-tick.cpp, src/engine/engine-tick-ui-game-hud.cpp, src/gui/ui-system.cpp, src/debug/debug-visuals-labels.cpp, src/mapeditor/map-editor.cpp and src/render/postfx-commands.cpp use the shared policy.
- src/render/post-fx.cpp retains full-frame composition with effects disabled and reports presentation verdicts.
- devscripts/scenarios/fullscreen_full_frame_v1.json checks the runtime path.

# Evidence

- Approved build build-request-f17c47970da9 published generation 1390.
- Build attempt game-dll-20261219T055440984717Z-e7e5c3 succeeded. Postmortem .dev/build-timings/game-dll-20261219T055440984717Z-e7e5c3.json.
- Runtime 20261219_055804 passed all seven scenario assertions. Persisted report docs/evidence/fullscreen-full-frame-1390.json.
- Physical 4:3 display and human visual acceptance remain unverified.
