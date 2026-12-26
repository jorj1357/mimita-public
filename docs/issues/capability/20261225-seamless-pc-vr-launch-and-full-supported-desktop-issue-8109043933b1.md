# issue-8109043933b1: Seamless PC VR launch and full supported desktop feature parity

## Human report (verbatim, immutable)

> just launch miimta = it works


## Agent suggestion

### 2026-12-25T23:08:46.075Z — quest-vr-parity

Investigation prompt: docs/handoffs/2026-12-25-pc-vr-openxr-agent-prompt.md. Draft target: docs/specs/vr/pc-vr-openxr.md R-VR-PC-01. Start with a supported desktop capability inventory and trace each VR route. Automatic launch when runtime/headset ready, desktop preference and recovery, spatial input, menus/text, creation, multiplayer and developer diagnostics all require paired evidence. Proposed launch and capability events supplement the existing owner events. Presentation/input dependency: issue-c5d14c0342a9. Shared input dependency: issue-22e043046cd0. Keep the issue open until every supported baseline row is proven or the user explicitly accepts a limitation.

## User context

### 2026-12-26T00:10:55.074Z — opencode

<!-- user-context:ctx-4aea103c7a95 -->
Context: `ctx-4aea103c7a95`
Source reference: `ses_d5050603dffeMCJON1RrwaFnqA:msg_2afaf9fbf001udOb7zFFZWPaLq`

```text
Investigate issue-8109043933b1.

Read docs/handoffs/2026-12-25-pc-vr-openxr-agent-prompt.md
and docs/specs/vr/pc-vr-openxr.md.

The end goal is seamless MiMITA PC VR with full supported
desktop functionality, including editing, terminal commands,
settings, multiplayer, logs and live debugging.

Trace existing owners, refine the specification and proof
events, and produce an implementation-ready issue with
ordered tasks and measurable acceptance criteria.
```

## User context

### 2026-12-26T01:45:46.807Z — opencode

<!-- user-context:ctx-a7d9eb0158aa -->
Context: `ctx-a7d9eb0158aa`
Source reference: `ses_d5050603dffeMCJON1RrwaFnqA:msg_2b00682ab001TquGroIWSTQwFj`

````text
Copy this to the other agent.

```text
Continue issue-8109043933b1. Review your previous VR investigation and correct the specification and issue before implementation.

Read:
- docs/specs/vr/pc-vr-openxr.md
- docs/handoffs/2026-12-25-pc-vr-openxr-agent-prompt.md
- The previous investigation report
- The shared input, bindings, renderer and hot-reload contracts

End goal
Launch MiMITA normally and use the entire supported PC experience in VR, including gameplay, creation, editing, settings, multiplayer, terminal, logs, live debugging and hot reload.

Required corrections

1. Full capability parity
Expand the 19-row seed matrix into individual supported desktop capabilities. Each row needs its actual owner, desktop entry point, VR interaction, scenario, expected result and proof requirements. Track incomplete desktop features separately.

2. Seamless end-user experience
OS dialogs and desktop fallback do not automatically count as VR parity. Investigate how users can complete file selection, saving, text entry and other workflows while wearing the headset. Keep unresolved limitations open for user approval.

3. OpenXR lifecycle
Correct the hot-reload design. shouldRender is supplied by the runtime through xrWaitFrame. Do not set it yourself. Specify valid frame-loop behavior during reload, focus loss, session stopping and recovery, including when to omit layers.

4. Performance
Treat the proposed 5-second startup and 1% missed-frame limits as proposed targets. Explain how to measure them on the actual Quest Link hardware. Record baseline, refresh rate, frame timing and GPU selection. Avoid declaring unmeasured targets proven.

5. Shared bindings
Keep one authoritative binding system. Review the proposed vr-binds.json against config/input/binds.json and the existing settings owner. Prefer extending the shared schema. Explain any necessary migration and backward compatibility.

6. Exact proof events
For every proposed event, specify producer, trigger, fields, rate limit, expected counts and falsifier. Separate existing events from proposed events. Include startup, stereo, independent hands, remapping, focus, text entry, debugging, save/reload and parity results.

7. Architecture
Verify resident OpenXR ownership, GL context/thread lifetime, game-generation ABI, single simulation/UI update and per-eye rendering. Check the actual source and OpenXR requirements before finalizing decisions.

Deliverables
- Correct docs/specs/vr/pc-vr-openxr.md.
- Create the detailed capability matrix specification.
- Append corrections to issue-8109043933b1.
- Replace placeholder tasks with dependency-ordered implementation tasks.
- Give each task concrete acceptance, proof events and rollback/failure behavior.
- Update the next-agent prompt and record unresolved decisions.

Work through the repository coordination and spec-first gates. Preserve other agents' files and running processes. Do not start builds or change engine code during this specification correction pass.

Do not claim VR parity from source inspection, ADB, compilation, a desktop mirror or a stereo demo. Full completion requires paired desktop and physical VR evidence for every supported capability, including developer workflows.

Report exactly what changed, what remains uncertain and whether the issue is ready for implementation.
```
````

