// 2026-12-17
# Task

- Task ID: human-usability-wave
- Session ID: human-usability-implementation
- Owner: human-usability-wave
- Focus: Wave 2 human-usability closure: export disk/temp safety, GLFW diagnostics, dynamic TTF typography, shared layout primitives, Creations browser operations, visible/profile/catalog/C07 runtime proofs
- Summary: Completed wave 2 after commit `8f6570559`: disk preflight, RAII temp cleanup, 24h stale export retention and explicit temp-write errors in C09 export; lld link maps, owner-thread/lifetime Renderer guard and fixed lld symbolizer; bundled `DroidSans.ttf` rasterized into mipmapped `droid-sans` atlas with typography metrics; shared UiLayout primitives and Lua anchor/min-max/wrap fields; `project_catalog` console command, creative/world rename, creative fork and map clone; browser row/label overlap fix; concurrent profile isolation proof, persistence restart proof, screenshot inspection and unchanged C07 full export proof.
- Status: implementation and visible runtime proof passing on generation 1381; Gate 2 NOT ACCEPTED; full responsive container migration, provider streaming and exact host crash lifecycle remain documented follow-ups.
- Date, time, timezone: 2026-12-17T19:45:00-05:00, ISO 8601
- Branch: codex/creative-studio
- Base commit: 8f6570559; shared checkout also contains concurrent peer edits preserved
- Final commit: working tree changes

# Pre-existing changes

- Shared checkout contained concurrent peer edits in audio/music widget, gui-window, main-menu, menu-avatar-preview, gizmo/map editor scenarios/docs, dev-loop helpers, handoff reports and docs. Preserved; not claimed or staged.

# Requested behavior

Continue the human-usability wave until exports are reliable, GLFW diagnostics/guards are root-cause based, dynamic typography and shared layout primitives are real, My Creations supports practical project operations, and runtime proofs cover restart persistence, profile isolation, rendered screenshot usability, C07 67/67 export, offline mutation contracts, docs/issues/changelog and visible owner launch.

# Changes

| File | Change |
|---|---|
| `src/creative/creative-video.cpp`, `docs/investigations/2026-12-17-export-temp-disk-investigation.md` | Disk preflight (`creative.render.disk_preflight`, `insufficient-disk-space`), RAII `ExportWorkDirGuard` cleanup, 24h stale export temp retention, frame/free-space details on `temp-write-failed`; streaming blocker analysis |
| `src/renderer/renderer.{h,cpp}`, `build.py`, `devscripts/game_build_worker.py`, `devscripts/symbolize_crash.py` | Window lifetime/owner-thread guard (`foreign_thread_poll_rejected`), lld map link flags for host and game generations, lld demangled-symbol parser fix and synthetic symbolization |
| `assets/font/DroidSans.ttf`, `assets/font/README-fonts.md`, `src/gui/font-stuff/font-loader.{h,cpp}`, `font-glyph.h`, `src/gui/ui-typography.cpp` | Dynamic `droid-sans` family via `stb_truetype` 64px rasterization into mipmapped linear atlas with normalized metrics; family selection/console/Lua/metrics; bundled Apache-2.0 font and license note |
| `src/gui/ui-layout-primitives.{h,cpp}`, `src/luau/luau-app-ui.{h,cpp}`, `src/luau/luau-script-host.cpp` | Shared `resolveBox`/`wrapText` primitives; Lua widgets parse anchor_x/anchor_y/min/max/wrap; label wrapping through shared measure |
| `src/project/project-catalog-commands.cpp`, `src/main-systems.cpp`, `src/worldproject/world-project-store.cpp`, `src/gui/gui-main.cpp`, `config/gui/my-creations-menu.json` | `project_catalog [list|all|status]` command/events; world-project list ENOENT snapshot retry; creative/world rename, creative fork duplicate, map clone; My Creations row label shortening/ellipsis and rename/details layout overlap fix |
| `src/gui/ui-scale.cpp` | JSON scale values normalized to two decimals for stable event assertions |
| `devscripts/scenarios/{human_usability_v2,persistence_verify_v1,profile_a_set_v1,profile_b_set_v1,profile_a_verify_v1,profile_b_verify_v1}.json` | New catalog/screenshot/dynamic-font/metrics, restart persistence and profile isolation scenarios |
| `devscripts/quality/test_human_usability.py` | Extended static/mutation contract to 26 mutations incl. catalog command, browser ops, dynamic fonts, layout, symbolizer parser |

