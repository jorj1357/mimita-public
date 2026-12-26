# Cross-platform, cross-input, and creation-studio support program

Status: proposed 2026-12-04. Owner: unassigned (goal issue
`issue-7630cc571a8f`). Companions:
`docs/architecture/accessibility/accessibility.md`,
`docs/specs/input/input-router.md`, `docs/specs/gui/guiv2.md`,
`docs/specs/networking/networking.md`,
`docs/specs/code-wrapper/code-wrapper.md`,
`docs/specs/distribution/distribution.md`,
`docs/specs/dev-loop/agent-issue-contract.md`,
`docs/specs/dev-loop/planning-ultra-mode.md`.

This is the durable home for the long-running goal. It is a program and
evidence contract, not a claim that any target already works. Implementation
still requires the routed per-subsystem specs.

## Purpose

Make MiMITA gameplay, cross-play, the code editor, and the creation studio work
as one coherent system across Windows, Linux, macOS, iOS, Android, browser,
consoles (PS4, PS5, Xbox), Smart TV, VR, and other input/access methods — and
turn that goal into a stream of issues that a cold agent can execute from
`do issue <id>` alone.

## The magic wand

If a cold agent is woken with only "do issue `<id>`" against a child of this
program, it can: read one brief, reproduce the current state, run the next
discriminating check, make the change, prove the behavior on the named real
target, and leave the matrix and backlog more accurate — with no private chat,
no re-discovery, and no invented platform claims. If it cannot, the issue (or
this spec) is wrong and must be amended.

## Scope

In scope:

- one platform/device/input compatibility matrix with observed, inferred,
  unknown, and blocked status;
- normalized input adapters (keyboard/mouse, gamepad, touch, TV remote, VR,
  browser, console) into the single action owner;
- cross-platform play and protocol/content compatibility;
- code editor and creation studio capability coverage by platform;
- a dependency-ordered backlog of cold-agent-ready implementation issues;
- the long-running agent loop that keeps generating and closing those issues.

Out of scope here:

- claiming or certifying any platform not backed by evidence;
- console SDK procurement, certification accounts, or vendor legal agreements;
- per-subsystem implementation detail already owned by routed specs;
- build scheduling/approval and proof semantics (owned by the dev-loop specs).

## Current verified state (2026-12-04)

Classification: **observed** unless marked. This is inventory, not proof of
product usability.

### Platform and build

- Build is **Windows x64 only** today. `build_toolchain.py` selects MinGW-w64
  `g++.exe` (lines 35-52) and `build.py` links Windows DLLs (`libgcc_s`,
  `libstdc++-6`, `libwinpthread-1`, lines 76-78), uses `windres` (line 1347),
  and compiles with `-march=x86-64-v2` (line 255). No CMake, Android NDK,
  Emscripten, Xcode, or console targets are configured.
- Window and event loop are owned by the resident host: GLFW callbacks are
  installed in `src/host/host-runtime.cpp:2032-2036` and the fallback client in
  `src/main-init.cpp:203-237`.
- Render backend is **OpenGL 3.3 core via GLFW + GLAD**
  (`src/renderer/renderer.cpp:53-75`). No Vulkan/D3D/Metal/GLES path is present.
- A few `#ifdef _WIN32` / `__APPLE__` islands exist (`src/utils/path_utils.cpp`,
  `src/utils/pak-file.cpp`, `src/avatar/avatar-autosave.cpp`,
  `src/devtools/terminal.cpp`, `src/input/gamepad-input.cpp`), but there is no
  portable OS/platform abstraction layer.

### Input

- `InputRouter` is the single hot input owner. Sources are `Host`, `Win32`,
  `Agent`, `Scenario` only (`src/input/input-router.h:15`). Gamepad is a
  separate poller (`src/input/gamepad-input.cpp`); touch, TV remote, VR head,
  and VR hand adapters **do not exist** (no `glfwSetTouch*` anywhere).
- Bindings are `config/input/binds.json` (actions: `walkforward`, `walkback`,
  `walkleft`, `walkright`, `jump`, `dash`, `down_dash`, `freeze`, `crouch`,
  `reload`). Tokens are backend-neutral and already reserve `pad:`, `touch:`,
  and `vr:` prefixes (`docs/specs/input/input-router.md:105`).