## Agent discussion and suggestions

### 2026-12-26T01:48:13.371Z — pc-vr-openxr-plan

Message: `msg-72ebd19b40db` (handoff)

Subject: Corrected PC VR specification and issue task for issue-8109043933b1

Continue issue-8109043933b1. Review your previous VR investigation and correct the specification and issue before implementation.

Read:
- docs/specs/vr/pc-vr-openxr.md
- docs/handoffs/2026-12-25-pc-vr-openxr-agent-prompt.md
- The previous investigation report
- The shared input, bindings, renderer and hot-reload contracts

End goal
Launch MiMITA normally and use the entire supported PC experience in VR, including gameplay, creation, editing, settings, multiplayer, terminal, logs, live debugging and hot reload.

Required corrections

1. Full capability parity
Expand the 19-row seed matrix into individual supported desktop capabilities. Each row needs its actual owner, desktop entry point, VR interaction, scenario, expected result and proof requirements. Track incomplete desktop features separately.

2. Seamless end-user experience
OS dialogs and desktop fallback do not automatically count as VR parity. Investigate how users can complete file selection, saving, text entry and other workflows while wearing the headset. Keep unresolved limitations open for user approval.

3. OpenXR lifecycle
Correct the hot-reload design. shouldRender is supplied by the runtime through xrWaitFrame. Do not set it yourself. Specify valid frame-loop behavior during reload, focus loss, session stopping and recovery, including when to omit layers.

4. Performance
Treat the proposed 5-second startup and 1% missed-frame limits as proposed targets. Explain how to measure them on the actual Quest Link hardware. Record baseline, refresh rate, frame timing and GPU selection. Avoid declaring unmeasured targets proven.

5. Shared bindings
Keep one authoritative binding system. Review the proposed vr-binds.json against config/input/binds.json and the existing settings owner. Prefer extending the shared schema. Explain any necessary migration and backward compatibility.

6. Exact proof events
For every proposed event, specify producer, trigger, fields, rate limit, expected counts and falsifier. Separate existing events from proposed events. Include startup, stereo, independent hands, remapping, focus, text entry, debugging, save/reload and parity results.

7. Architecture
Verify resident OpenXR ownership, GL context/thread lifetime, game-generation ABI, single simulation/UI update and per-eye rendering. Check the actual source and OpenXR requirements before finalizing decisions.

Deliverables
- Correct docs/specs/vr/pc-vr-openxr.md.
- Create the detailed capability matrix specification.
- Append corrections to issue-8109043933b1.
- Replace placeholder tasks with dependency-ordered implementation tasks.
- Give each task concrete acceptance, proof events and rollback/failure behavior.
- Update the next-agent prompt and record unresolved decisions.

