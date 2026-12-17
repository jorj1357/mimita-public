# Human usability implementation wave — durable progress

**Agent:** `human-usability-wave`  
**Branch/base:** `codex/creative-studio` @ `ec586222a` (plus preserved concurrent peer edits)  
**Latest commit:** see `git log -1` for the wave commit (`Implement human usability reliability and typography wave`).  
**Gate 2:** NOT ACCEPTED

## Current status summary (end of this wave)

Completed and runtime-proven on generation 1371: viewport-fit + independent typography live console/Lua persistence/role sizes, popup preference independent of playback, profile-scoped atomic settings files created, async video open with correlated worker timings, updated `ui_scale_v1` PASS 13/13, `human_usability_v1` PASS 10/10, all offline static/mutation tests passing. C07 reached step 307 but final export failed only on disk temp write.

## Recovery instructions

1. Read `docs/investigations/2026-12-17-human-playtesting-regression.md` for evidence and root causes.
2. Check `git status --short` and `git diff --stat` — this is a shared checkout; preserve unrelated peer edits (audio, music widget, gui-window, main-menu, avatar preview, luau-app-ui/host, gizmo scenarios/docs, etc.).
3. Check build queue with `python devscripts/agent-coord.py --json build list`; never start a second build while one is active. Disk was tight (~2.3 GB free); `.dev/hotswap-rollback` old copies were pruned.
4. Continue with the first incomplete item below; update this file after each verified phase.

## Completed

- Phase 0: Investigation document written (`2026-12-17-human-playtesting-regression.md`), capability ledger updated with `human_playtesting_2026_12_17`, recovery addendum appended, 11 dependency-linked issues created and existing issues identified for updates.
- P0 hot reload: replaced synchronous ~325 MB rollback `copy_file` with O(1) hard link in `src/host/host-runtime.cpp`; fallback reloads immutable original generation path if link fails.
- P0 journal ownership: client journals acquire an exclusive `.writer.lock`; a second live client redirects to `events-pid<PID>.jsonl` instead of interleaving.
- P0 settings profiles: added `src/config/runtime-paths.{h,cpp}` with stable profile id (explicit `MIMITA_PROFILE` or executable-path hash), profile dir under `%LOCALAPPDATA%/Mimita/profiles/<id>`, atomic replace, read-with-legacy-fallback. Wired UI scale, video settings, player settings, music settings.
- P0 storage: CreativeKernel default root now uses CWD-independent resolver (dev checkout repo root, installed AppData); WorldProject list TOCTOU hardened; new `src/project/project-catalog.*` aggregates C01 creative, WorldProjects and legacy video stores, dedupes C01/legacy ids, filters automated probe patterns, creates missing roots; My Creations reads catalog, opens video and map/game projects, shows type/owner/scope/sync/updated and missing detail.
- P0 responsiveness: video-editor session preparation (script read/hash, runtime script write, session write, recording list) moved to a detached worker with correlated `video_editor.open.stage` timings and `video_editor.open.failed`; session file written atomically; main-thread `editorTick` applies prepared session; `videoEditorActive` reports pending open so GUI keeps ticking.
- P1 typography: new `src/gui/ui-typography.{h,cpp}` + `config/gui/typography.json`: independent `text_scale` (0.5–3.0), role sizes body/label/button/heading/small (defaults 16/16/16/24/14), minimum readable 14, DPI factor from GLFW content scale, live poll/reload with last-known-good rejection event, profile persistence, console `ui_typography`, Lua `mimita.ui.get_typography`/`set_typography` (registry updated to 166 entries), `luau_eval` grants, settings sliders/font toggle. Shared text draw/measure/text-height paths resolve through one function; font atlas filtering changed nearest→linear. Video-editor `font_size` constants migrated to semantic `font_role` tokens (140 replacements).
- P1 layout safety: geometry fit guard in `GuiCoordinateSystem::update` clamps over-zoom geometry to 100% so fixed canvases stay on-screen; independent text scale grows text without moving controls; events `ui.scale.viewport_fit`. (Full constraint/container layout remains open.)
- P2 overlay: new `src/gui/overlay-placement.{h,cpp}`; music icon/panel/now-playing use safe-area placement avoiding essential navigation zones; persistent `popupEnabled`/`popupDismissed` in music profile settings; console `music_popup [on|off|status|dismiss|restore]`; playback independent.
- P1 browser filters/search/sort: My Creations layout now has search input, type cycle, sort cycle (updated/name/type), scope cycle (MINE/ALL LOCAL), live search filtering; rows/details display kind/owner/scope/sync/missing; 7 rows at y=230..622.
- Docs/spec/changelog: `docs/specs/gui/guiv2.md` R-UI-TYPOGRAPHY-01; changelog `docs/changelog/2026-12-17/20261217_1710-human-usability-reliability-wave.md` validated; runtime scenario `devscripts/scenarios/human_usability_v1.json` schema-valid; `ui_scale_v1.json` updated for viewport-fit/typography; ledger/recovery updated.
- New static/mutation contract: `devscripts/quality/test_human_usability.py` PASS 18 mutations; `test_ui_scale.py` PASS 12 mutations; capability registry 11 tests OK; luau-api-docs 166 entries current; changelog validate OK.
- Offline syntax verification: all changed TUs passed `g++ -std=c++17 -fsyntax-only` with build include/defines (including `luau-script-host.cpp`, `creative-kernel.cpp`, `settings-menu.cpp`, `host-runtime.cpp`, `structured-log.cpp`, `gui-main.cpp`, `project-catalog.cpp`, `ui-typography.cpp`).

