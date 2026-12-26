# PC VR OpenXR draft and agent handoff

- Session ID: work-1a818c5799ae
- Owner: quest-vr-spec
- Context: ctx-94ff280c9e0d
- Issue: issue-c5d14c0342a9
- Status: Draft documentation and planning only. No VR implementation or hardware proof.

# Decision record

- Problem and observed evidence: The shared input spec lists VR sources as future work. The platform matrix has no OpenXR runtime target. The user wants head-driven view, independent hands and bindable controls.
- Options considered: Extending only the generic input issue was rejected because session and stereo presentation need separate ownership. A second input router was rejected because it would duplicate action and context ownership.
- Chosen option: Draft a PC VR presentation contract linked to the shared input issue.
- Why this option: It preserves the existing input and binding owners and gives the next agent a specific proof contract.
- Falsifiable check: A pinned headset run must show stereo presentation, independent tracked hands, remapped input, safe exit and working desktop input.
- Specification decision: docs/specs/vr/pc-vr-openxr.md, R-VR-PC-01 and Decision log.

# Review and validation

- docs/skills/spec-behavior-review-v1.md: source and spec review found a future VR input slot and no OpenXR session owner. Hardware support and runtime behavior remain unverified.
- No engine, config or build changes. No runtime proof or human acceptance claimed.
- Coordination created the issue and linked the generic input issue. Three ordered review tasks were recorded.

# Exact changes

New files had no prior text. The additions are quoted verbatim below. The coordination tool maintains the issue records.

## docs/specs/vr/pc-vr-openxr.md:1-206

````text
# PC VR with OpenXR

Status: DRAFT — for owner review. No implementation is authorized by this draft.

## Purpose and scope

MiMITA on Windows can enter and leave immersive PC VR through a compatible
OpenXR runtime and Quest Link. The same game, simulation, settings and action
owners serve desktop and VR. Head motion controls the stereo view, each hand
has an independent pose, and controller controls can be rebound in settings.
Standalone Android packaging is a separate target.

Tracking and presentation do not grant authority over server simulation.
The desktop path must remain usable without a runtime or connected headset.
The existing input contract is in `docs/specs/input/input-router.md`.
Tracking issue: `issue-c5d14c0342a9`. Shared input issue:
`issue-22e043046cd0`.

## Evidence contract

All VR event names below are proposed. Register accepted names and fields in the
logging catalog before implementation. Use the canonical client journal and
bounded summaries or state transitions. Include run, frame, session generation
and active mode where applicable. Never log raw tracking continuously.

| Event | Required fields and proof |
|---|---|
| `vr.session.changed` | previous, next, reason, runtime, graphics binding; shows entry, focus, exit and fallback |
| `vr.views.submitted` | frame range, view count, valid flags, predicted display time, submitted and skipped counts; shows stereo submission |
| `vr.pose.sampled` | hand or head, space, time, validity, tracked flags, bounded pose summary; independent left/right and head samples |
| `vr.input.mapped` | source, hand, token, value, context, action, binding version, frame and tick; shows a remapped control reaching the shared owner |
| `vr.input.cleared` | hand/source, reason and released actions; shows focus loss or disconnect clearing held state |
| `vr.session.failed` | stage, OpenXR result, reason and fallback state; expected only on a tested failure path |
| `vr.pose.rejected` | source, invalid flags or time, reason; expected only when tracking is unavailable |
| `vr.input.duplicate` | source, action, frame/tick; must remain zero during normal operation |

Use `input.normalized` and `camera.look-input` where applicable to correlate
with the existing input owner. A submitted frame alone does not prove the
headset displayed it. Proof also requires a visible headset pass.

### Event triggers and proof counts

- Emit `vr.session.changed` once per state transition. Report rejected requests
  with `vr.session.failed` and their reason. An enter/exit test must reach
  running and desktop.
