# Human usability wave 2 evidence — generation 1381 (2026-12-18)

**Gate 2 status:** NOT ACCEPTED. These are automated/visible runtime proofs and inspected screenshots; owner acceptance remains separate.

## Build

- Generation: **1381** (final wave-2 build)
- Request: `build-request-bae7a73edb4f` (agent `human-usability-wave`)
- Attempt: `game-dll-20261218T003611611234Z-7469bc`
- DLL: `build/game/generation-1381/game-g1381.dll`
- Code hash: `40934a9a6e0a367e6cbe40fa7348f7e62ff340f93210305afc38d057c4517556`
- Snapshot matches current `src/gui/gui-main.cpp`, `src/worldproject/world-project-store.cpp`, `src/project/project-catalog-commands.cpp`, `src/gui/ui-scale.cpp`, `src/creative/creative-video.cpp`, `src/gui/font-stuff/font-loader.cpp`, `src/gui/ui-layout-primitives.cpp`, `src/renderer/renderer.cpp`, `src/main-systems.cpp`.
- Note: post-build hot-reload verification again restored `ready.json` to generation 1372 with reason `no game.generation.first_snapshot` for the persistent dev-loop client; the failed marker was preserved as `docs/evidence/gen1381-postbuild-ready-restore.json`. Direct explicit-DLL scenarios loaded generation 1381 successfully (see runs below).

## Runtime scenarios (generation 1381)

| Scenario | Run | Verdict | Result | Notes |
|---|---|---|---|---|
| `human_usability_v2` | `20261218_003842` | **PASS 13/13** | `docs/evidence/human-usability-v2-gen1381-result.json` | Probe video+map created and listed by `project_catalog all`; My Creations click accepted; `droid-sans` live console switch; Lua typography text_scale 1.25 + body 20; metrics resolved line heights body 25/heading 30/legacy_0_14 14; screenshot non-black 786432 px. |
| `persistence_verify_v1` | `20261218_003910` | **PASS 4/4** | `docs/evidence/persistence-verify-gen1381-result.json` | Fresh process discovers probe video and map after restart. |
| `human_usability_v1` | `20261218_003926` | **PASS 10/10** | `docs/evidence/human-usability-v1-gen1381-result.json` | Baseline viewport-fit/console/Lua typography/popup preference/reset contract still passes. |
| `ui_scale_v1` (updated) | `20261218_003943` | **PASS 13/13** | `docs/evidence/ui_scale_v1-gen1381-result.json` | Console/Lua scale + typography live; viewport-fit requested 1.5/1.25 → effective geometry 1.0; async video open stages read_script 11.94 ms, write_runtime_scripts 15.18 ms, write_session 85.64 ms, prepare_total 118.79 ms. |
| `video_editor_slice_v1` (unchanged) | `20261218_004120` | **PASS 67/67** | `docs/evidence/creative-c07/video_editor_slice_v1-gen1381-result.json` | Full real-export proof on final generation; zero crashes/Lua failures/denied APIs. |

## My Creations browser screenshot (generation 1381)

- File: `docs/evidence/human_usability_v2_my_creations-gen1381.png` (1024×768 framebuffer capture).
- Final layout moves `PROJECT NAME` onto its own line above the rename input, gives rename/open-folder controls distinct columns, moves details/buttons below without overlap, and shortens row labels to `title [kind | owner]` with 40-char ellipsis. Long `sourceId` no longer overflows the 1200-wide row; full path remains in the Path line.
- Earlier generation 1380 capture (`human_usability_v2_my_creations-gen1380.png`) is retained as the visual regression reproducing row overflow and label/input overlap; it was fixed in generation 1381.

## Two simultaneous profiles, independent display/audio/typography, shared projects

Two isolated `dev-loop.py` scenario processes were started concurrently with `MIMITA_PROFILE=wavea3` and `MIMITA_PROFILE=waveb3` against generation 1381.

