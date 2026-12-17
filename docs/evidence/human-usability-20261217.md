# Human usability wave evidence — generation 1371 (2026-12-17)

**Gate 2 status:** NOT ACCEPTED. These are automated/visible runtime proofs; owner acceptance remains separate.

## Build

- Generation: **1371**
- Request: `build-request-009a63a2fa73` (agent `human-usability-wave`)
- Attempt: `game-dll-20261217T222809914158Z-db83a4`
- DLL: `build/game/generation-1371/game-g1371.dll`
- Code hash: `8ee23b280ce0e221ec7ff35ced6e63a5677cc1f845145090c6980acd214fb97a`
- Snapshot source matches current `ui-typography.cpp`, `gui-coord.cpp`, `project-catalog.cpp`, `gui-main.cpp`, `luau-script-host.cpp`, `luau-runtime.cpp`, `host-runtime.cpp`, `structured-log.cpp`, `music-manager-widget.cpp`.

## `human_usability_v1` — PASS 10/10

- Run `20261217_224604`, generation 1371, result `docs/evidence/human_usability_v1-gen1371-result.json`.
- `ui.scale.changed` console 1.0→1.5 persisted to profile `.../profiles/exe-9f73faf05cf7/gui/ui-settings.json`; `ui.scale.viewport_fit` requested 1.5 → effective geometry 1.0 so fixed 1024×768 canvas stays on-screen.
- Independent typography: `ui.typography.loaded`; console `text_scale` 1.0→1.25; role body 20px; Lua `ui.get_typography()` asserted 1.25 then `ui.set_typography({text_scale=1.5, body_size=22})` emitted `ui.typography.changed` source `luau_eval` and role 22px.
- Music popup: `music.popup.preference` enabled=false with `playing=true` (disabling popup did not stop playback), dismiss/restore commands accepted.
- Reset: UI scale 1.0, text scale 1.0, body 16. No `luau.script.failed`, `luau.api.denied`, or `process.crash`.
- Profile files created under `%LOCALAPPDATA%/Mimita/profiles/exe-9f73faf05cf7/` for `video-settings.json`, `audio/music-settings.json`, `gui/typography.json`, `gui/ui-settings.json`; tracked `config/gui/ui-settings.json` stayed 1.0.

## `ui_scale_v1` (updated contract) — PASS 13/13

- Run `20261217_224653`, generation 1371, result `docs/evidence/ui_scale_v1-gen1371-result.json`.
- Console/Lua scale changes live (1.0→1.5→1.25) and viewport-fit emitted; text scale 1.25 live.
- Native Main Menu → Create → Video clicks at effective design coordinates launched video project `video-video`; Lua video editor Refresh click emitted `video_editor.media.recordings.listed` at the scaled/readable layout.
- Video editor open is asynchronous: `video_editor.open.stage` worker timings `read_script` 9.42 ms, `write_runtime_scripts` 18.62 ms, `write_session` 91.56 ms, `prepare_total` 123.33 ms; `video_editor.app.launched` has `async=true`, `prepare_ms=123.54`, correlation `video-video:open:1`. Main-thread Create→Video click no longer waits for that prep; no `process.crash`.
- During the run, Lua tick over-budget events dropped to **1** (max 34 ms) versus repeated 5–13 ms plus 96 ms and 138 ms in the human run. Startup/world-entry hitches remained (2.26 s first frame, 516 ms connect/spawn, 150 ms menu transition, ~100 ms editor first frame); these are separate startup/menu/editor-load budgets, not the former 588 ms Create click stall.

## Offline proofs

- `devscripts/quality/test_human_usability.py`: PASS (19 mutations detected).
- `devscripts/quality/test_ui_scale.py`: PASS (12 mutations detected).
- `devscripts/quality/test_creative_c07.py`: PASS (15/15 mutations).
- `devscripts/quality/test_creative_c09.py`: PASS (12 mutations).
- `luau-api-docs.py --check`: 166 entries valid/current.
- `test_capability_registry.py`: 11 tests OK.
- Changelog validation: PASS.

## Remaining limitations (do not overclaim)

- Crash root cause in GLFW host polling remains open/unverified; symbolic PDB/map generation not yet added.
- Font family support remains limited to bundled default bitmap family with linear filtering; dynamic TTF rasterization is not implemented yet.
- Viewport-fit guard prevents off-screen geometry but does not provide full anchor/flex/wrapping layout semantics or >100% geometry zoom reflow.
- My Creations now aggregates/opens/filters/searches/sorts local projects; remote/shared/other-owner data and duplicate/fork/rename-for-video UI remain open.
- Overlay collision is a safe-area placement helper; no screenshot/occlusion assertion harness yet.
- Unchanged `video_editor_slice_v1` (gen 1371, run `20261217_224812`) executed through step 307 with no denied capabilities/script failures, then final real export failed at frame 58/240 with `creative.render.failed reason_code=temp-write-failed` because raw-frame temp output exhausted available disk (~1.77 GB). This is an environmental disk-capacity failure; no final assertion verdict was produced. Temporary export dirs were cleaned; a full 240-frame export requires more free disk than safely available without removing historical evidence.
