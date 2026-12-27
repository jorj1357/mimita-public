# PC VR stereo gameplay, shared controller input and in-headset console slice

- Session ID: session-92faf6d1ed4a / work-18fb2be99da6
- Owner: opencode-vr
- Issue: issue-8109043933b1
- Contexts: ctx-564bfdeb8506, ctx-585e6075c540, ctx-facc2fa57993
- Status: game/host code and no-HMD fallback verified; physical headset stereo/input/console/parity proof remains open; Gate 1 and Gate 2 not marked passed.

# Decision record

## Change: Replace clear-only OpenXR frames with stereo world rendering, shared VR bindings and an in-headset console panel.

- Problem and observed evidence: the first resident OpenXR slice cleared eye
  swapchains, incremented submission accounting before `xrEndFrame`, had no
  controller actions, no VR input path, no UI panel and no in-headset exit
  route. Build attempt `game-dll-20261226T191300928103Z-10b819` failed because
  `src/game/vr-input-adapter.cpp` included the nonexistent `gui/ui-coord.h`.
  Builds `exe-build-20261226T142257-bd687ea0` and
  `exe-build-20261226T142557-d9a126bc` then revealed the host extension
  enumeration signature mismatch and the player-fanout EXE link break.
- Options considered: keep clear frames rejected because a clear frame cannot
  prove world rendering; synthesize GLFW keyboard events for VR UI rejected
  because they create a duplicate input path and leak across contexts; keep a
  separate VR binding file rejected because `config/input/binds.json` is the
  single shared binding owner; render the UI separately per eye rejected
  because it duplicates UI side effects and updates. The chosen option is a
  resident OpenXR frame bracket with a plain V2 snapshot ABI, per-eye runtime
  view/projection rendering, a camera-locked single-pass UI panel mirror, and
  VR controls mapped by `InputCommandSystem` through shared tokens. The
  on-screen keyboard injects into the existing terminal key/char dispatch.
- Why this option: it preserves one simulation/UI owner and one binding owner,
  keeps all XR/GL calls on the resident GL thread, survives hot reload, and
  exposes an in-headset console/exit route while keeping the PC window live.
- Falsifiable check: pinned EXE `2026-12-26T19:31:39.657758Z` + generation 1612
  run `20261226_193254` must emit exactly one `vr.launch.resolved` desktop
  `hmd_unavailable`, one `vr.session.failed` at `system_get` with `-35`, no
  `vr.bridge.init`, and manual `vr 1` must fail without a session transition.
  It did. A physical Quest Link run must next show two valid per-eye views,
  `vr.render.world` draw counts, independent hand tokens, pointer/text
  selection and `vr 0` exit; none of that has been observed yet.
- Specification decision: `docs/specs/vr/pc-vr-openxr.md` Decision log entry
  "Resident stereo/input/console implementation slice"; logging catalog entry
  in `docs/specs/debug-logging/debug-logging.md`.

# Measurements

- Game DLL build `game-dll-20261226T191708003370Z-580361`: generation 1612,
  compile 233.369 s, link 6.58 s, total 263.647 s, errors none. Largest
  postmortem causes: `src/mapeditor/map-editor.cpp` 46.6 s compile
  (157.7 s queue wait), `src/luau/luau-script-host.cpp` 35.7 s,
  `src/vehicles/vehicle-system.cpp` 31.7 s; peak host CPU 99.7%, min free RAM
  479.4 MB. Suggestions: reduce heavy include/PCH fanout or split those TUs;
  schedule off concurrent load.
- EXE build `exe-build-20261226T143130-fcdfaae0`: artifact
  `2026-12-26T19:31:39.657758Z`, SHA-256
  `006e0efbe08ab1a296edf948ced331eeb6c0a892a041538168e728799fadc7f5`,
  source generation 91, compile 1.572 s, link 1.614 s, total 9.253 s.
