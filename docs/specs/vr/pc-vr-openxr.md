# PC VR with OpenXR

Status: DRAFT — corrected specification for owner review. No implementation is
authorized by a draft rule until the owning tasks and reviews are recorded on
`issue-8109043933b1`. Detailed capability rows live in
`docs/specs/vr/pc-vr-capability-matrix.md`.

## Purpose and scope

Launching MiMITA on Windows enters an immersive PC VR session automatically
when a compatible OpenXR runtime and headset are ready. The user can play,
create, configure, inspect and debug every capability available in the
corresponding supported desktop build. Head motion controls the stereo view,
each hand has an independent pose, and controller controls can be rebound in
settings. The same game, simulation, settings and action owners serve both
presentations. Standalone Android packaging is a separate target.

Tracking and presentation do not grant authority over server simulation. The
desktop path must remain usable without a runtime or connected headset. The
existing input contract is in `docs/specs/input/input-router.md`. Full parity
goal: `issue-8109043933b1`. Presentation and input work:
`issue-c5d14c0342a9`. Shared input issue: `issue-22e043046cd0`.

Parity means the same outcome through the same owner, not merely a desktop
mirror. A row is proven only when the same scenario passes in desktop and
physical VR with matching results and saved state. Unproven rows stay open.
Incomplete desktop features are tracked separately and are not VR failures.

## Existing owners and boundaries

- `src/renderer/renderer.cpp` creates the GLFW OpenGL context and swaps desktop
  buffers. It is resident host code and keeps desktop window/context ownership.
- `src/host/host-runtime.cpp` (`renderDeviceAcquire`, `driveFrame`,
  `dispatchQueuedInput`) owns resident frame driving and input delivery.
- `src/main.cpp` and `src/engine/whole-game-entry.cpp` own launch and the
  tick/render halves (`tickWholeGame`, `renderWholeGame`).
- `src/camera.h/.cpp` and `src/engine/engine-tick-camera.cpp` own the single
  gameplay camera and camera modes. Stereo views need runtime per-view poses
  and FOVs while sharing the game-to-world transform.
- `src/engine/engine-tick-render.cpp` owns world/shadow/actor/PostFX drawing;
  `src/engine/engine-tick-ui.cpp` and `src/gui/ui-system.*` own 2D UI drawing;
  `src/gui/ui-input-ownership.*`, `ui-text-input.*` and `ui-window.cpp` own
  pointer hit regions and text editing.
- `src/input/input-router.h/.cpp`, `src/input/input-commands.*`,
  `src/input/input-poll.cpp` and `src/game/game-input-module.cpp` own local
  input normalization and dispatch. `InputRouter` owns raw host/mouse/cursor
  state; `InputCommandSystem` owns named action states loaded from
  `config/input/binds.json`; `handleGameInputEvent` dispatches resident events.
  Gameplay still contains some hard-coded `InputRouter::keyDown(...)` reads;
  VR parity must route them through the shared named-action owner rather than
  add a second input path.
- `config/input/binds.json` and the `input.bind`/`input.save`/`input.load`
  owners plus Settings own remapping. There is one authoritative binding store;
  VR bindings extend this schema rather than create `vr-binds.json`.
- `src/devtools/terminal*.cpp` and `src/terminal/*` own the console and commands.
- `src/debug/structured-log.*`, `config/debuglogger.json` and
  `docs/specs/debug-logging/debug-logging.md` own the canonical journal.
- `src/hot-reload/module-host.*` and `src/host/host-runtime.cpp` own generation
  swaps. `config/source-owners.json` marks renderer, logger and host as
  resident and ordinary game code as hot.

## OpenXR ownership and lifecycle

### R-VR-PC-01 — Resident OpenXR owner and graphics lifetime

| Status | Applies | Owner | Supersedes | Last reviewed |
|---|---|---|---|---|
| draft | Windows PC VR | resident host OpenXR owner (new `src/host/vr-openxr.*`), `src/renderer/renderer.cpp`, `src/host/host-runtime.cpp` | - | 2026-12-26 |

The OpenXR instance, system, session, reference space, action sets, action
spaces and swapchains are owned by a **resident** host module and survive
game-DLL generation swaps. Game code does not own XR handles or call XR
functions. A versioned POD capability in `src/host/abi/` exposes per-frame
views, poses, raw controls, session state and a render callback to the active
generation; callback pointers are invalidated before generation quiesce.

All OpenXR calls that use the graphics binding, swapchains, views or frame
loop run on the GL-context/owner thread (the resident render thread). No XR
or GL call is made from a worker thread. The desktop GLFW window and its GL
context remain owned by `renderer.cpp`; creating XR graphics-bound resources
happens only after `renderDeviceAcquire` has made that context current.

On Windows the renderer requests an OpenGL 4.0 core context first and
falls back to 3.3 for desktop use if creation fails. The XR owner checks the
actual current context against the runtime minimum. The reported maximum is
the highest tested version, so a newer compatible context is attempted with
a diagnostic flag. Log actual, minimum and maximum-tested versions once per
probe as `vr.graphics.checked`. Invalid or below-minimum contexts fall back
to desktop with a graphics failure. Session creation remains authoritative
for compatibility.