# Validation

- Offline: `test_human_usability.py` PASS 26 mutations; `test_ui_scale.py` PASS 12 mutations; `test_creative_c07.py` PASS 15/15; `test_creative_c08_ui.py` PASS 15/15; `test_capability_registry.py` 11 tests OK; `luau-api-docs.py --check` 166 entries current; packet codegen 89 packets unchanged; changelog validation PASS.
- Build: generation **1381**, request `build-request-bae7a73edb4f`, attempt `game-dll-20261218T003611611234Z-7469bc`, code hash `40934a9a6e0a367e6cbe40fa7348f7e62ff340f93210305afc38d057c4517556`; snapshot matches current wave-2 sources.
- Runtime gen 1381: `human_usability_v2` run `20261218_003842` **PASS 13/13** (probe video/map catalog, My Creations click + screenshot, `droid-sans` live, Lua text_scale 1.25/body 20, metrics body 25/heading 30/legacy 14); `persistence_verify_v1` run `20261218_003910` **PASS 4/4**; `human_usability_v1` run `20261218_003926` **PASS 10/10**; `ui_scale_v1` run `20261218_003943` **PASS 13/13** (async stages 11.94/15.18/85.64/118.79 ms).
- Concurrent profiles gen 1381: set runs `20261218_004022_01` PASS 4/4 and `20261218_004022` PASS 3/3; restart verify runs `20261218_004043_01` PASS 5/5 and `20261218_004043` PASS 5/5. `wavea3` vs `waveb3` files: scale 1.5 vs 0.8, text_scale 1.25+droid-sans vs 1.0+default, popup false vs true; both discover shared probe video/map.
- C07 unchanged `video_editor_slice_v1`: final gen 1381 run `20261218_004120` **PASS 67/67** with real export, preflight and cleanup; gen 1380 run `20261218_002951` also **PASS 67/67**. Results in `docs/evidence/creative-c07/video_editor_slice_v1-gen1381-result.json` and `...-gen1380-result.json`.
- Screenshot: `docs/evidence/human_usability_v2_my_creations-gen1381.png` inspected; overlaps fixed versus gen 1380 regression capture.
- Build-loop note: post-build hot verification intermittently restores `ready.json` to gen 1372 (`no game.generation.first_snapshot` on persistent client); failed marker saved as `docs/evidence/gen1381-postbuild-ready-restore.json`; explicit-DLL runs load 1381.
- Human Gate 2: NOT ACCEPTED.

# Decision record

## Change: safety/diagnostics/typography/layout follow wave-2 architecture instead of one-off patches

- Problem/evidence: gen 1371 C07 export failed at frame 58/240 from temp disk exhaustion; crash lacked symbols; fonts were bitmap-only; Lua widgets lacked min/max/anchors/wrap; My Creations lacked rename/duplicate and showed overlapping rows/labels; profiles had no simultaneous isolation proof.
- Options considered: (1) raise disk thresholds only — rejected because partial temp cleanup/leak and opaque errors remain; (2) keep bitmap-only fonts — rejected by owner readability request; (3) per-screen ad-hoc layout tweaks — rejected; shared primitives plus browser-specific layout fix chosen; (4) new project store — rejected; catalog over authoritative stores retained.
- Why this option: preserves user data, uses existing owners, provides measurable events/screenshots and falsifiable mutation contracts without migrating the entire video editor in one risky change.
- Falsifiable checks: 26+12 mutation contracts, C07 67/67, v1/v2/persistence/profile scenarios, screenshot inspection, symbolizer synthetic resolution.

# Human acceptance

- Not claimed. Owner must verify readability/layout in the launched executable, My Creations operations, profile isolation and music overlay behavior. Gate 2 unmarked.

# Agent handoff context

- Evidence: `docs/evidence/human-usability-20261218.md`; progress/recovery: `docs/investigations/2026-12-17-human-usability-implementation-progress.md`; investigation docs for human regression and export temp disk.
- Open follow-ups: full container/flex responsive layout migration (video editor, scroll overflow, resizable panels, row/column auto-size), provider-to-FFmpeg streaming, remote/shared ownership data (not present in product), exact GLFW invalid-HWND lifecycle confirmation with host map symbols, automated pixel-occlusion assertions, persistent-client post-build verifier false restore.