Work through the repository coordination and spec-first gates. Preserve other agents' files and running processes. Do not start builds or change engine code during this specification correction pass.

Do not claim VR parity from source inspection, ADB, compilation, a desktop mirror or a stereo demo. Full completion requires paired desktop and physical VR evidence for every supported capability, including developer workflows.

Report exactly what changed, what remains uncertain and whether the issue is ready for implementation.

## Agent suggestion

### 2026-12-26T02:46:15.374Z — pc-vr-openxr

Corrected the PC VR specification before implementation (2026-12-26). Updated docs/specs/vr/pc-vr-openxr.md with: runtime-owned shouldRender and explicit xrWaitFrame/xrBeginFrame/xrEndFrame lifecycle for focus, stopping, loss and hot reload; resident OpenXR owner and GL/thread/ABI boundaries; single simulation/UI pass with per-eye render; one authoritative backs-compatible config/input/binds.json schema (separate vr-binds.json withdrawn); proposed performance targets with Quest Link measurement fields; existing-vs-proposed event contract with producer/rate/count/falsifier; unresolved decisions OD-VR-01..09. Created docs/specs/vr/pc-vr-capability-matrix.md with 49 detailed CAP rows and 5 separate INC incomplete desktop rows. Updated the next-agent handoff prompt. Replaced placeholder investigation tasks with dependency-ordered tasks task-vr-01..09. No VR parity is claimed; physical headset/paired proof remains open.

## Attempt

### 2026-12-26T02:52:07.809Z — pc-vr-openxr

Source: build (build-request-e470e6ecbff2:requested)
Hypothesis: Compile and verify PC VR resident OpenXR owner first slice (loader, probe, launch/fallback, vr commands)
Result: unknown
Files: build.py, devscripts/game_build_worker.py, src/host/abi/game-host-abi.h, src/host/abi/vr-capability.h, src/host/vr-openxr.h, src/host/vr-openxr.cpp, src/host/host-runtime.cpp, src/game/game-module.cpp, src/game/vr-bridge-module.h, src/game/vr-bridge-module.cpp, src/terminal/vr-commands.cpp, src/main-systems.cpp, config/vr.json
Build: build-request-e470e6ecbff2 generation=0
Run: 
Next: wait for build approval and publish

## Attempt

### 2026-12-26T03:09:57.786Z — pc-vr-openxr

Source: build (build-request-0b2733a6447e:requested)
Hypothesis: Retry PC VR first slice build after unrelated physics-mini.cpp config.h shadow fix
Result: unknown
Files: build.py, devscripts/game_build_worker.py, src/host/abi/game-host-abi.h, src/host/abi/vr-capability.h, src/host/vr-openxr.h, src/host/vr-openxr.cpp, src/host/host-runtime.cpp, src/game/game-module.cpp, src/game/vr-bridge-module.h, src/game/vr-bridge-module.cpp, src/terminal/vr-commands.cpp, src/main-systems.cpp, config/vr.json
Build: build-request-0b2733a6447e generation=0
Run: 
Next: wait for build approval and publish

## Attempt

### 2026-12-26T03:17:52.768Z — pc-vr-openxr

Source: build (build-request-29a6ce544643:requested)
Hypothesis: Resident EXE build for OpenXR owner (compiles new host/vr-openxr.cpp and host-runtime integration)
Result: unknown
Files: build.py, src/host/abi/game-host-abi.h, src/host/abi/vr-capability.h, src/host/vr-openxr.h, src/host/vr-openxr.cpp, src/host/host-runtime.cpp
Build: build-request-29a6ce544643 generation=0
Run: 
Next: wait for build approval and publish

## Attempt

### 2026-12-26T03:27:18.563Z — pc-vr-openxr

Source: build (build-request-e337041796fc:requested)
Hypothesis: Diagnose VR bridge capability lookup in VR first slice
Result: unknown
Files: src/game/vr-bridge-module.cpp
Build: build-request-e337041796fc generation=0
Run: 
Next: wait for build approval and publish