The OpenXR loader is a vendored dependency (`external/openxr/`) loaded by the
resident owner. The runtime is selected by the OpenXR loader from the registry,
not hard-coded to a vendor DLL. The owner checks graphics requirements
(`xrGetOpenGLGraphicsRequirementsKHR` for `XR_KHR_opengl_enable` or the active
binding) before creating the session/swapchains. It uses
`XR_KHR_opengl_enable` with the existing WGL OpenGL context. A D3D11/Vulkan
backend requires a separate reviewed decision and is not a silent fallback.

Numbers: `config/vr.json` owns `auto_entry_timeout_ms`,
`session_begin_timeout_ms`, `exit_to_desktop_timeout_ms`, pose tolerances and
display/render settings; proposed values are in the numbers section and are
targets until measured on target hardware.

Good events: `vr.session.changed`, `vr.views.submitted`, `vr.pose.sampled`,
`vr.launch.resolved`.
Bad events: `vr.session.failed` with the failed stage; a GL/XR call from a
non-owner thread; use-after-unload callback; session resources left alive on
desktop fallback.
Falsifier: a generation swap destroys the XR session unexpectedly or calls a
freed generation callback; desktop mode creates XR graphics resources; XR
calls occur off the GL owner thread.

### R-VR-PC-02 — Valid OpenXR frame loop and session states

| Status | Applies | Owner | Supersedes | Last reviewed |
|---|---|---|---|---|
| draft | Runtime frame loop and recovery | resident OpenXR owner | - | 2026-12-26 |

The runtime owns `XrFrameState.shouldRender` returned by `xrWaitFrame`; the
implementation MUST NOT set, override or ignore it. Every successful
`xrWaitFrame` is paired with `xrBeginFrame` and exactly one `xrEndFrame`.
When `shouldRender` is false, no swapchain images are acquired and the layer
list is empty (`xrEndFrame(session, nullptr)` or a zero-layer `XrFrameEndInfo`).
When `shouldRender` is true but the renderer has no valid layer (session not
visible/focused, generation reloading, invalid views, no acquired images), the
frame still ends with zero layers and is counted as skipped for the recorded
reason.

Frame loop order: `xrPollEvent` and session-state handling; wait for the next
frame with `xrWaitFrame`; `xrBeginFrame`; locate views with the frame's
`predictedDisplayTime`; sample actions after `xrSyncActions`; if
`shouldRender` and rendering is valid, acquire and wait for each eye image,
render each eye, release images, build the projection layer(s); call
`xrEndFrame` with either the projection layer or no layers. Poses are sampled
at the same predicted display time and reference space as the views.

Session states follow OpenXR `XrSessionState`: `IDLE`, `READY`, `SYNCHRONIZED`,
`VISIBLE`, `FOCUSED`, `STOPPING`, `LOSS_PENDING`, `EXITING`. The application
maps these to its bounded presentation states `desktop`, `starting`,
`running`, `suspended`, `stopping`:

- `starting`: create instance/system/session/action sets/swapchains, then
  `xrBeginSession`; wait for the runtime to reach `READY`/`SYNCHRONIZED`.
- `running`: session is `FOCUSED` (or `VISIBLE` and rendering valid) and frames
  may be submitted when `shouldRender` is true.
- `suspended`: focus is lost, tracking/input is unavailable, or a hot-reload
  pause is active. Held input is cleared immediately, gameplay actions are
  blocked, and the session is kept alive. While the runtime reports
  `shouldRender=true` and the session is visible, valid frames may still be
  submitted with cleared input; when `shouldRender=false`, end frames with no
  layers. On refocus, fresh neutral samples are required before a press can
  activate.
- `stopping`: `xrEndSession` has been requested (exit, failure, loss). No new
  content is consumed; the loop polls events, ends frames correctly while the
  session is not yet `IDLE`, and destroys resources in dependency order once
  `IDLE`/exit completes. Resource destruction: actions/spaces → swapchains →
  session → instance, after frame loop exit.
- `LOSS_PENDING`: destroy session resources, return to `desktop` with
  `vr.session.failed` stage `session_loss`; never auto-retry after loss.
  `EXITING` is treated as teardown completion.

Hot-reload behavior: the resident XR owner keeps polling/ending frames during a
generation swap. It submits zero-layer frames while no generation is ready to
provide a valid layer; it MUST NOT call the old generation after quiesce. If a
new generation registers its presentation capability and views remain valid
before the hot-reload resume budget, the session resumes submitting the
projection layer with reason `hot_reload_resume`; otherwise the owner stops the
session and returns to desktop with a failure event. The runtime's
`shouldRender` remains authoritative throughout; the owner never forces frames
or layers against it.

Numbers: `config/vr.json`: `auto_entry_timeout_ms`,
`session_begin_timeout_ms`, `exit_to_desktop_timeout_ms`,
`hot_reload_resume_timeout_ms` (proposed; targets only).

Good events: `vr.views.submitted` counts frames actually submitted and frames
skipped by `shouldRender=false`, focus/tracking/reload state, and invalid
views separately; `vr.session.changed` records each bounded state transition
with `xr_session_state`, `focused`, `visible`, `reason`.
Bad events: `vr.session.failed` (stage, xr result, fallback state);
`vr.input.cleared` on focus loss; `vr.pose.rejected` on invalid tracking.
Falsifier: `xrEndFrame` is called with a layer while `shouldRender=false`; a
frame is begun without ended; session transitions to desktop without the
corresponding `vr.session.changed`/failure record; hot reload calls a stale
generation callback or destroys the session on every swap.

### R-VR-PC-03 — Seamless launch, preference, fallback and recovery

