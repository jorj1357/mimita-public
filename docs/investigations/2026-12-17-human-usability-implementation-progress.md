# Human usability implementation wave — durable progress

**Agent:** `human-usability-wave`  
**Branch/base:** `codex/creative-studio` @ `ec586222a` (plus preserved concurrent peer edits)  
**Latest commit:** see `git log -1` for the wave commit (`Implement human usability reliability and typography wave`).  
**Gate 2:** NOT ACCEPTED

## Map editor requirements wave — Phase A + first slice (2026-12-18)

- **Phase A canonical spec complete:** `docs/specs/entity-editor/entity-editor.md` contains the consolidated Map Editor requirements ledger with 18 stable IDs and independent Specified/Implemented/Runtime verified/Visually verified/Human accepted/Deferred/Blocking dependency fields. Related specs cross-reference it; prior requirements preserved. Owner confirmations recorded: Shift inverts snap state; Alt+click selects child within grouped Model.
- **First implementation slice (gen 1383):** block `visible` field persisted and respected in render/collision/picking; GLB override visibility/deletion (starter geometry path); inspector RGB/opacity/UV controls and multi-selection color/opacity; camera wheel zoom/RMB+wheel speed; multi-selection focus; partial-intersection box selection; Shift snap inversion; live rotation degree feedback. `map_editor_slice_v1` run `20261218_045002` **PASS 11/11**; `test_map_editor_slice.py` 11 mutations; existing gizmo/human-usability/ui-scale contracts pass. Evidence `docs/evidence/map-editor-phase-a-slice-20261218.md`.
- **Still open per canonical ledger:** shared numerical widget, full appearance compositing/alpha/UV offset-rotation/repetition, picker thumbnails/search/sort/zoom, material presets/layers/faces and visual UV tool, Model hierarchy/folders/reparenting/lock/grouping/pivots/Alt+click child, actor/animation integration, JSON configurable windows, simulation reset workflows, rendered-pixel appearance matrix and human visual acceptance. Gate 2 NOT ACCEPTED.

## Wave 2 continuation (after commit `8f6570559`)

- **Export disk/temp ownership**: investigated `temp-write-failed` (raw provider RGB files + composed RGB at 1080p; 1.77 GB at frame 58; prior volume ~1.8 GB free). Added early `insufficient-disk-space` preflight events/checks, RAII cleanup of `_c09/<job>` on every exit path, 24h stale `video-export-*` retention, frame/free-space details in `temp-write-failed`, and investigation doc `docs/investigations/2026-12-17-export-temp-disk-investigation.md`. Full provider-to-FFmpeg streaming still a follow-up; single-provider layers already overwrite in place.
- **GLFW crash diagnostics/hardening**: link maps for host (`build/mimita-exe.map`) and generations (`game-gN.map`), `devscripts/symbolize_crash.py` map-based crash symbolizer, and Renderer window lifetime/owner-thread guard rejecting foreign-thread/swapped-after-teardown GLFW polling. Exact invalid HWND lifecycle remains to be confirmed with new symbols.
- **Dynamic fonts**: copied bundled DroidSans.ttf (Apache-2.0, see `assets/font/README-fonts.md`), added `droid-sans` family via `stb_truetype` 64px rasterization + mipmapped linear atlas normalized to 48px metrics; UiTypography accepts it, settings cycles it, console/Lua can select it.
- **Shared layout primitives**: new `src/gui/ui-layout-primitives.{h,cpp}` (`resolveBox` anchors/min-max/viewport clamp, `wrapText`), Lua widgets parse `anchor_x/anchor_y/min_width/max_width/min_height/max_height/wrap`, labels wrap via shared measure; video editor still mostly absolute, full container migration remains open.
- **Browser ops**: My Creations rename for creative/world, duplicate/fork for creative (C01 forkProject) and map (creatorProjectClone); legacy video requires opening once for C01 manifest. Added `project_catalog [list|all|status]` console command emitting `project.catalog.*` events.
- **New runtime scenarios**: `human_usability_v2` (catalog create/list, My Creations click + screenshot, droid-sans live, typography metrics, reset), `persistence_verify_v1`, `profile_a_set_v1`/`profile_b_set_v1`/`profile_a_verify_v1`/`profile_b_verify_v1`.
- **Final build wave 2**: generation **1381**, request `build-request-bae7a73edb4f`, attempt `game-dll-20261218T003611611234Z-7469bc`, code hash `40934a9a6e0a367e6cbe40fa7348f7e62ff340f93210305afc38d057c4517556`. Snapshot matches current wave-2 sources. Post-build hot verification again restored `ready.json` to gen 1372 (`no game.generation.first_snapshot` for persistent client); marker preserved as `docs/evidence/gen1381-postbuild-ready-restore.json`; explicit-DLL scenarios load 1381.
- **Runtime proofs (gen 1381)**: `human_usability_v2` run `20261218_003842` **PASS 13/13**; `persistence_verify_v1` run `20261218_003910` **PASS 4/4**; `human_usability_v1` run `20261218_003926` **PASS 10/10**; `ui_scale_v1` run `20261218_003943` **PASS 13/13** (async stages 11.94/15.18/85.64/118.79 ms). Concurrent profiles: set runs `20261218_004022_01` PASS 4/4 + `20261218_004022` PASS 3/3 (wavea3/waveb3); restart verify runs `20261218_004043_01` PASS 5/5 + `20261218_004043` PASS 5/5; independent scale 1.5 vs 0.8, typography 1.25+droid-sans vs 1.0+default, popup false vs true, shared probe video/map visible in both. Evidence `docs/evidence/human-usability-20261218.md`.
- **My Creations UI fix**: gen 1381 row labels use `title [kind | owner]` with 40-char ellipsis and full path/details below; rename label stacked above input with separate columns. Inspected screenshot `docs/evidence/human_usability_v2_my_creations-gen1381.png`; gen 1380 screenshot retained as overlap regression evidence.
- **C07 export proof**: unchanged `video_editor_slice_v1` final gen 1381 run `20261218_004120` **PASS 67/67** (zero crash/Lua failure/denied API; preflight available 42.91 GB / required 4.63 GB, cancellation expected, H.264/AAC 4000 ms export completed, no temp dirs left); gen 1380 run `20261218_002951` also PASS 67/67. Results in `docs/evidence/creative-c07/`.
- **Symbolizer**: fixed lld demangled-name parsing (`split(None, 3)`), synthetic gen1380 `+0x595cf4` resolves `Terminal::registerCommand(ConsoleCommand const&, CommandCategory)`. Host `build/mimita-exe.map` link flag ready on next host link; generation maps exist now.
- **Still open (documented, not overclaimed)**: full container/flex responsive layout migration for video editor and resizable panels/scroll overflow; provider-to-FFmpeg streaming; remote/shared ownership data (none exists); exact GLFW invalid-window lifecycle confirmation; automated pixel-occlusion assertions.

## Current status summary (end of this wave)

Wave 1 runtime-proven on gen 1371. Wave 2 implemented and runtime-proven on gen 1381: export preflight/cleanup/explicit errors + C07 67/67, dynamic `droid-sans` TTF atlas + metrics + console/Lua, catalog command + browser rename/fork/clone + restarted discoverability, concurrent profile isolation and restart persistence with shared project visibility, My Creations overlap fix inspected by screenshot, GLFW guard + link maps + symbolizer parser fix. Gate 2 remains NOT ACCEPTED.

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
