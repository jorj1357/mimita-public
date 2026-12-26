# PC VR OpenXR specification correction and first resident slice

- Session ID: ses_d5050603dffeMCJON1RrwaFnqA
- Owner: pc-vr-openxr
- Issue: issue-8109043933b1
- Contexts: ctx-a7d9eb0158aa, ctx-4aea103c7a95, ctx-93e866d5e54c
- Status: specification/matrix/issue corrected; first resident OpenXR launch slice compiled and desktop fallback/persistence proven; no headset/stereo/parity proof yet

# Decision record

## Change: Resident OpenXR owner, shared binding contract, capability matrix.

- Problem and observed evidence: the draft spec lacked an actual OpenXR owner,
  used a desktop-fallback-as-parity assumption, prescribed a separate
  `vr-binds.json`, and had a runtime-owned `shouldRender` misunderstanding.
  Source/runtime inventory showed no OpenXR code, Meta Oculus OpenXR runtime
  registered (`oculus_openxr_64.json`), no `openxr_loader.dll` linked/present,
  no attached headset verified, and `HostCapabilityId` ended at
  EditorServices=28 while `kLogRotationPolicyCapabilityId=29` already occupied
  29. A diagnostic build (`generation 1596`, run `20261226_032941`) showed
  `vr.bridge.init` `cap_ptr=true, cap_struct_size=16`, proving the capability
  ID collision rather than a missing bridge.
- Options considered:
  1. Put the OpenXR session in the hot game DLL. Rejected: hot-reload unload
     can invalidate runtime callbacks and XR graphics resources.
  2. Create `config/input/vr-binds.json`. Rejected: splits one authoritative
     binding/settings owner and breaks the shared-input contract.
  3. Inject synthetic GLFW keys for VR. Rejected: leaks across UI/menu/game
     contexts and bypasses remapping/context ownership.
  4. Chosen: resident OpenXR owner (`src/host/vr-openxr.*`) with versioned
     `VrCapabilityV1` at capability id 30, vendored official OpenXR loader
     1.1.65, shared `config/input/binds.json` v2 schema target, detailed
     49-row capability matrix plus separate INC rows, and `vr` terminal
     commands routed through the resident capability.
- Why: preserves hot-reload safety, one binding/settings owner, one normalized
  input owner, and makes the parity scope explicit and cold-agent ready.
- Falsifiable check: pinned runs after publication must show
  `vr.bridge.init accepted=true requested_id=30 cap_struct_size=56`; auto
  launch with no headset must emit exactly one `vr.launch.resolved` desktop
  with `reason=hmd_unavailable` and one `vr.session.failed` stage `system_get`
  `xr_result=-35`; `vr preference desktop` must persist `vr-settings.json` and
  relaunch with `reason=desktop_preference` and no `vr.session.failed`;
  manual `vr 1` without headset must emit `vr.session.failed` without
  `vr.session.changed`.
- Rollback: remove `external/openxr/`, `src/host/vr-openxr.*`, `src/host/abi/vr-capability.h`,
  `src/game/vr-bridge-module.*`, `src/terminal/vr-commands.cpp`, revert the
  additive host/game/build hooks and the `Vr=30` enum, remove `config/vr.json`;
  revert `docs/specs/vr/*`, `docs/handoffs/2026-12-25-pc-vr-openxr-agent-prompt.md`,
  and the logging/platform matrix edits. No data or schema migration exists.
- Specification decision: `docs/specs/vr/pc-vr-openxr.md` and
  `docs/specs/vr/pc-vr-capability-matrix.md`.

# Measurements

- Builds: game DLL generation 1594 (snapshot contains bridge/vr command) and
  1597 (`Vr=30` published, attempt `game-dll-20261226T033100865538Z-74eded`);
  EXE artifact `2026-12-26T03:35:49.213073Z` SHA-256
  `3491453fab19dbf718b6254cf651d42242871d97f78537f31a816c1cc6ffcaa8`
  (source generation 746) compiled and linked `host-runtime.cpp` and
  `vr-openxr.cpp`; game generation 1598 no-op.
- Pinned isolated runs:
  - `20261226_033640` (EXE `2026-12-26T03:35:49.213073Z`, game gen 1598):
    `vr.bridge.init` accepted=true, `requested_id=30`, `cap_struct_size=56`;
    auto launch `vr.launch.resolved` `resolved_mode=desktop`,
    `requested_preference=auto`, `reason=hmd_unavailable`; one
    `vr.session.failed` stage `system_get`, `xr_result=-35`,
    `reason=hmd_unavailable`; `vr preference desktop` wrote
    `%LOCALAPPDATA%/Mimita/profiles/exe-ef4fd12caac5/vr-settings.json`;
    manual `vr 1` emitted another `vr.session.failed` with no
    `vr.session.changed`.
  - `20261226_033727` (same EXE/gen): `vr.launch.resolved`
    `requested_preference=desktop`, `resolved_mode=desktop`,
    `reason=desktop_preference`; no `vr.session.failed`; `vr preference auto`
    restored the file.
- Build/postmortem evidence: `.dev/build-timings/game-dll-20261226T033100865538Z-74eded.json`
  and earlier attempts recorded on the issue; no physical Quest Link headset
  was attached for runtime proof.

# Files changed

- Docs/spec: `docs/specs/vr/pc-vr-openxr.md`,
  `docs/specs/vr/pc-vr-capability-matrix.md`,
  `docs/specs/debug-logging/debug-logging.md`,
  `docs/specs/cross-platform/platform-support-matrix.md`,
  `docs/handoffs/2026-12-25-pc-vr-openxr-agent-prompt.md`.
- Build/vendor: `external/openxr/*` (official Khronos OpenXR loader 1.1.65,
  headers, license), `build.py`, `devscripts/game_build_worker.py`,
  `config/vr.json`.
- Resident VR owner: `src/host/abi/vr-capability.h`, `src/host/vr-openxr.h/.cpp`,
  `src/host/abi/game-host-abi.h`, `src/host/host-runtime.cpp`,
  `src/host/host-server-spawn.cpp` (minimal compile unblock for unrelated
  missing `MimitaNet::PLAYER_HEIGHT/RADIUS` qualification).
- Game bridge/command: `src/game/vr-bridge-module.h/.cpp`,
  `src/game/game-module.cpp`, `src/terminal/vr-commands.cpp`,
  `src/main-systems.cpp`.

# Remaining work and warnings

- No headset was attached; stereo world rendering, controller input, UI/text,
  multiplayer/editor/log/debug parity and `vr.capability.checked` remain
  unproven/open (tasks `task-vr-01`..`task-vr-09`).
- First slice currently submits only placeholder stereo swapchain clears; task
  `task-vr-03` replaces this with the real single-simulation/UI-pass world
  renderer and transform, using runtime `shouldRender`.
- `elapsed_since_launch_ms` in the first artifact was steady-clock based;
  a follow-up host rebuild published artifact `2026-12-26T03:38:38.587791Z`
  (SHA-256 `5bba56f3d08bdf662ec2b2f77bbea14029adc1bac06bb20050c028f2d57cf7cc`),
  and pinned run `20261226_033939` confirmed `elapsed_since_launch_ms=391.96` with
  the same fallback events.
- Diagnostic event `vr.bridge.init` is emitted once at generation initialization
  for capability acceptance proof; it should be added to the logging catalog
  alongside the remaining proposed `vr.*` events or folded into the next
  event-catalog update.
- Shared binding schema migration and hard-coded gameplay key reads still
  need task-vr-04 before claiming controller parity.