| Status | Applies | Owner | Supersedes | Last reviewed |
|---|---|---|---|---|
| draft | Windows launch and `vr` commands | resident XR owner, `src/main.cpp`, `src/host/host-runtime.cpp`, `VrSettings`, terminal command owner | - | 2026-12-26 |

Normal launch requires no terminal command or ADB action. In `auto` mode, try
VR once when the runtime and headset are ready. If VR is unavailable,
unsupported or fails, start the desktop experience with a concise non-modal
reason; desktop keyboard/mouse/window remain usable. A profile preference
`desktop` suppresses automatic entry but does not block manual `vr 1`. The
terminal accepts `vr 1` to request entry and `vr 0` to request exit; `vr status`
reports current state/diagnostic. Repeated requests for the current state are
harmless (no extra transition events).

No repeated prompts and no automatic retry after failure or session loss. A
deliberate retry is `vr 1`, an explicit Settings retry button, or relaunch.
Headset absent, runtime absent/loader failure, unsupported graphics binding,
session begin timeout, focus loss and session loss are distinct outcomes.

Good events: `vr.launch.resolved` once per process launch; `vr.session.changed`
per transition; `vr.session.failed` on failure paths with stage/result/reason.
Bad events: repeated failure spam; VR entry against `desktop` preference;
desktop input captured or blocked after fallback/exit; automatic re-entry after
session loss.
Falsifier: a no-runtime launch shows no desktop fallback reason; `vr 1` while
running emits a duplicate transition; `vr 0` does not return to desktop within
the exit budget; relaunch ignores a persisted desktop preference.

### R-VR-PC-04 — Controls, bindings, contexts and text entry

| Status | Applies | Owner | Supersedes | Last reviewed |
|---|---|---|---|---|
| draft | PC VR input and UI | `InputRouter`/`InputCommandSystem` owners, binding/settings owner, VR input adapter, UI/text owners | - | 2026-12-26 |

Each frame samples OpenXR actions after synchronization. Hand grip and aim
spaces are located independently at the same predicted time/reference space as
the views. Left and right remain independently addressable. Preserve validity
and tracking flags; never substitute the other hand or a stale pose. Normalize
triggers/grips to `[0,1]` and sticks to `[-1,1]`; use configured press/release
thresholds with hysteresis; a held control produces one press and one release.
Inactive actions, focus loss, context loss and disconnection clear held state;
reconnect requires a neutral sample before a fresh press.

One authoritative binding system: `config/input/binds.json` (shared schema
extension, see Shared binding schema below) maps tokens to named actions in
contexts. Token grammar keeps existing KBM tokens and adds
`vr:<hand>:<control>[:axis]` (`vr:left:trigger`, `vr:right:stick:y`, ...).
Settings shows effective bindings, supports remap/reset, surfaces conflicts
and unavailable runtime interaction-profile controls, and persists through the
same owner as keyboard/mouse. Invalid profiles retain the last valid mapping.

Contexts have explicit priority: terminal/text entry > chat > modal
menu/editor > gameplay. Opening a higher-priority owner consumes its controls
and prevents gameplay leakage. Pointer rays drive the existing UI pointer owner
in UI contexts; physical keyboard/mouse remain usable when the window is
focused. An on-screen keyboard in the VR UI surface injects characters and key
edges through the same key/char dispatch owners as physical input; no text is
written to journals.

Numbers: `config/vr.json` `trigger_press` 0.55, `trigger_release` 0.45,
`stick_deadzone` 0.15, `stick_saturation` 0.95 (proposed; validate
`0 <= release < press <= 1`); `config/input/binds.json` owns token mappings.

Good events: `vr.input.mapped`, `input.normalized`, `input.context.changed`,
`vr.input.cleared`, `vr.text.submitted`, existing `ui.button_input`.
Bad events: `vr.input.duplicate`, `vr.input.mapped` in the wrong context,
invalid binding accepted, held action after clear, phantom press on reconnect.
Falsifier: a remapped control reaches the wrong action; one hand drives the
other; a held action survives focus loss; controller-only menu/terminal text
entry cannot reach the established text owner.

### R-VR-PC-05 — Stereo presentation, transforms and in-VR UI surface

| Status | Applies | Owner | Supersedes | Last reviewed |
|---|---|---|---|---|
| draft | Stereo rendering, camera, UI | resident XR owner, `engine-tick-render.cpp`, `camera.cpp`, `ui-system.*`, VR UI surface owner | - | 2026-12-26 |

Render the gameplay world once per eye using runtime view poses and asymmetric
FOVs while executing simulation and UI state updates exactly once per frame.
The single simulation tick remains at the existing fixed 60 Hz; XR frame
cadence may differ from simulation tick and must not advance simulation per
eye. The 2D UI is drawn once per frame to an offscreen UI surface/texture; eye
passes compose that surface (or the declared panel) into stereo views. A hand
aim ray maps panel UV through the existing UI coordinate system to the shared
UI cursor/click/mouse owners. The UI panel and any on-screen keyboard are
visible in both eyes and must not duplicate UI side effects.

There is one documented world/tracking transform. `world_from_tracking =
anchorWorld * recenterTransform`; each eye view is
`inverse(world_from_tracking * tracking_from_eye)`. The game camera remains
the one gameplay owner; in VR gameplay head yaw/pitch derives the gameplay
look once from the same tracking delta, while full orientation/translation is
presentation-only. Mouse look is gated off while VR head look is active; never
apply mouse look and head rotation twice. Recenter changes only
`recenterTransform` and never player/server state. Each camera mode
(on-foot, third-person, vehicle, replay, editor) declares its anchor owner and
limits in the capability matrix.