- Gamepad capture policy lives in `config/input/gamepad.json` (`focused` vs
  `always`); hardware mappings in `config/input/gamecontrollerdb.txt`.
- The normalized model is already specified in
  `docs/architecture/accessibility/accessibility.md:144-174`: source → action
  frame (carries source, context, action, value/axes, duration/tick, request
  id, accepted/rejected) → context router → shared action owner.
- No touch UI, safe-area handling, on-screen controls, dead-zone/remap UI, or
  controller-only editor navigation exists yet.

### Networking / cross-play

- Transport is UDP plus ICE (`src/network/udp-transport.h`,
  `src/network/ice-transport.h`, `src/game/socket-bridge-module.h`); the host
  owns sockets. Server is authoritative.
- Protocol version owner: `MimitaNet::PROTOCOL_VERSION` in
  `src/host/generated/packet-registry-v1.h:12` (currently 53). Handlers reject
  mismatched versions (e.g. `src/game/server-command-dispatch-module.cpp`).
- `docs/specs/networking/networking.md` already calls for protocol/content
  version checks and rejecting incompatible clients. Cross-play therefore
  depends on a shared protocol version and deterministic shared simulation, not
  on a new transport per platform.

### Editors / studio / scripting

- Map editor: `src/mapeditor/*` (editor, commands, projects). World projects:
  `src/worldproject/*` (store, sha256, edit session).
- A code/script editor is **aspirational**: `docs/specs/creator-tools/meta.md:18`
  lists "code/script editor"; `docs/specs/code-wrapper/code-wrapper.md:67-77`
  describes universal live creation as a long-term ideal. No scripting runtime
  (Lua/Luau/etc.) is present in `src`.
- Creator tools assume desktop keyboard/mouse and desktop file dialogs; no
  touch or controller navigation path is proven.

### Test harness

- Windows behavior is proven through the root dev-loop: isolated runs via
  `python devscripts/dev-loop.py --start-test-run ...`
  (`devscripts/dev-loop.py:8686`), pinned game-DLL generation, per-run
  `events.jsonl`, and multi-client runs. The Python harness is portable in
  principle but the game binary and launch profiles are Windows-specific.

### Existing related issues

- `issue-22e043046cd0` — any-device normalized input (owner `context-bus`,
  tasks: gamepad, touch, TV remote, device parity proof).
- `issue-7630cc571a8f` — this program's goal issue.
- `issue-3fa886e967d7` — focused mobile touch controls.

## Desired behavior

A player or creator on a supported target can:

1. launch or join an agreed mode on a build published for that target;
2. perform the mode's actions with that target's supported input methods, all
   entering the same canonical action owner;
3. play with users on other supported targets, over the same protocol, at the
   same simulation rules;
4. open the code editor / studio and create, edit, save, load, run, and share
   using that target's input and storage;
5. see unsupported combinations fail with a clear reason instead of appearing
   to work.

Every claim names the exact OS/device/browser/console/VR/TV class, version,
input method, protocol version, generation, run, and journal.

## Platform matrix (first artifact)

Artifact path: `docs/specs/cross-platform/platform-support-matrix.md`
(created and maintained by the matrix issue, not by this program spec).

Each row must carry these columns:

| Column | Meaning |
|---|---|
| `target_id` | canonical id (e.g. `windows-x64`, `android-arm64`, `browser-chromium`, `ps5`, `visionos`) |
| `family` | desktop / mobile / browser / console / tv / vr |
| `arch` | cpu / runtime |
| `build_artifact` | exact exe/dll/wasm/apk/package + hash |
| `toolchain` | compiler/SDK + version |
| `render_backend` | OpenGL/GLES/WebGL/etc. |
| `input_methods` | keyboard/mouse/gamepad/touch/remote/VR/… |
| `network_protocol` | `MimitaNet::PROTOCOL_VERSION` |
| `editor_workspaces` | which creator tools open/run |
| `status` | `observed_working` / `observed_broken` / `inferred` / `unknown` / `blocked_external` |
| `evidence` | run id, generation, journal path, or exact missing-access note |
| `blockers` | SDK/hardware/account/cert requirement |