- Aggregate `vr.views.submitted` once per second while running. Count actual
  submitted views and skipped frames. A stereo test needs two valid views per
  rendered frame and a positive submitted-frame count.
- Aggregate `vr.pose.sampled` once per second per active source. Include
  sample count and validity counts. Moving each hand independently must change
  that hand's sample while the other remains independent.
- Emit `vr.input.mapped` on action edges and in bounded analog summaries.
  A press/hold/release test requires one press and one release for the selected
  hand and action. Remapping must change the action in the next active profile.
- Emit `vr.input.cleared` once when held input is cleared. A focus-loss test
  must show no held action after the clear and no phantom press on reconnect.
- Emit failure events on state changes with a rate-limited repeat count.
  A no-runtime test must identify the failed stage and retain desktop input.
  Any `vr.input.duplicate` in the normal path fails the corresponding case.

### R-VR-PC-01 — Shared input and stereo presentation

| Status | Applies | Owner | Supersedes | Last reviewed |
|---|---|---|---|---|
| draft | Windows PC VR | renderer presentation owner and `InputRouter` | - | 2026-12-25 |

Numbers: proposed profile fields for trigger press and release thresholds and
pose comparison tolerances are described below. Confirm schema names in review.

Good events: `vr.session.changed`, `vr.views.submitted`, `vr.pose.sampled`,
`vr.input.mapped` and `vr.input.cleared` with the fields in the evidence table.

Bad events: `vr.session.failed` and `vr.pose.rejected` identify expected
failure paths. `vr.input.duplicate` is zero in normal operation.

Falsifier: a valid headset view fails to reach the display, a hand drives
the other hand's pose, a remapped control reaches the wrong action, or
desktop input fails after leaving VR.

## Existing owners and boundaries

- `src/renderer/renderer.cpp` creates the GLFW OpenGL context and swaps desktop
  buffers. Keep its desktop ownership intact.
- `src/camera.cpp` owns desktop view and projection. Stereo needs runtime
  per-view poses and FOVs while sharing the game-to-world transform.
- `src/input/input-router.h/.cpp` owns normalized input. Extend it with
  independent head and hand sources and route actions to existing consumers.
- `config/input/binds.json` and the binding settings contract own remapping.
  Review `docs/specs/binds/binds.md` for schema and UI ownership.
- `docs/specs/cross-platform/platform-support-matrix.md` records evidence
  status. The current source inventory has no OpenXR session owner.

## Session and presentation

The terminal accepts `vr 1` to request entry and `vr 0` to request exit.
Repeated requests for the current state are harmless. Report the current state
and a specific reason when entry fails. The desktop remains usable after any
failure or exit. No headset, no runtime, unsupported graphics binding and
session loss are distinct outcomes.

The presentation owner checks runtime extensions and graphics requirements
before creating the session. The OpenGL path requires
`XR_KHR_opengl_enable` and a compatible Win32 context and GPU. If unavailable,
report the limitation and retain desktop mode. Any alternate graphics backend
requires a reviewed decision.

The owner follows OpenXR session state and frame ordering. At predicted display
time, locate views, acquire and wait for swapchain images, render each view
with its runtime pose and asymmetric FOV, release images, and submit the
projection layer. Honor `shouldRender` and invalid view flags. End frames
correctly when no layer is submitted. Stop and destroy resources in dependency
order on exit or loss. Keep render-thread ownership explicit across hot reload.

The world origin and tracking origin have one documented transform. Apply
that transform consistently to both eyes and hands. Recenter changes the
tracking origin without moving authoritative game state. Do not apply mouse
look and head rotation twice. Desktop mode retains existing camera behavior.

## Input and binding contract

Each frame samples OpenXR actions after synchronization. Locate each hand's
grip and aim spaces at the same predicted time and in the same reference space
as the views. Grip describes the held pose and aim describes a pointing ray.
Left and right remain independently addressable. Preserve validity and
tracking flags. Never substitute the other hand or a stale pose for invalid
tracking.