Good events: `vr.views.submitted` with two valid views per submitted rendered
frame; `vr.pose.sampled` for independent head/hands; `vr.recenter.applied`
showing unchanged authoritative state; existing UI/camera events correlated by
frame/tick.
Bad events: `vr.pose.rejected` for invalid tracking; one-eye-only layers;
skipping required layers while `shouldRender=true` with valid views; duplicate
UI clicks from a second pass.
Falsifier: valid headset views do not reach the display; a hand drives the
other hand; recenter moves player state; a UI/terminal/editor surface is
unusable from inside the headset; parity row fails paired scenario.

### R-VR-PC-06 — Capability parity, debugging and proof

| Status | Applies | Owner | Supersedes | Last reviewed |
|---|---|---|---|---|
| draft | Every supported desktop capability | capability matrix owners, parity validation workflow, `StructuredLogger` owner | - | 2026-12-26 |

Use the supported Windows desktop build as the baseline. The detailed matrix
`docs/specs/vr/pc-vr-capability-matrix.md` lists each capability with its
actual owner, desktop entry point, VR interaction, scenario, expected result,
evidence/status and proof requirement. Desktop features that are themselves
incomplete are listed separately and are not counted as VR parity failures.

Every supported capability must have a usable VR route through its existing
command, GUI and action owners, with the same result and permissions. Required
in-headset workflows include gameplay/modes, menus, settings and accessibility,
chat, multiplayer, replay, map/entity/creator editors, live edits, save/load,
terminal, diagnostics, logs and live debugging. External OS dialogs/processes
(file pickers, Explorer, browser auth, ffmpeg/cmd, crash MessageBox) are not
automatically parity: the matrix records the in-headset route or leaves an
explicit unresolved limitation for user approval. Where a desktop flow forces
an OS dialog, the VR route must provide an equivalent in-game picker/input or
the row stays open as a limitation.

A capability is proven only by paired pinned desktop and physical VR runs of
the same scenario with matching results, persistence and permissions, plus
visible headset observation. `vr.capability.checked` is emitted once per
completed case by the validation workflow; missing rows/results fail parity
reporting. Component checks establish math/schema only.

Good events: `vr.capability.checked` with `result=pass` and pinned evidence;
owner events for each scenario; `input.context.changed`, `vr.text.submitted`.
Bad events: missing/duplicate/unpaired case results; pass without journal/event
refs/hardware; a row marked done from source inspection or stereo-only proof.
Falsifier: any supported baseline row has no paired passing evidence while
reported complete; a developer cannot open terminal/logs/debug controls while
wearing the headset.

### R-VR-PC-07 — Numbers, performance targets and bounded diagnostics

| Status | Applies | Owner | Supersedes | Last reviewed |
|---|---|---|---|---|
| draft | Performance, timing, logs | resident XR owner, perf/logging owners | - | 2026-12-26 |

All numeric limits in `config/vr.json` are **proposed targets** until measured
on the actual Quest Link hardware with the pinned build. Record baseline
numbers, runtime/refresh rate, frame timing and GPU selection before setting a
budget. Never declare unmeasured targets proven.

Startup target (proposed): automatic launch resolves to running or desktop
within `auto_entry_timeout_ms` (5000 ms). Measure from process start to
`vr.launch.resolved` and `vr.session.changed running`; record
`probe_ms`/`elapsed_since_launch_ms`. Frame target (proposed): on the pinned
Quest Link headset at the runtime-reported native refresh rate, over a 60 s
pinned gameplay/editor scenario, p95 frame interval ≤
`frame_over_budget_factor` (1.1) × display period and missed-frame fraction
(`frame_interval > frame_missed_factor` (1.5) × period) ≤
`max_missed_frame_percent` (1.0%). Measure predicted-display-time deltas from
`vr.views.submitted` and separately CPU submit timing; record
`display_refresh_hz`, `frame_interval_p50/p95/p99_ms`, `frames_over_budget`,
`missed_frames`, `frames_skipped_should_render_false`,
`frames_skipped_invalid_views`, and GPU selection
(`gl_renderer`, adapter LUID, OpenXR adapter LUID, match flag). If the target
cannot be met, record the measured baseline and expose a hardware limitation
for user decision; do not silently relax or claim success.

Pose transform agreement is measured against the same predicted-time sample
with tolerances `pose_position_tolerance_m` 0.001 m and
`pose_orientation_tolerance_deg` 0.1°. Sampling/events are bounded at 1 Hz;
no raw continuous tracking, per-frame allocations, locks or filesystem work in
the frame path. All VR diagnostics use the existing canonical journal; add
event names to the logging catalog before implementation.

Good events: `vr.views.submitted` timing/GPU fields, existing
`performance.*`/`renderer.frame-size`/`video.presentation.policy`.
Bad events: missing timing/GPU fields, over-budget/missed frames, >1 Hz
summaries, failure-event flood, resource use after exit.
Falsifier: a target is reported proven without physical measurement; frame
timings omit refresh rate or GPU selection; logs exceed rate limits.

## Shared binding schema (contract correction)

`config/input/binds.json` remains the single binding owner. The proposed
separate `vr-binds.json` from the previous draft is withdrawn.

- Backward compatibility: existing `version: 1` files with string values for
  every action continue to load and save without change. Unknown action names
  or unknown tokens are reported and ignored without dropping the last valid
  mapping.
