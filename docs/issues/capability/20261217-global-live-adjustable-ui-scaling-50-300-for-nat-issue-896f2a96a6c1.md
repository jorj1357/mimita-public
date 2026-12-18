# issue-896f2a96a6c1: Global live adjustable UI scaling 50-300% for native menus and Lua applications

## Human report (verbatim, immutable)

> The video editor text is too small. Investigate existing global GUI scaling and font-size settings. Expose live, adjustable UI scaling across all of MiMITA, including native menus and Lua applications.


## Attempt

### 2026-12-17T19:46:57.792Z — ui-scale-coordinator

Source: build (build-request-f3645d00f9e5:requested)
Hypothesis: Global live UI scaling 50-300% across native menus and Lua apps with persistence, Ctrl+wheel, settings slider, console and Lua capabilities
Result: unknown
Files: src/gui/ui-scale.cpp, src/gui/ui-scale.h, src/gui/gui-coord.cpp, src/gui/ui-system-render.cpp, src/gui/ui-system-layout.cpp, src/gui/ui-system-buttons.cpp, src/gui/gui-element-render.cpp, src/gui/ui-text-input.cpp, src/gui/menus/settings-menu.cpp, src/main-init.cpp, src/main-systems.cpp, src/game/game-input-module.h, src/game/game-input-module.cpp, src/luau/luau-script-host.cpp, src/luau/luau-runtime.cpp, src/luau/luau-commands.cpp, config/luau/capabilities.json, config/gui/ui-settings.json
Build: build-request-f3645d00f9e5 generation=0
Run: 
Next: wait for build approval and publish

## Attempt

### 2026-12-17T19:57:05.746Z — ui-scale-coordinator

Source: build (build-request-fa216602cb7f:requested)
Hypothesis: Retry global live UI scale build after refreshing stale packet ledger preflight
Result: unknown
Files: src/gui/ui-scale.cpp, src/gui/ui-scale.h, src/gui/gui-coord.cpp, src/gui/ui-system-render.cpp, src/gui/ui-system-layout.cpp, src/gui/ui-system-buttons.cpp, src/gui/gui-element-render.cpp, src/gui/ui-text-input.cpp, src/gui/menus/settings-menu.cpp, src/main-init.cpp, src/main-systems.cpp, src/game/game-input-module.h, src/game/game-input-module.cpp, src/luau/luau-script-host.cpp, src/luau/luau-runtime.cpp, src/luau/luau-commands.cpp, config/luau/capabilities.json, config/gui/ui-settings.json, config/hot-reload/packet-ledger.json
Build: build-request-fa216602cb7f generation=0
Run: 
Next: wait for build approval and publish

## Attempt

### 2026-12-17T20:08:48.891Z — ui-scale-coordinator

Source: build (build-request-765e9598fe7e:requested)
Hypothesis: Force rebuild of main-systems.cpp so global ui_scale command is present; includes UI scale feature
Result: unknown
Files: src/main-systems.cpp
Build: build-request-765e9598fe7e generation=0
Run: 
Next: wait for build approval and publish

## Agent suggestion

### 2026-12-17T20:12:47.657Z — ui-scale-coordinator

IMPLEMENTED + RUNTIME PROVEN (2026-12-17, ui-scale-coordinator). Global live UI scale 50-300% implemented via one persistent UiScale owner (config/gui/ui-settings.json, atomic save, ui.scale.loaded/changed events) wired into GuiCoordinateSystem design->screen axes and shared uiDrawText/uiMeasureText/text-height calculations (button auto-font compensated; slider label/text-input padding scaled). Settings -> Extra -> Interface slider live-preview 50-300%; Ctrl+Mouse Wheel 5% steps from main GLFW and host scroll paths (normal scrolling unchanged without Ctrl); console ui_scale [50-300|0.5-3.0|status|reset]; Lua mimita.ui.get_scale/set_scale (client+editor capabilities) and ui.get_scale/ui.set_scale gated luau_eval bindings; registry/docs/stub regenerated 164 entries. Gen1362 (DLL sha256 57fae3f6979f6b73ed091d1453193ff9b633ef5ba75c2186fba5a03810e718f8) ui_scale_v1 run 20261217_201130 PASS 11/11: loaded 1.0, console 1.5 persisted, luau_eval 1.25 persisted, native Main Menu->Create->Video clicks at 125%-scaled coords launched editor, scaled Lua editor Refresh click emitted media.recordings.listed, reset 1.0, zero crashes/denials/script failures. Test devscripts/quality/test_ui_scale.py PASS 12 mutations. Evidence docs/evidence/ui-scale-20261217.md + docs/evidence/ui_scale_v1-gen1362-result.json; contract R-UI-SCALE-01 docs/specs/gui/guiv2.md. Note: gen1360 contained ui-scale but stale cached main-systems object omitted command registration; gen1362 forced rebuild fixed it. Fixed 1920x1080 layouts can extend offscreen at high zoom (Ctrl+wheel/console reduce); owner visual confirmation next.

## Agent suggestion

### 2026-12-17T22:07:50.845Z — human-usability-wave

2026-12-17 human usability wave: UI scale alone does not solve readability. Added UiTypography (independent text_scale, role sizes body/label/button/heading/small defaults 16/16/16/24/14, minimum readable 14px, DPI factor, live JSON config/gui/typography.json with last-good, console ui_typography, Lua ui.get_typography/set_typography, settings controls, linear font filtering). Geometry clamps to viewport-fit on 1024x768 so fixed canvases stay on-screen; ui_scale_v1 updated to effective coords + typography assertion. Full responsive layout engine remains open (issue-93bcd7ab37b4/issue-5ed6d01cc2c8).