The adapter emits normalized tokens for each hand's trigger, grip, stick and
buttons when the runtime exposes them. Preserve analog values in [0, 1] for
triggers and grips and signed stick axes in [-1, 1]. Use configured thresholds
and hysteresis for digital edges. A held control produces one press and one
release. Inactive actions, focus loss and disconnection clear held state.
Reconnect requires a neutral sample before a fresh press can activate.

Bindings select a hand and control and map it to an existing named action in
the active context. Settings show the effective binding, support remapping
and reset, and surface conflicts. Invalid profiles retain the last valid
mapping. Persist through the shared binding owner. Runtime interaction profiles
and user bindings may constrain availability, which must be shown explicitly.
Pointer rays drive the existing UI pointer owner in UI contexts. Terminal,
text entry, menus and editor contexts retain their established priority.
Gameplay receives only actions allowed by the active context. Server input
uses existing authoritative action and tick paths.

## Numbers and timing

Proposed defaults for review are trigger press 0.55 and release 0.45.
Expose them in the shared input profile and validate 0 <= release < press <= 1.
Sample once per XR frame and consume each action edge at most once per fixed
tick. Preserve edges across frames with no tick. One frame's repeated tick
consumption must not duplicate an edge. Use runtime predicted time for poses.

Measure pose transform agreement against the same sample with proposed
tolerance 0.001 m and 0.1 degrees. Compare actual and predicted frame intervals
with the runtime's reported cadence and report p50, p95 and missed frames.
Select a performance budget from measured headset refresh and scene cost.
Bound logs and avoid per-frame file access, allocations and extra input locks.

## Failure behavior

Invalid pose flags suppress the affected pose and pointer. Invalid view data
suppresses the layer for that frame. Loss of focus releases held actions.
Session loss returns to desktop with a reason and permits a deliberate retry.
An unsupported binding remains unbound and is visible in settings. Report
bad values and duplicate edges through bounded diagnostics.

## Acceptance and migration

1. Review OpenXR graphics support on the actual Quest Link runtime and pin the
   build, GPU, runtime version and run identity.
2. Prove entry, stereo submission, head movement and exit on the headset.
3. Prove independent hand poses, pointer behavior, trigger analog values and
   remapping through the shared owner. Verify focus loss and reconnect.
4. Exercise menu and terminal context isolation, invalid configuration and
   session failure. Verify desktop launch and input with VR disabled.
5. Attach journals, frame timing, visible observations and remaining gaps to
   the issue. Component checks establish math and schema behavior only.

## History and open decisions

No VR implementation or headset presentation has been verified. The prior
ADB authorization proves USB debugging access only. The Windows runtime's
OpenGL support, available controller profiles, final thresholds and performance
budget need review on the target hardware. No prior VR regression is established.

## Review checklist

- Confirm the presentation owner and thread lifetime with the renderer owner.
- Confirm binding schema, action edge timing and context priority with input owners.
- Check the canonical event catalog and event rate limits.
- Review desktop regression, failure paths and hardware proof with the owner.

## Decision log

### 2026-12-25 — PC VR and shared input

The user requested head-driven view, independent hands and bindable triggers.
Reuse the shared input and binding owners and add PC OpenXR presentation.
This keeps device sampling separate from game action semantics and preserves
desktop behavior. The proposed terminal interface is `vr 1` and `vr 0`.
The detailed event names and numeric defaults remain draft for owner review.
Context `ctx-94ff280c9e0d`, issue `issue-c5d14c0342a9`.

Reference the Khronos OpenXR specification at
https://registry.khronos.org/OpenXR/specs/1.1/html/xrspec.html for action
spaces, view location and graphics binding requirements.
````

## docs/handoffs/2026-12-25-pc-vr-openxr-agent-prompt.md:1-36

````text
# PC VR OpenXR agent prompt

