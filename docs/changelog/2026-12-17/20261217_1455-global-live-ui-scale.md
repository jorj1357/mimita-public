// 2026-12-17
# Task

- Task ID: ui-scale-coordinator-global-ui-scale
- Session ID: global-ui-scale
- Owner: ui-scale-coordinator
- Focus: global live adjustable UI scaling 50%-300% across native menus and Lua applications, persistent preference, settings slider live preview, Ctrl+mouse wheel, console and Lua capability exposure
- Summary: Added one persistent `UiScale` owner (0.50-3.00, `config/gui/ui-settings.json`) wired into `GuiCoordinateSystem::update` and the shared `uiDrawText`/`uiMeasureText`/text-height path so design geometry, buttons, padding, layouts and text scale together live with inverse hit-testing preserved. Added Settings -> Extra interface slider, Ctrl+mouse wheel from main and host scroll paths, console `ui_scale`, Lua `mimita.ui.get_scale`/`set_scale` and `ui.get_scale`/`ui.set_scale` eval capabilities, generated registry/docs/stub (164 entries), static + 12-mutation test and visible `ui_scale_v1` runtime scenario. Generation 1362 `ui_scale_v1` run `20261217_201130` PASS 11/11: live console 150% + Lua 125% change events persisted, scaled native Main Menu->Create->Video and Lua editor Refresh hitbox clicks succeeded, reset 100%, zero crashes/denials.
- Status: implementation complete and runtime-proven on generation 1362 (DLL sha256 57fae3f6979f6b73ed091d1453193ff9b633ef5ba75c2186fba5a03810e718f8); human visual acceptance not claimed
- Date, time, timezone: 2026-12-17T14:55:00-05:00, ISO 8601
- Branch: codex/creative-studio
- Base commit: 9bbc00bce (stability follow-up); shared checkout also contains concurrent peer edits
- Final commit: working tree changes (not committed by this session)

# Pre-existing changes

- Shared checkout included unrelated concurrent peer work in GUI files (UI input ownership, avatar preview controls etc.), analytics/video config and other docs/issues. Preserved and not claimed.

# Requested behavior

User: the video editor text is too small; investigate existing global GUI scaling/font-size settings and expose live adjustable UI scaling across all MiMITA, including native menus and Lua applications. Requirements: 50%-300%, immediate without restart, scale text/buttons/padding/layouts consistently, accurate mouse hitboxes, Ctrl+mouse wheel where no conflict, persistent preference, settings slider live preview, console and Lua capability exposure, no recompilation; reuse existing GUI scaling infrastructure and do not hardcode larger fonts specifically for the video editor.

# Changes

| File | Change |
|---|---|
| `src/gui/ui-scale.h`, `src/gui/ui-scale.cpp` | New persistent `UiScale` owner: clamp 0.50-3.00, atomic JSON config `config/gui/ui-settings.json`, `current/set/adjustWheel/status/registerCommands`, `ui.scale.loaded` and `ui.scale.changed` events, console `ui_scale [50-300|0.5-3.0|status|reset]` |
| `src/gui/gui-coord.cpp` | `GuiCoordinateSystem::update` multiplies both design-to-screen axes by live `UiScale::current()`, inverse hit-testing automatically matches |
| `src/gui/ui-system-render.cpp`, `src/gui/ui-system-layout.cpp` | `uiDrawText` and `uiMeasureText` multiply text pixel size/width by live UI scale |
| `src/gui/ui-system-buttons.cpp`, `src/gui/gui-element-render.cpp`, `src/gui/ui-text-input.cpp` | Text-height/padding scaling and button auto-font compensation to avoid double scaling; slider label offset scales |
| `src/gui/menus/settings-menu.cpp` | Settings -> Extra -> Interface slider 50-300% live preview calling `UiScale::set(...persist=true)` and displaying current percentage |
| `src/main-init.cpp`, `src/game/game-input-module.h/.cpp` | Ctrl+Mouse Wheel routes to `UiScale::adjustWheel` in 5% steps from main GLFW scroll callback and host game input scroll event; normal wheel scroll unchanged |
| `src/main-systems.cpp` | Registers `UiScale::registerCommands()` |
| `src/luau/luau-script-host.cpp`, `src/luau/luau-runtime.cpp`, `src/luau/luau-commands.cpp` | Lua `mimita.ui.get_scale`/`set_scale` capabilities; `ui.get_scale`/`ui.set_scale` gated bindings for `luau_eval` with explicit grants |
| `config/luau/capabilities.json`, `config/luau/mimita-api.luau`, `docs/specs/mods/luau-api-reference.md` | Registry entries and generated stub/reference (164 entries) |
| `config/gui/ui-settings.json` | Default persistent preference file (`ui_scale: 1.0`) |
| `docs/specs/gui/guiv2.md` | `R-UI-SCALE-01` contract, events, shortcut and verification contract |
| `docs/evidence/ui-scale-20261217.md` | Implementation and evidence record |
| `devscripts/quality/test_ui_scale.py` | Static + 12-mutation regression contract |
| `devscripts/scenarios/ui_scale_v1.json` | Visible runtime scenario: scale load, console 150% + Lua 125% live, scaled native Main Menu->Create->Video clicks, scaled Lua editor Refresh click, reset 100%, no crashes/denials |