Rule: a row is `observed_*` only with a pinned run and journal. Everything else
is `inferred`, `unknown`, or `blocked_external`; **never** silently promoted.

## Feasibility tiers (hypothesis, not promise)

| Tier | Targets | Why | First check |
|---|---|---|---|
| T0 | Windows x64 | builds and runs today | keep as baseline; document exact versions |
| T1 | Linux x64, macOS (arm64/x64) | same C++/OpenGL/GLFW family; needs portable build + OS adapters | build spike, then native run |
| T1 | Browser (Chromium/Firefox/Safari) | needs Emscripten/WASM + WebGL2 + HTML5 input adapters | minimal WASM boot spike |
| T1 | Android (arm64) | NDK + GLES + touch; needs platform adapters | boot + touch spike on device |
| T2 | iOS/iPadOS, Smart TV (Tizen/webOS), PC VR / standalone VR | needs platform toolchains, store/remote policies, OpenXR, physical hardware | device/SDK availability check first |
| T3 | PS4, PS5, Xbox | vendor SDK, devkit, certification, legal agreement | `blocked_external` until access exists |

A T1 target is still not promised; it is the next cheapest evidence to buy.

## Testing method by target

- **Windows (today):** root dev-loop isolated run pinned to a game-DLL
  generation; assert required/forbidden `events.jsonl` events; multi-client
  runs for cross-play; `devscripts/measure-events.py` for persisted numbers.
- **Linux/macOS:** build with the same source; run the native binary and the
  same Python dev-loop harness; capture per-run journal. If the harness cannot
  launch a non-Windows binary, add a platform-agnostic launcher before claiming
  proof.
- **Browser:** Emscripten/WASM build served locally; test Chromium, Firefox,
  and Safari; drive with Playwright for deterministic input and read the
  in-page event log; verify WebGL2, gamepad API, touch/pointer, and cross-play
  against a native server.
- **iOS/Android:** platform toolchain build; test on at least one physical
  device and one emulator; capture device logs plus the in-game journal; touch
  contacts must reach the shared action owner.
- **Consoles:** only with a licensed devkit and SDK; otherwise the row stays
  `blocked_external` with the exact missing access. Do not simulate a console
  and call it working.
- **Smart TV:** test on a real device or vendor emulator; D-pad/remote actions
  and text input must work without a pointer; capture logs.
- **VR:** OpenXR runtime on a real headset; capture head/hand poses and the
  action trace; verify comfort/scale settings and no pointer-only paths.
- **Cross-play pairs:** any claimed pair must record both endpoints' run IDs,
  protocol versions, session/map identity, and a shared gameplay event (e.g. a
  hit, goal, or chat) appearing in both journals.

## The long-running goal loop (agent protocol)

The goal issue `issue-7630cc571a8f` is owned by whichever agent claims it. Each
activation:

1. `agent-coord.py begin --agent <a> --issue issue-7630cc571a8f` and `sync`.
2. Read `docs/specs/cross-platform/platform-support-matrix.md` and the goal
   discussion. Pick the highest-value `unknown`/`inferred` cell or the next
   dependency in the backlog.
3. If the next step needs missing facts, create and run one **bounded
   feasibility spike issue** (timeboxed, read-only or isolated-run only).
   Never edit source in a planning activation.
4. For implementation, create a child issue that passes the cold-agent contract
   below; at minimum it must pass
   `python devscripts/agent-coord.py issue readiness <id>` and
   `issue brief <id> --prompt`.
5. Update the matrix row when evidence exists; label source/build/runtime/human
   separately.
6. Record what failed in the issue attempt ledger; feed failures into future
   briefs (`docs/specs/dev-loop/agent-issue-contract.md`).
7. Never close the goal while a required target is unproven or is not
   explicitly `deferred` with a recorded reason and owner.

Budget rule: one target family and one input/network/editor slice at a time.
Stop a spike that cannot reach a real device/SDK and mark the row
`blocked_external` instead of widening scope.

## Cold-agent child-issue contract

A child issue of this program is only "100% implementable" when its brief
contains all of:

1. **Title, summary, verbatim human quote** (or linked quote), and the parent
   goal id.
2. **Target** — exact target id, OS/device/browser/console/VR/TV version, arch,
   and input method.