Continue `issue-c5d14c0342a9` in the shared MiMITA checkout. Read
`AGENTS.md`, `docs/ROUTER.md`, the issue brief with `--cold` and
`--prompt`, `docs/specs/vr/pc-vr-openxr.md`, and
`docs/specs/input/input-router.md`. Read the binding, renderer, camera,
cross-platform, logging and hot-reload contracts selected by the router.
The generic input issue is `issue-22e043046cd0`.

Your first task is to review and make the draft precise enough for a cold
implementation agent. Trace the actual command registration, render thread,
camera transforms, input sampling, binding persistence and fixed-tick action
consumers. Record exact paths, functions and current evidence. Inspect the
OpenXR runtime and graphics binding requirements against the target PC.
Separate verified facts from assumptions and unresolved hardware questions.

Refine the spec's rule IDs, event fields, timing, numeric tolerances, failure
states and ownership. Resolve overlapping claims with the existing input
contract. Give each proposed event its producer, trigger, rate limit, fields,
expected counts and a falsifier. Include independent left/right grip and aim
poses, analog trigger remapping, context priority, lost tracking, focus loss,
reconnect, recenter, repeated entry/exit and failed startup.

Update the issue with ordered tasks and dependencies. Start with a minimal
stereo scene on Quest Link, then connect the existing world and input owner,
then settings and desktop regression. State what each task proves and what
remains unproven. Pin executable hash, DLL generation, runtime, GPU, headset,
profile, run ID and journals. Require visible headset observation and a real
controller pass for VR acceptance. Record blocked hardware honestly.

Use the root dev-loop and approved build train for any later implementation.
Follow coordination and spec-first gates. Keep the existing desktop path
working without a runtime. Do not change standalone Android scope here.
Record unresolved product decisions in the spec and issue. Review the draft
with the relevant owners before implementation. Append evidence and rejected
approaches to the issue, then prepare the next cold handoff if work remains.
````

## docs/issues/capability/20261225-pc-vr-presentation-and-bindable-openxr-input-for-issue-c5d14c0342a9.md:1-12

````text
# issue-c5d14c0342a9: PC VR presentation and bindable OpenXR input for Quest Link

## Human report (verbatim, immutable)

> But then we just would kind of expand the input normalization like camera look around would be like the VR or whatever. Your left and right hands would be like how you aim stuff. And then like the triggers, you could bind it stuff.


## Agent suggestion

### 2026-12-25T22:35:21.765Z — quest-vr-spec

Draft R-VR-PC-01 is in docs/specs/vr/pc-vr-openxr.md. Cold prompt: docs/handoffs/2026-12-25-pc-vr-openxr-agent-prompt.md. Proposed proof: session transitions, valid stereo submissions, independent head/hand poses, remapped trigger edges, focus clearing and desktop fallback. Events are proposed and require catalog review. The existing InputRouter owns normalized actions; OpenXR owns session and view presentation. Next agent should trace actual functions, refine event fields and budgets, review owners and build ordered tasks before implementation. No headset rendering or OpenXR runtime proof exists.
````

## docs/specs/input/input-router.md:569-583

Prior text at the insertion point

```text
- Pointer-lock and focus transitions reset the cursor baseline, so no delta is
  carried across a warp, lock change, or alt-tab.
```

Added

```text
## Decision log — PC VR input extension

### 2026-12-25 — Reuse the shared input owner for PC VR

Decision: head pose drives the stereo view, each hand has independent pose
and bindable controls, and the existing InputRouter and binding owners remain
authoritative. The PC VR presentation contract is drafted in
`docs/specs/vr/pc-vr-openxr.md` under R-VR-PC-01.

Rationale: one input owner preserves context routing and settings across
desktop and VR. OpenXR session and stereo presentation need a separate
presentation owner. Event names and thresholds remain subject to review.

Context: `ctx-94ff280c9e0d`, `issue-c5d14c0342a9`,
`issue-22e043046cd0`.
```

The changelog itself is new. Existing issue suggestions were appended through the coordinator.