# Decision record

## Change: one global design+text scale owner reused by all native and Lua GUI

- Problem/evidence: at 1024x768 window the video editor text is too small; `GuiCoordinateSystem` only maps 1920x1080 design to framebuffer and `uiDrawText` uses raw pixel scales, with no user UI scale setting or command; settings has no control.
- Options considered: (1) hardcode larger fonts in the video editor — rejected because user explicitly forbade editor-specific fonts and it would not fix native menus/other Lua apps; (2) scale coordinates only but not text — rejected because buttons/padding would grow while labels stayed small and hitboxes/center alignment would drift; (3) add a separate UI scale per menu/app — rejected because duplicate state breaks global Ctrl+wheel/settings/persistence; (4) one persistent `UiScale` owner feeding `GuiCoordinateSystem`, shared text draw/measure and text-height math, with auto-font compensation — chosen.
- Why this option: reuses the existing coordinate/font infrastructure, applies live without restart or recompilation, keeps screen-to-design inverse hit-testing exact for native and Lua UI, persists in one user preference and exposes the same operation to GUI, console and Lua.
- Falsifiable checks: `test_ui_scale.py` 12 mutations detected; `ui_scale_v1` runtime proves live console/Lua scale events, persisted config writes, native Create->Video and Lua Refresh hitbox clicks at 125%, and reset to 100%; C07/C09 create/edit flow remains green.

# Validation

- Offline: `python devscripts/quality/test_ui_scale.py` PASS (12 mutations); `luau-api-docs.py --check` 164 entries valid/current; `test_capability_registry.py` 11 tests OK; `test_creative_c07.py` 15/15; scenario validator OK.
- Build: final generation **1362**, request `build-request-765e9598fe7e`, attempt `game-dll-20261217T200952381014Z-a765dd`, DLL `build/game/generation-1362/game-g1362.dll`, sha256 `57fae3f6979f6b73ed091d1453193ff9b633ef5ba75c2186fba5a03810e718f8`. Earlier gen1360 contained `ui-scale.cpp`/scale events but a stale cached `main-systems.cpp` object omitted console registration (`ui_scale` unknown); forced content rebuild in gen1362 fixed registration. Packet ledger refreshed (89 packets) after source line shifts.
- Runtime: `ui_scale_v1` run **`20261217_201130`** gen 1362 PASS **11/11**: `ui.scale.loaded` 1.0 file; `ui.scale.changed` console 1.0->1.5 persisted true; `ui.scale.changed` source luau_eval 1.5->1.25 persisted true; scaled native Main Menu->Create->Video clicks launched the editor; scaled Lua editor Refresh click emitted `video_editor.media.recordings.listed`; console_reset 1.25->1.0; zero `luau.script.failed`, `luau.api.denied`, `process.crash`. Result `docs/evidence/ui_scale_v1-gen1362-result.json`. Config restored to default 1.0 after proof.
- Spec lint: changes for `R-UI-SCALE-01` pass; unrelated `docs/specs/dev-loop/launch-feedback.md` currently has pre-existing missing-field lint errors (peer work), noted not caused here.

# Human acceptance

- Automated proof only so far; owner should try the live slider, Ctrl+wheel and `ui_scale` command on the visible editor session. No Gate 2 visual/feel acceptance claimed.

# Agent handoff context

- Owner: `ui-scale-coordinator`, issue `issue-896f2a96a6c1`. Config preference `config/gui/ui-settings.json`; contract `R-UI-SCALE-01`. Do not redo static/mutation/runtime proofs once recorded. Next: owner visual confirmation at preferred scale (try 125%-200%) and note layout clipping/responsiveness friction for follow-up.