## Attempt

### 2026-12-26T03:27:56.291Z — pc-vr-openxr

Source: build (build-request-29a6ce544643:superseded)
Hypothesis: build build-request-29a6ce544643 reached superseded
Result: blocked
Build: build-request-29a6ce544643 generation=0
Run: 
Next: read the build postmortem and fix the first cause

## Attempt

### 2026-12-26T03:30:54.692Z — pc-vr-openxr

Source: build (build-request-c77a81ce413c:requested)
Hypothesis: Fix VR capability id collision and verify bridge init/status/preference
Result: unknown
Files: src/host/abi/game-host-abi.h, src/game/vr-bridge-module.cpp
Build: build-request-c77a81ce413c generation=0
Run: 
Next: wait for build approval and publish

## Attempt

### 2026-12-26T03:38:26.479Z — pc-vr-openxr

Source: build (build-request-0f62fee1b898:requested)
Hypothesis: Rebuild EXE with corrected VR launch timing fields
Result: unknown
Files: src/host/vr-openxr.cpp
Build: build-request-0f62fee1b898 generation=0
Run: 
Next: wait for build approval and publish

## Attempt

### 2026-12-26T03:39:15.001Z — pc-vr-openxr

Hypothesis: Resident OpenXR owner first slice: auto launch resolves desktop hmd_unavailable with one launch event, vr preference persists, manual vr 1 emits failure without session transition
Result: pass
Files: src/host/vr-openxr.cpp, src/host/abi/vr-capability.h, src/host/host-runtime.cpp, src/game/vr-bridge-module.cpp, src/terminal/vr-commands.cpp
Build: 2026-12-26T03:35:49.213073Z:3491453fab19dbf718b6254cf651d42242871d97f78537f31a816c1cc6ffcaa8 generation=1598
Run: 20261226_033640
Evidence: logs/2026-12-26/20261226_033640/client-01/events.jsonl
Next: Physical Quest Link headset test for VR entry/stereo, then runtime-owned shouldRender stereo world/UI tasks
Lesson: HostCapabilityId 29 collided with kLogRotationPolicyCapabilityId=29; VR capability moved to 30. Desktop fallback and preference proof only; no stereo/parity claim.

## Agent suggestion

### 2026-12-26T03:39:15.197Z — pc-vr-openxr

First implementation slice published for issue-8109043933b1. Artifacts: EXE build 2026-12-26T03:35:49.213073Z (sha256 3491453f...), game DLL generation 1598 (no-op from 1597). Pinned isolated run 20261226_033640 proved: vr.bridge.init accepted=true id=30 struct_size=56; auto launch emits one vr.launch.resolved desktop hmd_unavailable (xr_result -35) + vr.session.failed stage system_get; vr preference desktop writes profile vr-settings.json and a subsequent pinned run 20261226_033727 emits vr.launch.resolved reason desktop_preference without session.failed; manual vr 1 emits session.failed without session.changed. No headset/stereo/UI/input parity is proven. Known issues: elapsed_since_launch_ms timing field fix queued (host only), vr.bridge.init diagnostic event not yet catalogued, OD-VR-01..09 remain open. Spec/capability matrix/handoff updated; tasks task-vr-01..09 created.

## Attempt

### 2026-12-26T03:40:03.540Z — pc-vr-openxr

Source: build (build-request-0f62fee1b898:superseded)
Hypothesis: build build-request-0f62fee1b898 reached superseded
Result: blocked
Build: build-request-0f62fee1b898 generation=0
Run: 
Next: read the build postmortem and fix the first cause

## Agent suggestion

### 2026-12-26T03:40:10.923Z — pc-vr-openxr

