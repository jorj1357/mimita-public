// 2026-12-17
# Task

- Task ID: human-usability-wave
- Session ID: human-usability-implementation
- Owner: human-usability-wave
- Focus: P0-P8 human playtesting regression wave: runtime reliability, persistent storage/settings profiles, typography, viewport safety, unified project browser, overlay placement, verification
- Summary: Human run 20261217_202652_01 evidence recorded and turned into 11 linked issues. Implemented O(1) rollback hardlink swap, client journal single-writer lock, profile-scoped atomic settings and runtime paths, C01-backed project catalog with automated-project filtering and My Creations catalog integration/open/filter/search/sort, async video-editor session preparation with stage timings, independent UiTypography text scale/roles/min-readable/DPI/live JSON/console/Lua/settings, viewport-fit geometry guard, semantic font roles in the video editor, and safe-area music overlay with persistent popup preference. Runtime proof pending.
- Status: implementation and visible runtime proof passing on generation 1371; human visual acceptance not claimed; several layout/browser/crash items remain open (see progress doc).
- Date, time, timezone: 2026-12-17T17:10:00-05:00, ISO 8601
- Branch: codex/creative-studio
- Base commit: ec586222a; shared checkout also contains concurrent peer edits preserved
- Final commit: working tree changes

# Pre-existing changes

- Shared checkout contained concurrent peer work in audio/music-manager-widget, gui-window, main-menu, menu-avatar-preview, ui-system, ui-input-ownership, luau-app-ui/host, map gizmo scenarios/docs and configs. Preserved; not claimed.

# Requested behavior

Owner human testing on 2026-12-17: editor crash, tiny/unreadable text, UI zoom pushing controls off-screen, missing video/map projects, My Creations ownership, shared executable settings, hot-reload freezes, overlay obstruction, ASD ASD creation unresponsive, live JSON/Lua UI editing. No Gate 2 acceptance from automation.

# Changes

| File | Change |
|---|---|
| `docs/investigations/2026-12-17-human-playtesting-regression.md` | Verbatim observations, session evidence, confirmed root causes/unverified hypotheses, storage inventory, issue map |
| `docs/investigations/2026-12-15-creative-platform-capability-matrix.json` | `human_playtesting_2026_12_17` findings/traceability section |
| `docs/investigations/2026-12-16-creative-platform-session-recovery.md` | 2026-12-17 addendum; Gate 2 remains unaccepted |
| `docs/investigations/2026-12-17-human-usability-implementation-progress.md` | Durable progress/recovery state |
| `src/host/host-runtime.cpp` | O(1) hard-link rollback snapshot instead of synchronous 325 MB copy; immutable-path fallback |
| `src/debug/structured-log.cpp` | Exclusive client journal writer lock; concurrent client redirects to `events-pid<PID>.jsonl` |
| `src/config/runtime-paths.{h,cpp}`, `src/config/player-settings.cpp`, `src/video/video-settings.cpp`, `src/audio/music-manager.cpp`, `src/gui/ui-scale.cpp` | Stable runtime profile id/root; profile-scoped atomic settings; legacy read migration |
| `src/creative/creative-kernel.cpp`, `src/worldproject/world-project-store.cpp`, `src/project/project-catalog.{h,cpp}` | CWD-independent creative root; list TOCTOU hardening; unified catalog over C01/WorldProjects/legacy video with dedupe, test filtering, missing-root creation |
| `src/gui/gui-main.cpp`, `config/gui/my-creations-menu.json` | My Creations over catalog; opens video/map; shows type/owner/scope/sync; type/sort/scope buttons and search; filters |
| `src/luau/luau-script-host.cpp` | Async video session preparation on worker with `video_editor.open.stage`/`open.failed`, atomic session replace; Lua `mimita.ui.get_typography/set_typography`; role tokens in Lua widgets |
| `src/gui/ui-typography.{h,cpp}`, `config/gui/typography.json` | Independent text scale, role sizes, min readable, DPI, live JSON reload/last-good, console/Lua/settings |
| `src/gui/ui-system-render.cpp`, `ui-system-layout.cpp`, `ui-system-buttons.cpp`, `gui-element-render.cpp`, `ui-text-input.cpp`, `font-stuff/font-loader.cpp` | Shared text resolver for draw/measure/height; linear atlas filter |
| `src/gui/gui-coord.cpp`, `src/gui/ui-scale.{h,cpp}` | Viewport-fit geometry scale guard + `ui.scale.viewport_fit`; effective geometry scale |
| `src/gui/overlay-placement.{h,cpp}`, `src/audio/music-manager-widget.cpp`, `music-manager.{h,cpp}`, `music-commands.cpp` | Safe-area overlay placement; persistent popup enable/disable/dismiss/restore; `music_popup` command |
| `src/gui/menus/settings-menu.cpp` | Text scale, body/small size, font family controls |
| `scripts/apps/video-editor.luau` | 140 fractional `font_size` constants migrated to semantic `font_role` tokens |
| `config/luau/capabilities.json`, `config/luau/mimita-api.luau`, `docs/specs/mods/luau-api-reference.md` | 166 registry entries incl. `ui.get_typography`/`ui.set_typography` |
| `devscripts/quality/test_human_usability.py`, `test_ui_scale.py`, `devscripts/scenarios/human_usability_v1.json`, `ui_scale_v1.json` | New static+mutation contract (18 mutations), updated scale contract (12 mutations), runtime scenarios |