- Concurrent set phase: profile A run `20261218_004022_01` **PASS 4/4**, profile B run `20261218_004022` **PASS 3/3**.
- Concurrent restart/verify phase: profile A run `20261218_004043_01` **PASS 5/5**, profile B run `20261218_004043` **PASS 5/5**.
- Result JSONs: `docs/evidence/profile_a_set-gen1381-result.json`, `profile_b_set-gen1381-result.json`, `profile_a_verify-gen1381-result.json`, `profile_b_verify-gen1381-result.json`.
- Profile files under `%LOCALAPPDATA%/Mimita/profiles/`:
  - `wavea3/gui/ui-settings.json`: `ui_scale=1.5`
  - `wavea3/gui/typography.json`: `text_scale=1.25`, `font_family=droid-sans`
  - `wavea3/audio/music-settings.json`: `popupEnabled=false`
  - `waveb3/gui/ui-settings.json`: `ui_scale=0.8`
  - `waveb3/gui/typography.json`: `text_scale=1.0`, `font_family=default`
  - `waveb3/audio/music-settings.json`: `popupEnabled=true`
- Both restart verifies loaded their own persisted values (`ui.scale.loaded` source `file`; `ui.typography.loaded` with respective text_scale/font_family) and both discovered the same shared project catalog entries `video:probe_runtime_video` and `map:probe_runtime_map`.

## C07 export, disk preflight, cleanup

- Generation 1381 final unchanged `video_editor_slice_v1` run `20261218_004120`: **PASS 67/67**, zero `process.crash`, zero `luau.script.failed`/`luau.api.denied`. Result `docs/evidence/creative-c07/video_editor_slice_v1-gen1381-result.json`.
- Final generation preflight observed `available_bytes=42905075712`, `estimated_required_bytes=4630354944`; cancellation path emitted expected `video_editor.export.failed reason_code=cancelled`; final export emitted `video_editor.export.validated` + `video_editor.export.completed` (H.264/AAC, 4000 ms, `audio_present=true`, path `replays/exports/video-video-video-export-102426263589.mp4`).
- Generation 1380 unchanged run `20261218_002951` also PASS 67/67 (result `docs/evidence/creative-c07/video_editor_slice_v1-gen1380-result.json`; preflight available 43.79 GB, exported 7,584,882 bytes).
- No `_c09/video-export-*` temp directories remained after runs; free disk after final run was 39.93 GB.

## GLFW diagnostics / symbolizer

- Generation link map `build/game/generation-1381/game-g1381.map` plus `build/mimita-exe.map` link flag in `build.py`; host map appears on the next host link.
- `devscripts/symbolize_crash.py` now parses lld map lines with `split(None, 3)` so demangled symbols with spaces resolve correctly. Synthetic check: `game-g1380.dll+0x595cf4 -> Terminal::registerCommand(ConsoleCommand const&, CommandCategory)+0x0`.
- Renderer keeps owner-thread/lifetime guard and `foreign_thread_poll_rejected`; exact invalid HWND lifecycle still requires new-symbol crash evidence.

## Offline proofs

- `devscripts/quality/test_human_usability.py`: PASS 26 mutations.
- `devscripts/quality/test_ui_scale.py`: PASS 12 mutations.
- `devscripts/quality/test_creative_c07.py`: PASS 15/15.
- `devscripts/quality/test_creative_c08_ui.py`: PASS 15/15.
- `devscripts/quality/test_capability_registry.py`: 11 tests OK.
- `devscripts/luau-api-docs.py --check`: 166 entries valid/current.
- `devscripts/packet_registry_codegen.py`: 89 packets unchanged.
- Changelog validation: PASS (see wave-2 changelog).

## Open limitations (do not overclaim)

- Full container/flex responsive layout migration is not complete: shared anchor/min-max/wrap/viewport-clamp primitives exist and Lua widgets accept anchor/min/max/wrap fields, but the video editor remains mostly absolute-positioned. Scroll overflow, resizable panels and full row/column auto-size migration remain open follow-ups (`issue-5ed6d01cc2c8`, `issue-d1ce4cd6f183`).
- Provider-to-FFmpeg streaming remains deferred; export still writes provider RGB frames to disk, now with preflight, RAII cleanup, 24h stale retention and explicit errors (`issue-56cb9a62608a` / export investigation doc).
- Remote/shared/other-owner browser data does not exist; ownership/scope displays honest local values and no remote features were invented.
- Host crash exact invalid-window root cause is not proven; symbolic maps and guard diagnostics are implemented.
- Selected overlay collision is safe-area placement + popover preference; no automated pixel-occlusion assertion exists beyond screenshots.