- Shared extension: `version: 2` adds optional per-action token lists and a
  `vr` section. `binds` values MAY be a string (existing) or an array of tokens
  (`"jump": ["SPACE", "vr:right:primary"]`); KBM/gamepad behavior is identical
  when only a string is present. The `vr` section holds
  `interaction_profile_set`, `trigger_press`, `trigger_release`,
  `stick_deadzone`, `stick_saturation` and optional per-hand defaults. These
  numbers are validated: `0 <= release < press <= 1`,
  `0 <= deadzone < saturation <= 1`.
- Ownership: `InputCommandSystem::loadBinds/saveBinds`,
  `input.bind`/`input.save`/`input.load` and Settings `Controls` read/modify the
  same file. VR tokens use `vr:<hand>:<control>[:axis]`; the VR adapter maps
  raw runtime action values to those tokens; only the shared owner maps tokens
  to named actions. A conflict is reported and blocks the save or requires an
  explicit choice; reserved system actions remain reachable.
- Migration: first v2 save writes arrays/`vr` section while preserving v1
  actions and writes atomically. A v2 file loaded by an older build would be
  rejected cleanly by its version check (as v1 does for newer versions); the
  migration path is documented in the task and no silent downgrade occurs.

## Open decisions (explicitly unresolved)

| ID | Decision | Owner / needed evidence | Current status |
|---|---|---|---|
| OD-VR-01 | Final launch preference UI and storage (profile `vr-settings.json` vs shared player/video settings) | Settings owner + `issue-8109043933b1` | Proposed profile path; not implemented |
| OD-VR-02 | Default controller layout per supported interaction profile (Quest Touch Plus availability of menu/system buttons) | Input owner + runtime test | Proposed defaults only; runtime availability unverified |
| OD-VR-03 | Third-person/vehicle/replay/editor camera anchor policy in VR | Camera/mode owners | Contract requires declared anchor; values pending review |
| OD-VR-04 | How file selection, saving and OS-only flows work in headset (in-game picker vs explicit desktop fallback) | Creator/tools + UX + user approval | Unresolved; each matrix row stays open until resolved |
| OD-VR-05 | Startup and frame-range targets after real Quest Link measurement | Performance owner + physical hardware | Proposed targets; no measured baseline yet |
| OD-VR-06 | Whether alternate graphics backend (D3D11/Vulkan) is ever needed if OpenGL binding fails on target | Presentation owner + hardware test | OpenGL-first; no alternate authorized |
| OD-VR-07 | Controller text-entry method and measured usability target (on-screen keyboard layout/physical keyboard focus in Link) | Accessibility/input owner + headset test | Proposed on-screen keyboard + physical keyboard; no WPM claim |
| OD-VR-08 | Hot-reload resume budget and user-visible behavior when generation swap outlives it | Presentation/hot-reload owners | Proposed timeout config; no measured default |
| OD-VR-09 | Incomplete desktop features that must remain out of parity baseline (2D/audio creator placeholders, coming-soon settings, voice chat) | Baseline inventory task | Separate list; not parity gaps yet |

## Numbers and timing (proposed defaults)

`config/vr.json` (proposed, not yet created):

```json
{
  "version": 1,
  "launch_preference": "auto",
  "auto_entry_timeout_ms": 5000,
  "session_begin_timeout_ms": 5000,
  "exit_to_desktop_timeout_ms": 1000,
  "hot_reload_resume_timeout_ms": 5000,
  "trigger_press": 0.55,
  "trigger_release": 0.45,
  "stick_deadzone": 0.15,
  "stick_saturation": 0.95,
  "pose_position_tolerance_m": 0.001,
  "pose_orientation_tolerance_deg": 0.1,
  "render_scale": 1.0,
  "display_refresh_hz": 0,
  "sample_summary_interval_ms": 1000,
  "frame_over_budget_factor": 1.1,
  "frame_missed_factor": 1.5,
  "max_missed_frame_percent": 1.0,
  "panel_distance_m": 1.8,
  "panel_width_m": 2.0,
  "recenter_step_deg": 30
}
```

Profile `vr-settings.json` stores per-user `launch_preference` and optional
rendering/panel preferences; tracked config provides defaults. No value is
claimed proven until the physical Quest Link run is recorded.

## Failure behavior

- Loader/runtime absent, no headset, unsupported graphics requirements,
  session create/bind/swapchain failure: desktop starts/continues, one concise
  reason and one `vr.launch.resolved`/`vr.session.failed` path; no retry loop.
- Invalid view/pose flags: suppress the affected layer/eye or pose/pointer;
  never substitute the other hand or stale pose. Suppress layer when either
  eye view is invalid.
- Focus loss: clear held input; block gameplay actions; use `suspended`;
  require neutral sample before fresh press after refocus.
- Session loss: `stopping`/destroy resources, return desktop with
  `vr.session.failed` stage `session_loss`; deliberate retry only.
- Unsupported/blocked binding: report and leave unbound; retain last valid
  mapping; show unavailable controls in settings.
- Diagnostics: bounded/rate-limited; bad values and duplicates reported; no
  text/tracking payloads in logs.

## Evidence contract: existing vs proposed events