# Validation

- Offline: syntax-only compile of all changed TUs; `test_human_usability.py` PASS 18 mutations; `test_ui_scale.py` PASS 12 mutations; `test_creative_c07.py` PASS 15/15; `luau-api-docs.py --check` 166 entries; capability registry 11 tests OK.
- Build: generation **1371**, request `build-request-009a63a2fa73`, attempt `game-dll-20261217T222809914158Z-db83a4`, code hash `8ee23b280ce0e221ec7ff35ced6e63a5677cc1f845145090c6980acd214fb97a`.
- Runtime: `human_usability_v1` run `20261217_224604` gen 1371 **PASS 10/10** (viewport-fit, console/Lua typography, role size, popup preference with playing=true, reset, no crash/denials); `ui_scale_v1` run `20261217_224653` gen 1371 **PASS 13/13** (native/Lua clicks, async video open worker stages 9.42/18.62/91.56/123.33 ms, one 34 ms Lua overrun vs previous 96/138 ms plus repeated overruns). Evidence `docs/evidence/human-usability-20261217.md` and result JSONs.
- C07 unchanged `video_editor_slice_v1` run `20261217_224812` gen 1371 reached step 307 then final export failed `temp-write-failed` at frame 58/240 due disk exhaustion; no assertion verdict. Disk cleanup performed; full export rerun still capacity-blocked.
- Human Gate 2: NOT ACCEPTED. GLFW crash root cause, full responsive layout, dynamic TTF font families, remote/shared browser data and screenshot metric harness remain open and documented in `docs/investigations/2026-12-17-human-usability-implementation-progress.md`.

# Decision record

## Change: reuse shared GUI/typography/storage primitives instead of per-editor patches

- Problem/evidence: human run 20261217_202652_01 showed 325 MB rollback copy stalls, tiny 6.7-10 px text from fractional atlas constants, top-left zoom overflow, split project stores, shared settings files, overlay collision.
- Options considered: (1) hardcode larger video-editor fonts — rejected because it does not fix native menus/other apps; (2) clamp UI scale without independent text scale — rejected because readability needs independent text control; (3) new per-editor storage — rejected because it splits identity further; (4) add independent UiTypography + viewport-fit guard + profile-scoped settings + C01 catalog aggregation over existing stores — chosen.
- Why this option: keeps existing GUI/coordinate/font/C01 stores, preserves human project files, gives live JSON/Lua/console/settings control over text without geometry movement, and isolates settings without duplicating project data.
- Falsifiable checks: `test_human_usability.py` 18 mutations; `test_ui_scale.py` 12 mutations; `human_usability_v1` and updated `ui_scale_v1` runtime scenarios; syntax compile; pending whole-game build/runtime proof.

# Human acceptance

- Not claimed. Owner must personally confirm readability, project discovery, settings isolation, responsiveness and overlays. Gate 2 unmarked.

# Agent handoff context

- Progress/recovery: `docs/investigations/2026-12-17-human-usability-implementation-progress.md`. Preserve unrelated peer edits. Gate 2 owner-only.
