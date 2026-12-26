# VR proof event design

- Session ID: work-c53ec07ff417
- Owner: quest-vr-proof-events
- Context: ctx-585e6075c540
- Issue: issue-8109043933b1
- Status: Proposed evidence contract only.

# Decision record

- Problem and observed evidence: The first OpenXR slice clears swapchains. Its submission summary cannot establish world rendering or physical display.
- Options considered: Logging every frame by default was rejected because it can overwhelm the journal. Relying on session events was rejected because they cannot prove game content.
- Chosen option: Count work per frame, summarize by default and offer a bounded diagnostic trace.
- Why this option: It separates source sampling, real draw work, successful submission and human observation.
- Falsifiable check: A clear-only frame must fail the world-render scenario even when xrEndFrame succeeds.
- Specification decision: docs/specs/vr/pc-vr-openxr.md, Evidence from launch to headset.

# Validation

Source inspection found the current summary increments before xrEndFrame returns. The proposed contract requires successful submission accounting. Gate 1 and Gate 2 are unrecorded in the current issue brief. No runtime test or code change was performed.

# Exact changes

Prior text at the insertion point

````text
and a capability-by-capability parity inventory replace a stereo-only goal.
Context `ctx-93e866d5e54c`, issue `issue-8109043933b1`.
````

Added at lines 546-632

````text
## Evidence from launch to headset

This is a proposed proof contract for R-VR-PC-01 through R-VR-PC-07.
The first slice currently submits clear frames. A successful submission
cannot establish that the game world was drawn or displayed in the headset.
Use the canonical client journal and correlate events by run, session
generation, XR frame and simulation tick where applicable.

| Stage | Event and status | Proof and trigger |
|---|---|---|
| Window | Existing `renderer.frame-size` and `client.window.focus` | Record framebuffer size, visible/iconified state and focus. These describe the desktop window. A visible flag does not establish headset display. |
| Device | Proposed `vr.device.detected` | Once after successful system lookup and property query. Record runtime name/version, system name, vendor ID, session generation and optional model ID with its source. Report serial only if a supported interface exposes it and diagnostic collection is explicitly enabled. Otherwise record null and the reason. Do not use an ADB serial as an OpenXR identity. |
| Resolution | Proposed `vr.swapchain.ready` | Once per swapchain creation or recreation. Record view index, recommended and maximum image sizes, actual swapchain dimensions, format and sample count. These are render-target sizes. Physical panel resolution remains unknown unless independently reported. |
| World draw | Proposed `vr.render.world` | At the game world draw owner, count completed world passes and draw calls for each eye, with scene and game generation, XR frame and simulation tick. Summarize at 1 Hz. A clear, UI-only panel or skipped pass contributes zero world draws. |
| Submission | Existing `vr.views.submitted` | Count frames only after successful `xrEndFrame` with the intended projection layer. Record eye count, valid flags, skipped reasons and failures. Correlate world-pass counts with the same submitted frames. A successful API call does not prove compositor display. |
| Head and hands | Proposed `vr.pose.sampled` and `vr.hand.applied` | Summarize head and each hand's grip/aim validity and sample counts at 1 Hz. At the actual pose consumer record hand, pose sample ID, transform owner, frame and whether a visible hand or pointer used it. Record draw counts only when geometry was drawn. Invalid tracking must not drive a stale pose. |
| Bindings | Proposed `vr.input.mapped`, existing `input.normalized` and `vr.input.cleared` (proposed) | Follow the shared binding owner from hand/control token and analog value to profile/version, context, action and accepted edge. One press and one release per press/hold/release sequence. Log clears on focus loss and prove no action survives the next tick. |
| Visible result | `vr.capability.checked` (proposed) plus human review | Pair the real desktop and VR scenarios. A headset wearer confirms stereo world, head motion, independent hands and interaction. Record reviewer, run, artifact, journal and observed result for Gate 2. |

OpenXR system properties and view configuration provide runtime-reported
names and recommended image sizes. They do not guarantee a device serial or
physical panel resolution. An optional supported headset-model extension can
provide a model identifier. Record unavailable fields as unknown.

## Frame trace and proof gates

Count work every XR frame in memory. Default journals contain bounded 1 Hz
summaries and state transitions. For a short diagnostic capture, propose an
opt-in `vr.frame.trace` event with one record per XR frame for a capped
capture window. Record frame ID, simulation tick, session/game generation,
`shouldRender`, view validity, per-eye world/UI/clear pass counts, swapchain
acquire/wait/release results, layer count and `xrEndFrame` result. Record
pose sample IDs and input edge IDs when present. Do not include raw text or
continuous raw pose values. Capture limits and overhead require review.

Example sequence for a controlled scene, with illustrative values only

```text
renderer.frame-size     window_visible=true, framebuffer=1280x720
vr.device.detected      system_name=<runtime name>, serial=null
vr.swapchain.ready      view=0, actual=1832x1920
vr.swapchain.ready      view=1, actual=1832x1920
vr.session.changed      starting -> running
vr.render.world         frame=42, eye0_draws=18, eye1_draws=18
vr.frame.trace          frame=42, layers=1, end_frame=XR_SUCCESS
vr.hand.applied         hand=left, pose_sample=17, frame=42
vr.input.mapped         hand=right, token=vr:right:trigger, edge=press
input.normalized        action=<bound action>, context=ui
```

The sequence is a design example, not captured output or prescribed
dimensions. Correlate by IDs rather than journal ordering. A clear-only frame
fails the world-render scenario. A frame with failed submission fails the
submission scenario. A hand pose sample without a consumer does not prove
visible hand movement. A mapped token without an accepted owner action does
not prove a working binding.

Gate 1 requires the approved build and pinned runtime/regression evidence
for the claimed scope plus the recorded technical review. Gate 2 requires a
named human to observe the same artifact/run and record acceptance. The
current no-headset fallback evidence covers its failure path only. Neither
gate is implied by the existence of these event definitions.

### 2026-12-26 — Observable VR proof sequence

The user requested evidence from window and device discovery through world
rendering, hands and bindings. Reuse shared input events and add bounded
diagnostics at the actual owners. Keep physical display acceptance separate
from application submission. Context `ctx-585e6075c540`, issue
`issue-8109043933b1`.

### 2026-12-26 — Specification correction before implementation

Corrected the draft after review feedback (`ctx-a7d9eb0158aa`,
`issue-8109043933b1`): `shouldRender` is runtime-owned from `xrWaitFrame`;
frame lifecycle is explicit for focus, stopping, loss and hot reload; one
shared binding schema replaces a separate `vr-binds.json`; capability parity
is a detailed matrix including OS-dialog workflows and incomplete desktop
features; performance targets are proposed and must be measured on Quest Link;
events distinguish existing from proposed and include producer/rate/count/
falsifier; OpenXR owner/thread/ABI and single-simulation/per-eye rendering
boundaries are explicit. No claim of VR runtime proof exists yet.

Reference the Khronos OpenXR specification at
https://registry.khronos.org/OpenXR/specs/1.1/html/xrspec.html for session
state, `xrWaitFrame`/`shouldRender`, action spaces, view location and graphics
binding requirements.
````