Existing events (registered in current source/spec; reuse for correlation, do
not rename): `input.focus.changed`, `input.window-focus`, `input.host-key`,
`input.host-mouse`, `input.normalized` (existing name; currently emitted by
agent input path, extend emission to shared VR action delivery),
`input.mouse`, `input.state`, `camera.look-input`, `camera.keyboard_control`,
`ui.mouse_transition`, `ui.button_input`, `ui.cursor.state`,
`ui.mouse_edge_rearmed`, `ui.scene.draw_path`, `ui.framebuffer-size`,
`renderer.frame-size`, `game.render.path`, `video.presentation.policy`,
`terminal.opened`, `terminal.closed`, `terminal.command.received`,
`terminal.command.dispatch`, `terminal.command.resolved`,
`terminal.command.completed`, `terminal.command.unknown`, `logger.started`,
`run.started`, `game.generation.*`, `game.hotness.summary`,
`log.policy.*`, `performance.*`, `client.window.focus`, `map-editor.*`,
`world-project.*`, `network.mode.*`, `network.room.registered`.

Proposed new events (must be added to the Logging Catalog and
`config/debuglogger.json` category `vr` before implementation; rate limits and
expected counts are normative for proof):

| Event | Producer / trigger / rate limit | Required fields | Expected counts and falsifier |
|---|---|---|---|
| `vr.launch.resolved` | Resident XR owner after startup decision; once per process launch; never on `vr 1`/`vr 0`/hot reload | `requested_preference` (`auto`,`desktop`), `resolved_mode` (`vr`,`desktop`), `reason` (`vr_running`,`desktop_preference`,`loader_missing`,`runtime_unavailable`,`hmd_unavailable`,`graphics_unsupported`,`startup_timeout`,`session_failed`), `runtime`, `runtime_version`, `graphics_binding`, `headset_count`, `probe_ms`, `elapsed_since_launch_ms` | Exactly 1 per launch. Falsifier: 0 or >1; VR resolved without starting/running transition; manual command emits another |
| `vr.session.changed` | Resident XR owner; once per state transition; ≤1 per transition | `previous`,`next` ∈ `desktop,starting,running,suspended,stopping`; `reason` (`launch_auto`,`manual_enter`,`manual_exit`,`desktop_preference`,`focus_lost`,`focus_gained`,`session_loss`,`hmd_disconnected`,`hot_reload_pause`,`hot_reload_resume`,`shutdown`,`init_failed`); `runtime`, `graphics_binding`, `session_gen`, `xr_session_state`, `reference_space`, `focused`, `visible`, `elapsed_since_launch_ms` | Auto success: `desktop→starting→running` (2). `vr 0`: `running→stopping→desktop` (2). Focus loss/gain: `running→suspended→running` (2). Repeated same-state request: 0. Falsifier: duplicate adjacent states, missing terminal desktop, or state change without event |
| `vr.session.failed` | Resident XR owner; failure state change or rate-limited repeat; ≤1 per `(stage,reason)` per 1000 ms | `stage` (`loader_load`,`runtime_probe`,`extension_check`,`graphics_requirements`,`instance_create`,`system_get`,`view_config`,`graphics_binding`,`session_create`,`action_set_create`,`session_begin`,`session_loss`,`focus_wait`,`hot_reload`), `xr_result`, `reason`, `fallback_state`, `session_gen`, `repeat_count`, `suppressed_repeats` | One event on tested failure path; repeats counted, never flood. Falsifier: failed `vr 1` emits none; normal path emits one; >1/s per key |
| `vr.views.submitted` | Resident XR owner; once per 1000 ms while running/suspended-rendering and final window on exit | `window_ms`, `frames_attempted`, `frames_submitted`, `frames_skipped_should_render_false`, `frames_skipped_invalid_views`, `frames_skipped_no_generation`, `views_submitted`, `views_valid`, `expected_views_per_frame`=2, `predicted_display_time_first_ns`, `predicted_display_time_last_ns`, `swapchain_width`, `swapchain_height`, `display_refresh_hz`, `frame_interval_p50_ms`, `frame_interval_p95_ms`, `frame_interval_p99_ms`, `missed_frames`, `gpu_renderer`, `adapter_luid_match`, `session_gen` | While in a render-capable session: 1/s; submitted frames have `views_submitted == 2 * frames_submitted`, `views_valid == views_submitted`, invalid skipped 0 in normal tracking; `shouldRender=false` frames never counted submitted. Falsifier: single view/frame, layer submitted with `shouldRender=false`, or no event while rendering |
| `vr.pose.sampled` | Resident XR owner; once per 1000 ms per active source (`head`,`left_grip`,`left_aim`,`right_grip`,`right_aim`) | `source`, `space`, `reference_space`, `time_source`=`predicted_display_time`, `sample_count`, `valid_count`, `invalid_count`, `tracked_count`, `last_position_m`, `last_orientation_xyzw`, `max_displacement_m`, `session_gen` | ≤5 events/s while active; valid==sample_count normal; moving one hand changes only its fields; stationary hand within 0.001 m. Falsifier: missing source, cross-hand corruption, invalid pose counted valid |
| `vr.pose.rejected` | Resident XR owner; validity transition or ≤1 per source per 1000 ms | `source`, `space`, `invalid_flags` (`orientation_invalid`,`position_invalid`), `valid_flags`, `reason`, `session_gen`, `suppressed_count` | 0 normal; present only when tracking unavailable. Falsifier: normal run emits it, loss path missing it, rejected pose still drives camera/pointer |
| `vr.input.mapped` | Game VR input adapter; digital edges immediate, analog summaries ≤1/s per hand/control | `source`, `hand` (`left`,`right`,`none`), `control`, `token`, `action`, `context`, `binding_profile_id`, `binding_version`, `edge` (`press`,`release`,`sample`), `raw_value`, `value`, `sat`, `tick`, `frame`, `session_gen` | Press/hold/release: exactly 1 press + 1 release for selected hand/action. Remap: same token -> new action in next profile. Falsifier: duplicate press, wrong hand/action/context, unbound action reaching gameplay, analog spam >1/s |
| `vr.input.cleared` | Game VR adapter; once per clear event | `hand` (`left`,`right`,`both`,`none`), `source`, `reason` (`focus_lost`,`session_suspended`,`disconnect`,`session_end`,`manual_exit`,`context_change`,`tracking_lost`), `released_actions`, `held_token_count`, `session_gen`, `tick`, `frame` | Focus loss: 1 clear, no held action next tick, no phantom press before neutral+fresh press. Falsifier: held input continues, phantom press, multiple clears for one loss |
| `vr.input.duplicate` | Game VR adapter/shared input owner; bad event, ≤1/s | `source`, `hand`, `token`, `action`, `context`, `tick`, `frame`, `session_gen`, `first_frame`, `duplicate_frame`, `duplicate_kind` | **Zero in normal operation**; any occurrence fails the case. Falsifier: nonzero in normal VR gameplay/UI test |
| `input.context.changed` | Shared input context owner (existing proposed input event); once per transition | `previous`, `next` (`gameplay`,`ui`,`menu`,`terminal`,`text`,`editor`), `reason`, `session_gen`, `tick`, `frame` | Opening/closing terminal yields 2 transitions; actions blocked outside context. Falsifier: missing transition or cross-context action accepted |
| `vr.recenter.applied` | Camera/presentation adapter (one owner chosen in implementation); once per deliberate recenter | `trigger`, `previous_yaw_offset_deg`, `new_yaw_offset_deg`, `game_camera_yaw_before_deg`, `game_camera_yaw_after_deg`, `player_position_before_m`, `player_position_after_m`, `authoritative_unchanged`, `session_gen`, `tick`, `frame` | 1 per recenter; player position unchanged within 1e-6; view realigns. Falsifier: player/server state changes or view stays misaligned |
| `vr.text.submitted` | VR keyboard adapter; once per field commit/submission; no text content | `target` (`terminal`,`chat`,`field`,`editor`,`menu`), `field_id`, `source` (`vr_keyboard`,`physical_keyboard`), `codepoint_count`, `backspace_count`, `submitted`, `context`, `session_gen`, `tick`, `frame` | 1 per commit; no content in fields. Falsifier: content logged, no event after on-screen typing, double submit |
| `vr.capability.checked` | Parity validation workflow; once per completed capability case | `capability_id`, `scenario_id`, `desktop_run_id`, `desktop_build_id`, `desktop_generation`, `desktop_result`, `desktop_journal`, `desktop_event_refs`, `vr_run_id`, `vr_build_id`, `vr_generation`, `vr_result`, `vr_journal`, `vr_event_refs`, `hardware`, `result` (`pass`,`fail`,`blocked`,`unproven`), `evidence_ref`, `reviewed_utc`, `reviewer` | Exactly 1 per case decision; missing case/row fails report. Falsifier: pass with missing journal/refs/hardware or unpaired desktop/VR |