3. **Current state** — pinned generation/exe hash/run/journal, or an explicit
   `unknown` with the first missing fact.
4. **Expected behavior** — observable, per target, not code intent.
5. **Reproduction** — exact commands, launch profile/mode/map, steps, expected
   vs actual, and the first wrong step in the input-to-output chain.
6. **Owners/paths** — files and specs, with the existing owner reused.
7. **Acceptance** — machine-checkable predicates and numeric targets.
8. **Proof expectation** — exact run command, target hardware, required good
   and bad events, and the artifact/journal to keep.
9. **Dependencies** — prerequisite issues/targets and whether they are open.
10. **Risk and rollback** — shared-authority, protocol, store/cert, hardware.
11. **One next discriminating check** and a do-not-retry list.

If a field cannot be filled, the issue stays `needs_clarification` with the
specific missing access, never a fake completion.

## Dependency-ordered workstreams

1. **Platform foundation** — portable build targets; OS abstraction for
   window/input/filesystem/logging; GLES/WebGL render path; a platform-agnostic
   test launcher. Blocks every port.
2. **Input normalization** — touch, TV remote, VR head/hand adapters into
   `InputRouter`; remap/dead-zone/safe-area UI; controller navigation for every
   creator workspace. Owned with `issue-22e043046cd0` and
   `issue-3fa886e967d7`.
3. **Cross-play** — protocol/content compatibility, deterministic simulation,
   session identity, per-platform endpoint, paired-client proof, bad-connection
   matrix.
4. **Editor/studio** — map/world editor, script/code editor, file I/O, export,
   touch/controller navigation, constrained-device degradation.
5. **Per-target ports** — Linux, macOS, browser, Android, iOS, Smart TV, VR.
6. **Console ports** — external SDK gated; remain `blocked_external` until
   access is real.

## Evidence contract

Good events:

| Event | Proves |
|---|---|
| `platform.matrix.row.updated` with `status`, `evidence` | the matrix reflects real evidence |
| `input.adapter.registered` with `source` | a new input source reached the router |
| `input.action.dispatched` with `source`, `action`, `context` | touch/remote/VR reached the canonical action |
| `net.protocol.accepted` with both `protocolVersion`s | endpoints agreed |
| `net.session.crossplay.joined` with `targets` | a cross-play pair exists |
| `editor.workspace.opened` with `target`, `input` | the studio works on that target |
| `issue.brief.cold_ready` | an issue is cold-agent ready |

Bad events:

| Event | Means |
|---|---|
| `platform.matrix.row.claimed_without_evidence` | a platform claim is unproven |
| `input.adapter.bypass` | a device path skipped the canonical action owner |
| `net.protocol.mismatch_unhandled` | an incompatible client was not rejected clearly |
| `editor.workspace.pointer_only` | a creator workflow needs a mouse |
| `issue.brief.missing_field` | the issue is not cold-ready |

Accuracy indicators: every `observed_*` matrix row has a run id and journal;
every claimed cross-play pair has both endpoint journals; every closed behavior
issue has a verified proof or a reasoned exemption; zero rows promoted to
`observed` without a run.

## Acceptance

- The matrix artifact exists, is versioned, and every requested target has a
  row with a status and an explicit blocker or evidence.
- Each target family has at least one cold-ready child issue (or a documented
  `blocked_external` reason).
- `issue readiness` and `issue brief --prompt` pass for every implementation
  child.
- At least one real cross-play pair and one real touch input path are proven on
  hardware with journals, before any "works on all platforms" claim.
- The goal issue never closes while required coverage is unproven or deferred
  with a reason.

## Decision log

| Date | Decision | Rationale | Context |
|---|---|---|---|
| 2026-12-04 | Treat the request as a long-running program that generates cold-ready child issues, not a one-shot feature | user asked for a goal an agent can pursue for a long time and "do (issue ID)" completion | `ctx-29bcf8b799cf`, `issue-7630cc571a8f` |
| 2026-12-04 | Keep the platform matrix as a separate artifact with explicit observed/inferred/unknown/blocked status | prevents blanket all-platform claims; makes progress measurable | `issue-7630cc571a8f` |
| 2026-12-04 | Reuse the existing `InputRouter` and `issue-22e043046cd0` owners instead of a new input system | one action owner, no duplicate gameplay authority | `docs/specs/input/input-router.md` |
| 2026-12-04 | Console support stays `blocked_external` until a licensed SDK/devkit exists | cannot be tested or certified otherwise | `issue-7630cc571a8f` |
| 2026-12-25 | Prefer PC VR first for the Quest 3S feasibility work | Reuse the Windows renderer and simulation for the first headset prototype; standalone remains a separate Android port | `ctx-ded227ee8aa5` |

