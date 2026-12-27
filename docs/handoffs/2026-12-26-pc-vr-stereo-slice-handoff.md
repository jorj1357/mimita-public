# PC VR stereo/input/console slice handoff

Continue `issue-8109043933b1` in `C:\mimita-v9`. This is a continuation of
`docs/handoffs/2026-12-26-pc-vr-first-slice-continuation.md`; do not restart the
design. The latest implementation slice is in the working tree and published
in the artifacts below, but every physical-headset and parity gate remains open.

## Current artifacts

- Resident host EXE: artifact `2026-12-26T19:31:39.657758Z`, path
  `.dev/builds/2026-12-26T19-31-39.657758Z/mimita.exe`, SHA-256
  `006e0efbe08ab1a296edf948ced331eeb6c0a892a041538168e728799fadc7f5`
  (EXE build `exe-build-20261226T143130-fcdfaae0`, source generation 91).
- Game DLL: generation `1613`, `build/game/generation-1613/game-g1613.dll`,
  SHA-256 `9924c24424f176d4bfee554516441cd8e21d62e05685e3f41589e567eaac92a5`
  (build `game-dll-20261226T193503317002Z-334c71`).
- Latest pinned no-HMD runs: `20261226_193254` (gen 1612) and `20261226_193611`
  (gen 1613), both with the EXE above. Journals:
  `logs/2026-12-26/20261226_193254/client-01/events.jsonl` and
  `logs/2026-12-26/20261226_193611/client-01/events.jsonl`.
- Evidence: one `vr.session.failed` at `system_get` (`xr_result=-35`,
  `hmd_unavailable`), one `vr.launch.resolved` desktop/auto/`hmd_unavailable`
  with runtime `Oculus 1.210.0` and elapsed 1337.99/1953.04 ms, no
  `vr.bridge.init`; `vr status`, `vr 1`, `vr 0` terminal commands completed;
  manual `vr 1` emitted `vr.session.failed` only (no `vr.session.changed`).
- Build lessons: generation 1612 was 263.647 s (heavy TU queue/resource
  pressure; `map-editor.cpp` 46.6 s compile with 157.7 s queue wait). EXE link
  required `src/host/player-state-destructors.cpp` because player-fanout moved
  Player opaque-state destructors into game-owned `player.cpp`. That shim is
  resident and behavior-neutral; coordinate with player-fanout before moving
  those destructors again. Latest EXE build skipped optional presentation DLL
  due a cached prior failure; check `.dev/presentation-dll-attempt.json` if it
  matters.

## Implemented in this slice

- `src/host/vr-openxr.*`, `src/host/abi/vr-capability.h`, `host-runtime.cpp`:
  `VrCapabilityV2`, plain frame snapshots, resident `beginFrame`/`finishFrame`,
  V2 capability registration, runtime/device/swapchain events, OpenXR action
  sets/bindings (simple, Oculus Touch, Meta Touch Plus), action spaces,
  per-eye color+depth FBOs, `xrEndFrame` success-based submission accounting.
- `src/game/vr-input-adapter.*`, `vr-bridge-module.*`: raw controller tokens to
  shared actions, independent left/right hand poses, head-look delta applied
  once to gameplay camera, UI pointer ray with UI-context anchor, on-screen
  keyboard input/exit, PC mirror panel reference.
- `src/engine/engine-tick-render.cpp`, `engine-tick.cpp`, `camera.cpp`,
  `camera-projection.h`: per-eye world render into runtime eye FBOs using
  runtime view poses/FOVs, single UI/panel texture copy into both eyes.
- `src/input/input-commands.*`, `input-router.*`, `input-poll.cpp`,
  `config/input/binds.json`, `src/devtools/terminal-render.cpp`: v2 shared
  schema with VR tokens, trigger/stick hysteresis, VR pointer source, terminal
  keyboard overlay.
- `docs/specs/vr/pc-vr-openxr.md`, `docs/specs/debug-logging/debug-logging.md`,
  `docs/changelog/2026-12-26/20261226_pc-vr-stereo-input-console.md`,
  `devscripts/quality/check-vr-capability-matrix.py`.

## Unproven / next steps

1. Attach a physical Quest Link headset and run the pinned EXE/gen pair.
   Verify OpenXR device/swapchain/session events, `vr.views.submitted` with two
   valid views per submitted frame, `vr.render.world` nonzero world draws,
   stereo imagery, head motion, independent hands, `vr.input.mapped`,
   `vr.text.submitted`, pointer/menu/terminal interaction, `vr 0` exit, and PC
   controls while VR is active. Do not claim any of these from source,
   simulated input, desktop mirror or clear frames.
2. Verify OpenXR action bindings and path/type validation on the actual Meta
   runtime; if a profile/path is rejected, inspect `xrSuggestInteractionProfileBindings`
   return values and profile support. Current binding suggestions are advisory
   and unverified physically.
3. Review the mirror panel choice: currently the UI panel composites the live
   desktop frame (world+UI), not a UI-only offscreen surface. It preserves one
   UI pass and PC controls but means the panel includes the world image. If the
   owner wants UI-only, split the UI pass to an FBO; record the decision first.
4. Exercise hot reload during an active session (zero-layer pause/resume,
   `hot_reload_resume_timeout_ms`) and focus loss/recovery; current code keeps
   the resident frame bracket across generation swaps but this is unverified.
5. Complete task-vr-01 matrix owner reconciliation and task-vr-09 paired
   validator/report. Both gates remain false: `gate1_passed=false`,
   `gate2_recorded=false`. A named human headset review is required for Gate 2.

Coordination: use the root dev-loop, queue build notes/approved requests,
preserve other agents' edits, and keep the issue open until physical and human
proof exists.