`input.normalized` extension (existing event name): the shared input owner emits
it for each accepted VR action edge and pointer click with `source`
(`vr_left`,`vr_right`,`vr_head`,`vr_keyboard`), `context`, `action`, `value`,
`binding_profile`, `binding_version`, `request_id`, `tick`, `frame`.
Correlate with `vr.input.mapped` on the same frame/tick/action.

Event rate limits: `vr.views.submitted` and each `vr.pose.sampled` source ≤1/s;
`vr.input.mapped` digital edges immediate, analog summary ≤1/s per
hand/control; `vr.session.failed`/`vr.pose.rejected`/`vr.input.duplicate`
≤1/s per key; `input.context.changed` once per transition. Never log raw
tracking continuously or typed text content. All logs are written to the
existing canonical client/server `events.jsonl`; no second log file.

## Acceptance and migration

1. Corrected owner review of this draft and the capability matrix; resolve or
   explicitly leave open OD-VR-01..09.
2. Pin runtime/loader, Quest Link hardware, GPU selection and baseline
   measurements before claiming any timing target.
3. Prove startup, fallback, manual `vr 1`/`vr 0`, hot-reload-safe session
   behavior, stereo submission with `shouldRender` obedience, head motion,
   recenter and exit on the physical headset.
4. Prove independent hand poses, pointer/text entry, remapping through the
   shared binding schema, focus clearing and no duplicate edges.
5. Exercise each supported matrix row in paired desktop/VR scenarios through
   its existing owner, including menus, settings, chat, multiplayer, replay,
   editors, persistence, terminal, logs, debug controls and hot reload.
6. Attach journals, timing/GPU measurements, visible observations and explicit
   limitations; component tests establish math/schema only. Full completion
   requires physical VR evidence for every supported capability.

## History and decision log

### 2026-12-25 — PC VR and shared input

The user requested head-driven view, independent hands and bindable triggers.
Reuse the shared input and binding owners and add PC OpenXR presentation. The
proposed terminal interface is `vr 1`/`vr 0`. Detailed events/numbers were
draft for owner review. Context `ctx-94ff280c9e0d`, issue
`issue-c5d14c0342a9`.

