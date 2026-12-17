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