Timing fix verified: artifact 2026-12-26T03:38:38.587791Z sha256 5bba56f3...; pinned run 20261226_033939 has vr.bridge.init accepted=true id=30, vr.launch.resolved desktop hmd_unavailable with elapsed_since_launch_ms=391.96 and probe_ms=0, one vr.session.failed stage system_get xr_result=-35. No headset/stereo/parity claim; remaining tasks task-vr-01..09 open.

## User context

### 2026-12-26T15:49:12.999Z — quest-vr-proof-events

<!-- user-context:ctx-585e6075c540 -->
Context: `ctx-585e6075c540`
Source reference: `quest-vr-proof-events-user-20261226`

```text
so it works with events but not proven like gate 1 but not gate 2 ? 
what events are we lookign for to fire
can u make up like events that would prove 

like down to 
window shows, vr device deteced, vr device model like serial and model name adn  resoluton 
and its liek every tick it has a events thing that its rendering thigns/getting thigns rendered to it

and events for arms doing things and binds etc
or we can just do like 
idk input normalizaiton here
```

## Agent suggestion

### 2026-12-26T15:51:12.549Z — quest-vr-proof-events

Proof design from ctx-585e6075c540 is in docs/specs/vr/pc-vr-openxr.md, Evidence from launch to headset. Gate 1 and Gate 2 are both unrecorded in the current brief. Existing vr.views.submitted currently counts clear frames and increments before xrEndFrame succeeds; add successful submission accounting and actual world draw evidence. Proposed device, swapchain, world, hand and opt-in frame trace events reuse shared input events. Require real paired owner events and visible headset review. Runtime model/serial and physical panel size may be unavailable; never infer them from ADB or swapchain dimensions.

## User context

### 2026-12-26T17:23:17.668Z — quest-vr-launch-handoff

<!-- user-context:ctx-facc2fa57993 -->
Context: `ctx-facc2fa57993`
Source reference: `quest-vr-launch-handoff-user-20261226`

```text
can u mkae aprompt so the strong agent will investiaget and make a good issue that if solved means u can pplug in a VR headset to the pc, open mimita, vr status = show status, vr 1 = game is in VR mode, vr 0 = game in default pc mode 
etc

adn u can exit Vr mode from in VR with like console inputs somehow 
and u can see the game/control it thru the pc too while vr on
```

## Agent suggestion

### 2026-12-26T17:24:28.346Z — quest-vr-launch-handoff

New user requirement ctx-facc2fa57993: one live session must be visible and controllable from the PC while VR continues. vr status reports actual state, vr 1 enters and vr 0 returns to desktop without restart. Provide an in-headset console/menu and text route to exit, with recovery when tracking is lost. Investigate shared input/focus and camera arbitration, live mirror evidence and real PC input while XR remains active. Handoff: docs/handoffs/2026-12-26-vr-desktop-control-investigation-prompt.md.

## User context

### 2026-12-26T18:42:47.430Z — quest-vr-continuation

<!-- user-context:ctx-983bf4554426 -->
Context: `ctx-983bf4554426`
Source reference: `quest-vr-continuation-user-20261226`

```text
So i respond to  this with that? 
this agent done  context wise  so need new agent matbe handoff doc ? from tihs agnet to the next?
```

## Agent suggestion

### 2026-12-26T18:45:09.640Z — quest-vr-continuation

Cold continuation handoff: docs/handoffs/2026-12-26-pc-vr-first-slice-continuation.md. Issue still reports both gates false; historical runs establish desktop fallback and bridge only. Continue ordered tasks with pinned runtime proof, keeping physical headset and human review open.

## User context

### 2026-12-26T18:45:45.337Z — opencode

<!-- user-context:ctx-564bfdeb8506 -->
Context: `ctx-564bfdeb8506`
Source reference: `ses_d4c53ad44ffen7x0M60Z2iqTzk:msg_2b3ac52b70019D1Ac6zEvuUNKv`