### 2026-12-25 — Seamless desktop parity

The user requested launch-and-use PC VR with the full supported desktop
experience, including debugging. Automatic entry when ready, desktop recovery
and a capability-by-capability parity inventory replace a stereo-only goal.
Context `ctx-93e866d5e54c`, issue `issue-8109043933b1`.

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


## PC control while VR is active

The same MiMITA client remains visible and controllable in its PC window
while the headset renders VR. PC keyboard and mouse actions reach the same
shared action and context owners. Headset input remains usable after PC
interaction. The input policy must prevent duplicate actions and define how
focus, pointer capture, text entry and camera look compose across devices.
The PC view reflects the live session. A separate simulation is not required.

`vr status` reports actual state and transition/failure reasons. `vr 1`
requests entry and reports whether it completed. `vr 0` returns the same
client to normal PC play without restart. The existing console must be
reachable from a remappable in-app controller action or visible VR menu.
Users can enter `vr 0` through VR text entry. Provide an accessible exit
route and preserve PC control if tracking or focus is lost. Runtime-reserved
system buttons remain under runtime control.

Under R-VR-PC-02, R-VR-PC-04 and R-VR-PC-05, prove the same run shows the
live PC view, accepted PC input while VR remains active, controller console
access and a completed return to desktop. Correlate existing session, input,
terminal and render events. The implementation owner must identify any missing
mirror/presentation evidence and define bounded events before adding code.
Resolve simultaneous look and focus arbitration during owner review.

### Decision log — PC control and VR exit

Decision: support live PC viewing and keyboard/mouse control during VR,
plus an in-headset route to the console and `vr 0`. Preserve the existing
launch and status commands. Rationale: the user needs to operate and debug
the same session from either side and recover without removing the headset.
Context `ctx-facc2fa57993`, issue `issue-8109043933b1`.

### 2026-12-26 — Resident stereo/input/console implementation slice

Implementation decision for the first post-slice pass (`issue-8109043933b1`,
context `ctx-564bfdeb8506`):

- The resident XR owner keeps all OpenXR calls on the GL owner thread and
  brackets each host frame with `beginFrame`/`finishFrame`. The game generation
  only receives plain `VrFrameV1` snapshots and reports rendered eye masks/draw
  counts; no XR handle or generation callback crosses the ABI.
- Stereo eye views use runtime poses/projections (`xrLocateViews`), with the
  gameplay camera anchored to the local player look and eye offsets derived
  from runtime head/eye poses. The UI is drawn once into the desktop frame; a
  single GL texture copy is composed into both eyes as a floating panel so PC
  controls and in-headset UI remain the same session and no UI pass runs twice.
- Controller actions are created by the resident OpenXR owner. The game VR
  adapter maps raw hand/control values to `vr:<hand>:<control>[:axis]` tokens and
  feeds the shared `InputCommandSystem` binding owner; `config/input/binds.json`
  v2 is the single source of truth. Head rotation applies a single look delta to
  the gameplay camera, avoiding double mouse/head look.
- In-headset console access is a remappable `terminal.toggle` shared action plus
  a VR on-screen keyboard overlay in the terminal UI; keyboard characters and
  Enter flow through the existing terminal key/char dispatch owners. `EXIT VR`
  and typed `vr 0` both request desktop mode. No typed text is logged.
- Physical Quest Link verification, stereo display acceptance, full parity
  rows, Gate 1 technical review and Gate 2 human review remain open. This slice
  must not mark either gate passed.
- Pinned fallback evidence after the slice: EXE artifact
  `2026-12-26T19:31:39.657758Z` SHA-256 `006e0efbe08ab1a296edf948ced331eeb6c0a892a041538168e728799fadc7f5`
  with game generation 1612, isolated run `20261226_193254`, client journal
  `logs/2026-12-26/20261226_193254/client-01/events.jsonl`: one
  `vr.session.failed` at `system_get` with `xr_result=-35`, `reason=hmd_unavailable`;
  one `vr.launch.resolved` desktop/auto/hmd_unavailable at `elapsed_since_launch_ms=1337.99`
  with runtime `Oculus` version `1.210.0`; no `vr.bridge.init`; terminal `vr status`
  and `vr 0` completed; manual `vr 1` emitted one repeated
  `vr.session.failed` with `repeat_count=2`, no `vr.session.changed`, and no
  extra `vr.launch.resolved`. No stereo view, controller, UI or parity proof was
  obtained because no headset was available.


### 2026-12-26 — OpenGL graphics requirements on Quest Link

Decision under R-VR-PC-01. Live run `20261226_214842` failed at
`graphics_requirements`. A separate Oculus OpenXR query returned minimum 4.0
and maximum tested 4.6. Request 4.0 with a 3.3 desktop fallback, record the
actual context and runtime versions, and allow a newer version to be tried.
The OpenXR maximum describes tested support. Verify with a pinned headset run
and successful session creation and stereo submission. Issue
`issue-8109043933b1`.


### 2026-12-26 — OpenXR action names

Under R-VR-PC-01 and R-VR-PC-04, actionName is a single path atom such as
`trigger_left`. Device binding paths retain their full `/user/hand/...` form.
Run `20261226_221823_01` detected Meta Quest 3S and passed the GL 4.0 check
before xrCreateAction returned XR_ERROR_PATH_FORMAT_INVALID (-21). Use short,
unique action names and report that error by name. Verify session creation,
stereo submissions and controller input on the next pinned run.