## Attempt

### 2026-12-17T22:15:08.739Z — human-usability-wave

Source: build (build-request-009a63a2fa73:requested)
Hypothesis: Human usability wave: nonblocking rollback/journal, profile settings, catalog/My Creations, async video open, typography, viewport fit, overlay prefs
Result: unknown
Files: src/gui/ui-typography.cpp, src/gui/gui-coord.cpp, src/project/project-catalog.cpp, src/gui/ui-scale.cpp, src/host/host-runtime.cpp, src/luau/luau-script-host.cpp, src/gui/gui-main.cpp
Build: build-request-009a63a2fa73 generation=0
Run: 
Next: wait for build approval and publish

## Attempt

### 2026-12-17T23:34:53.730Z — human-usability-wave

Source: build (build-request-423b85059cb8:requested)
Hypothesis: Human usability wave 2: export temp safety/dynamic fonts/GLFW guard/maps/browser ops
Result: unknown
Files: src/creative/creative-video.cpp, src/renderer/renderer.cpp, src/gui/font-stuff/font-loader.cpp, src/gui/gui-main.cpp, src/gui/ui-typography.cpp, src/project/project-catalog-commands.cpp
Build: build-request-423b85059cb8 generation=0
Run: 
Next: wait for build approval and publish

## Attempt

### 2026-12-17T23:52:56.643Z — human-usability-wave

Source: build (build-request-674aaaeb90c0:requested)
Hypothesis: Wave 2 incremental: typography metrics, shared layout primitives, Lua anchors/wrap
Result: unknown
Files: src/gui/ui-typography.cpp, src/gui/ui-layout-primitives.cpp, src/luau/luau-app-ui.cpp, src/luau/luau-app-ui.h, src/luau/luau-script-host.cpp
Build: build-request-674aaaeb90c0 generation=0
Run: 
Next: wait for build approval and publish

## Attempt

### 2026-12-17T23:59:29.447Z — human-usability-wave

Source: build (build-request-f0e5bceb0166:requested)
Hypothesis: Force main-systems rebuild for project_catalog registration
Result: unknown
Files: src/main-systems.cpp
Build: build-request-f0e5bceb0166 generation=0
Run: 
Next: wait for build approval and publish

## Attempt

### 2026-12-18T00:06:16.441Z — human-usability-wave

Source: build (build-request-75e52cdc44a2:requested)
Hypothesis: Fix project_catalog command registration ordering
Result: unknown
Files: src/main-systems.cpp, src/project/project-catalog-commands.cpp
Build: build-request-75e52cdc44a2 generation=0
Run: 
Next: wait for build approval and publish

## Attempt

### 2026-12-18T00:12:54.632Z — human-usability-wave

Source: build (build-request-4d03db2fe1a1:requested)
Hypothesis: Fix world project list ENOENT retry for catalog
Result: unknown
Files: src/worldproject/world-project-store.cpp
Build: build-request-4d03db2fe1a1 generation=0
Run: 
Next: wait for build approval and publish

## Attempt

### 2026-12-18T00:14:42.348Z — human-usability-wave

Source: build (build-request-d9ae84f4da99:requested)
Hypothesis: Fix world-project-store list iterator compile and rebuild catalog
Result: unknown
Files: src/worldproject/world-project-store.cpp
Build: build-request-d9ae84f4da99 generation=0
Run: 
Next: wait for build approval and publish

## Attempt

### 2026-12-18T00:22:47.868Z — human-usability-wave

Source: build (build-request-bb624b544faa:requested)
Hypothesis: Final wave fixes: UI scale precision + My Creations layout
Result: unknown
Files: src/gui/ui-scale.cpp, src/gui/gui-main.cpp, config/gui/my-creations-menu.json
Build: build-request-bb624b544faa generation=0
Run: 
Next: wait for build approval and publish

## Attempt

### 2026-12-18T00:25:36.300Z — human-usability-wave

Source: build (build-request-6ee87fd63e54:requested)
Hypothesis: Fix ui-scale jsonScale compile, rebuild
Result: unknown
Files: src/gui/ui-scale.cpp, src/gui/gui-main.cpp
Build: build-request-6ee87fd63e54 generation=0
Run: 
Next: wait for build approval and publish

## Attempt

### 2026-12-18T00:36:06.182Z — human-usability-wave

Source: build (build-request-bae7a73edb4f:requested)
Hypothesis: Fix My Creations screenshot overlap and row overflow
Result: unknown
Files: src/gui/gui-main.cpp, config/gui/my-creations-menu.json
Build: build-request-bae7a73edb4f generation=0
Run: 
Next: wait for build approval and publish

## Wave 2 verification update — 2026-12-17T19:45:00-05:00

Agent: `human-usability-wave`. Gen1381 final fixes: UI scale JSON values serialized rounded to two decimals; My Creations rename row stacked and rows shortened to remove overlaps (gen1380 screenshot regression retained; gen1381 inspected). `human_usability_v1` 10/10, `ui_scale_v1` 13/13, v2 13/13 on gen1381.

## Map editor Phase A / first slice update — 2026-12-18T04:30:00-05:00

Agent: `human-usability-wave`. Phase A Map Editor ledger updated with owner-approved Shift snap inversion and Alt+click child selection. My Creations/human-usability evidence remains distinct from map-editor runtime/visual evidence.