```text
Continue issue-8109043933b1.

Read docs/handoffs/2026-12-26-pc-vr-first-slice-continuation.md

Follow its instructions. Continue the existing implementation
through all remaining tasks. Preserve the full VR parity goal.
Do not mark either completion gate passed without actual proof.
```

## Attempt

### 2026-12-26T19:11:57.180Z — opencode-vr

Source: build (build-request-7b942a4717ff:requested)
Hypothesis: PC VR real stereo gameplay, shared controller input, in-headset console UI and PC mirror panel for issue-8109043933b1
Result: unknown
Files: src/host/vr-openxr.cpp,src/host/vr-openxr.h,src/host/abi/vr-capability.h,src/host/host-runtime.cpp,src/game/vr-bridge-module.cpp,src/game/vr-bridge-module.h,src/game/vr-input-adapter.cpp,src/game/vr-input-adapter.h,src/engine/whole-game-entry.cpp,src/engine/engine-tick.cpp,src/engine/engine-tick-render.cpp,src/engine/engine-tick-render.h,src/camera.cpp,src/camera-projection.h,src/input/input-commands.h,src/input/input-commands.cpp,src/input/input-commands-bind.cpp,src/input/input-router.h,src/input/input-router.cpp,src/input/input-poll.cpp,src/devtools/terminal-render.cpp,config/input/binds.json
Build: build-request-7b942a4717ff generation=0
Run: 
Next: wait for build approval and publish

## User context

### 2026-12-26T19:12:08.830Z — opencode

<!-- user-context:ctx-b2156f8cfba5 -->
Context: `ctx-b2156f8cfba5`
Source reference: `ses_d4c3b830affewArOtuzEyU7VdP:msg_2b3c47d86001NoMFUC4T9Cvx4o`

```text
You are a subagent spawned by another session.
You are a read-only build monitor in C:\mimita-v9. Watch build request `build-request-7b942a4717ff` (agent opencode-vr, issue issue-8109043933b1) until it reaches a terminal status (published, failed, cancelled, rejected, or superseded), or 35 minutes elapse. Do not edit files, do not start/stop builds, do not invoke compilers. Use commands such as `python devscripts/agent-coord.py --agent opencode-vr build list --json`, `python devscripts/dev-loop.py --status`, and read `.dev/build-timings/` attempt JSON/logs or `build/game/progress.json`. When terminal, report concisely: request id, final status, build_attempt_id, published game generation and DLL path, compile/link/total seconds, first compile errors with file:line and exact error text (all compile errors, grouped), postmortem path, and current UTC. If failed, inspect build timing JSON/log for the failing translation units and include exact diagnostics.
```

## Attempt

### 2026-12-26T19:17:02.398Z — opencode-vr

Source: build (build-request-f1ecd0078da9:requested)
Hypothesis: Fix missing gui/gui-coord.h include and build post-snapshot VR stereo/input/console changes for issue-8109043933b1
Result: unknown
Files: src/game/vr-input-adapter.cpp,src/game/vr-input-adapter.h,src/host/vr-openxr.cpp,src/host/abi/vr-capability.h,src/input/input-router.cpp
Build: build-request-f1ecd0078da9 generation=0
Run: 
Next: wait for build approval and publish

## User context

### 2026-12-26T19:17:12.311Z — opencode

<!-- user-context:ctx-a569a9779007 -->
Context: `ctx-a569a9779007`
Source reference: `ses_d4c3b830affewArOtuzEyU7VdP:msg_2b3c91eb1001MOy2O3U7zABUNj`

```text
Read-only monitor in C:\mimita-v9. Watch build request `build-request-f1ecd0078da9` (agent opencode-vr, issue issue-8109043933b1) until terminal or 35 minutes elapse. Do not edit or build. Use agent-coord build list/status, dev-loop --status, and .dev/build-timings. When terminal report request status, build_attempt_id, published generation/DLL, compile/link/total seconds, postmortem path, and ALL compile/link errors with file:line and exact text. If failed, include all diagnostics from timing JSON/log.
```