- Pinned no-HMD run `20261226_193254` (EXE 19:31:39, game gen 1612):
  `vr.session.failed` seq 14 (`stage=system_get`, `xr_result=-35`,
  `reason=hmd_unavailable`), one `vr.launch.resolved` seq 16
  (`requested_preference=auto`, `resolved_mode=desktop`,
  `reason=hmd_unavailable`, runtime `Oculus` `1.210.0`,
  `elapsed_since_launch_ms=1337.99`), no `vr.bridge.init`; `vr status`, `vr 1`
  and `vr 0` terminal commands completed; manual `vr 1` at seq 15768 emitted
  only `vr.session.failed` with no `vr.session.changed`. Run stopped cleanly.
- Game DLL build `game-dll-20261226T193503317002Z-334c71`: generation 1613
  (`build/game/generation-1613/game-g1613.dll`, SHA-256
  `9924c24424f176d4bfee554516441cd8e21d62e05685e3f41589e567eaac92a5`),
  compile 9.986 s, link 5.519 s, total 42.893 s, errors none. Largest cause:
  object scan 7.2 s of 42.9 s; check object-cache freshness/index load.
- Pinned no-HMD run `20261226_193611` (same EXE, game gen 1613):
  `vr.session.failed` seq 14, one `vr.launch.resolved` seq 16 with
  `elapsed_since_launch_ms=1953.04`, first game tick and `vr status` completed,
  no crash. Logs: `logs/2026-12-26/20261226_193254/client-01/events.jsonl`,
  `logs/2026-12-26/20261226_193611/client-01/events.jsonl`.
- No physical headset was attached; stereo world draws, controller poses,
  pointer hit testing, on-screen keyboard, PC-while-VR input, hot-reload resume
  and every parity row remain unproven. Gate 1 and Gate 2 remain open.

# Files changed

| Path | Change |
|---|---|
| `src/host/vr-openxr.h` | resident XR frame bracket and V2 snapshot methods |
| `src/host/vr-openxr.cpp` | OpenXR lifecycle, actions, eye depth FBOs, input summary events |
| `src/host/abi/vr-capability.h` | `VrCapabilityV2` plain ABI and `VrFrameV1` snapshot |
| `src/host/host-runtime.cpp` | resident begin/finish frame bracket and capability registration |
| `src/host/player-state-destructors.cpp` | minimal resident linker definitions for moved Player opaque-state destructors |
| `src/game/vr-bridge-module.h` | V2 frame/report bridge functions |
| `src/game/vr-bridge-module.cpp` | V2 capability acquisition and frame/report forwarding |
| `src/game/vr-input-adapter.h` | VR input/UI adapter declarations |
| `src/game/vr-input-adapter.cpp` | controller token mapping, head look, UI pointer ray, console keyboard |
| `src/engine/whole-game-entry.cpp` | call VR input adapter once per game frame |
| `src/engine/engine-tick.cpp` | invoke VR stereo draw before desktop swap |
| `src/engine/engine-tick-render.h` | stereo draw declaration |
| `src/engine/engine-tick-render.cpp` | runtime-view stereo world rendering and mirror panel compositing |
| `src/camera.cpp` | presentation-only projection override |
| `src/camera-projection.h` | projection override declarations |
| `src/input/input-commands.h` | shared v2 token fields and VR control methods |
| `src/input/input-commands.cpp` | virtual token hysteresis and merged actions |
| `src/input/input-commands-bind.cpp` | v2 binds load/save, VR thresholds, atomic save |
| `src/input/input-router.h` | VR pointer source and active pointer flag |
| `src/input/input-router.cpp` | VR cursor/click routing without clobbering host focus rules |
| `src/input/input-poll.cpp` | shared primary/secondary/interact actions in gameplay frame |
| `src/devtools/terminal-render.cpp` | draw VR on-screen console keyboard overlay |
| `config/input/binds.json` | schema v2 shared KBM/VR token defaults |
| `config/vr.json` | tracked proposed VR defaults |
| `src/terminal/vr-commands.cpp` | existing status/enter/exit/preference commands |
| `docs/specs/vr/pc-vr-openxr.md` | implementation decision, fallback evidence and open gates |
| `docs/specs/debug-logging/debug-logging.md` | VR event catalog implementation additions |
| `devscripts/quality/check-vr-capability-matrix.py` | capability matrix schema/status validator |