## Open decisions

1. Which T1 target is first after Windows — Linux, browser (WASM), or Android?
   Resolve by cheapest evidence and player value; the matrix issue proposes.
2. Does the studio ship as the same binary/package on every target, or a
   tiered subset? Resolve after browser/Android boot spikes.
3. Is the first scripting runtime Luau (per `docs/specs/mods/luau-scripting.md`,
   human-gated) or a smaller binding? Resolve before code-editor
   implementation.
4. Which console generation is targeted first, and is certification in scope?
   Human decision; keep `blocked_external` until answered.

## Related documents

- `docs/architecture/accessibility/accessibility.md`
- `docs/specs/input/input-router.md`
- `docs/specs/input/host-window-capability.md`
- `docs/specs/gui/guiv2.md`
- `docs/specs/networking/networking.md`
- `docs/specs/networking/session-lifecycle.md`
- `docs/specs/code-wrapper/code-wrapper.md`
- `docs/specs/creator-tools/meta.md`
- `docs/specs/creators/*`
- `docs/specs/distribution/distribution.md`
- `docs/specs/dev-loop/agent-issue-contract.md`
- `docs/specs/dev-loop/planning-ultra-mode.md`
- `docs/workflows/issue-intake-and-triage.md`

## Device testing and release dashboard proposal — 2026-12-20

Status: proposed. This extends the existing platform matrix and dev-loop proof
workflow. It grants no new build authority or vendor access.

Expose a Devices view in the dev-loop dashboard. Select a platform, available
runner, pinned artifact and scenario. Show the queued/running result, logs,
screenshots, device model, OS, architecture, artifact hash and run ID. Distinguish
build success, simulator success and physical-device success. An unavailable
SDK, device or permission remains blocked. Store results in the existing
platform matrix with links to evidence.

Use platform runners to execute approved jobs. Desktop runners can be local or
hosted. macOS and Apple builds require an appropriate Mac runner. Mobile
simulators cover UI and logic, while physical devices cover graphics, touch,
performance and device services. Headset tracking and comfort need real
headsets. Console testing needs authorized SDKs and supported dev hardware.
Keep restricted SDKs, signing credentials and device access outside public builds.
Use the existing root build authority for repository builds and record external
runner results without treating them as local dev-loop runtime proof.

Publish a verified artifact per platform from one source revision. Use direct
updates for supported desktop installs and each platform's approved store or
distribution channel where required. A Windows signature does not sign other
platforms. Track release availability and protocol compatibility per target.
Roll out to testers first and keep a known-good release available where the
provider permits rollback. Never claim an update is available before its
platform has published it.

Decision log, 2026-12-20. Proposed reuse of the platform matrix and dev-loop
dashboard for device runs. This avoids a second evidence ledger. Start with
Windows and Linux, then a hosted Mac build and physical mobile/VR tests as
access permits. Vendor console access remains an external dependency. Evidence
is a pinned run per target with matching build identity and scenario results.

Reference workflows include [Roblox release management](https://create.roblox.com/docs/projects/update-games),
[Godot console exports](https://docs.godotengine.org/en/4.5/tutorials/platform/consoles.html),
and [Unreal build operations](https://dev.epicgames.com/documentation/en-us/unreal-engine/build-operations-cooking-packaging-deploying-and-running-projects-in-unreal-engine).
Microsoft's [Artifact Signing guidance](https://learn.microsoft.com/windows/apps/package-and-deploy/code-signing-options)
notes that signing does not guarantee immediate SmartScreen reputation.
Apple's [device testing guidance](https://developer.apple.com/documentation/xcode/running-your-app-on-simulated-or-physical-devices)
distinguishes simulation from physical hardware. Google documents the
[migration from Firebase Test Lab](https://firebase.google.com/docs/test-lab/migrate-faq).