## In progress

- Build generation **1371** published from `build-request-009a63a2fa73`, attempt `game-dll-20261217T222809914158Z-db83a4`, code hash `8ee23b280ce0e221ec7ff35ced6e63a5677cc1f845145090c6980acd214fb97a`; snapshot matches all key source files.
- Runtime proof: `human_usability_v1` run `20261217_224604` gen 1371 **PASS 10/10**; `ui_scale_v1` updated scenario run `20261217_224653` gen 1371 **PASS 13/13**. Async worker stages 9.42/18.62/91.56 ms, prepare_total 123.33 ms; one 34 ms Lua overrun vs repeated 5–13 ms plus 96/138 ms in human run. Evidence `docs/evidence/human-usability-20261217.md`, result JSONs copied.
- Profile files observed in `%LOCALAPPDATA%/Mimita/profiles/exe-9f73faf05cf7/`; tracked `config/gui/ui-settings.json` remains 1.0 after reset.
- First runtime attempts: run `20261217_223728` loaded stale 1369 despite pin (host path mismatch); runs `223923` and `224116` blocked on test client connect (server accepted hello but client timed out; unrelated network/run flake, later run 224351 connected); run `224351` failed only because tracked ui-settings started at 1.5 (added initial reset step); run `224457` failed only because scenario Lua table lacked comma and expected source `lua` instead of `luau_eval` (fixed).
- `video_editor_slice_v1` unchanged regression was run against gen 1371 (run `20261217_224812`, `.dev/c07-gen1371.log`): it executed through step 307 (all editor UI/media/timeline/camera/preview/audio/export-settings/cancel/start steps) and then the final real-export render failed with `creative.render.failed reason_code=temp-write-failed` / `video_editor.export.failed` at frame 58/240 because raw-frame temp output filled the remaining disk (~1.77 GB written). This is a disk-capacity failure, not a UI/hitbox/script failure; the scenario was stopped after the failing export. Temporary `_c09/video-export-*` dirs and old generation artifacts were cleaned, freeing ~6.5 GB, but full 240-frame export still needs more space than safely available without deleting historical evidence. No assertion result was produced because the run was stopped.
- Typography runtime metrics/verification (actual rendered line heights + screenshots).
- Project catalog UI polish (ownership scope filters/search/sort/duplicate/fork, shared/others tabs honestly disabled or shown).
- Settings UI runtime proof; music popup preference proof.
- Build + visible runtime scenarios + mutation/quality tests + documentation/changelog/issue evidence.

## Remaining / known limitations

- Runtime proofs not yet executed: two simultaneous executables with independent profiles, My Creations visible browser walkthrough (catalog static/logic runs in build, no dedicated visible scenario), overlay occlusion screenshot, actual rendered glyph pixel/screenshot harness, persistence restart/CWD scenario matrix.
- C07 final export proof blocked by disk capacity (temp raw-frame write), see above.

- Crash root cause (invalid GLFW window pointer) not yet fixed; symbolic diagnostics not yet added (build has no PDB/map). Host GLFW modifier sync still dereferences `GetPropW(GetActiveWindow(), L"GLFW")` unguarded.
- Font family support limited to bundled default bitmap family (`default`, `noto-serif-cjk` aliases); no dynamic TTF rasterization yet.
- Layout engine is a viewport-fit guard, not full anchors/flex/wrap constraints; geometry UI zoom >100% is clamped on fixed 1920×1080 canvases.
- My Creations ownership currently shows only honest local scope; no remote/shared data exists; rename for video/creative and duplicate/fork not yet implemented in UI.
- Project catalog doesn't scan recordings/exports/assets as browsable project types yet; automated pattern filtering is heuristic.
- Settings migration read-only from legacy; not all other config files (e.g., more GUI/app prefs) are profile-scoped yet.
- Video-editor color/padding/layout constants remain mostly in Lua; only font roles migrated.
- Verification harness/screenshots/mutation tests and issue/ledger status updates pending.
- Runtime build of this wave not yet published/run.

## Verification evidence

- Investigation evidence: `docs/investigations/2026-12-17-human-playtesting-regression.md`.
- Issue IDs: P0 `issue-85df829f545c`, `issue-82a323a8ad1d`, `issue-fba85362fc92`, `issue-e64a38cd6ccf`, `issue-a4f235f4261b`; P1 `issue-93bcd7ab37b4`, `issue-5ed6d01cc2c8`, `issue-0bba6cbed7c2`, `issue-d1ce4cd6f183`; P2 `issue-5ca912cd5921`; verification `issue-ddc439be608c`.
- Static syntax only so far; runtime/build proofs pending.
