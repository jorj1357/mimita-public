// 2026-12-08
/* purpose
* define virtual gameplay controls that work with native touch and remote pointer input
* give the player a visible in-game switch for showing and hiding the controls
* this file DOES NOT define mobile platform builds or certify mobile devices
* this file DOES NOT own gameplay actions, camera sensitivity, or GUI rendering
*/

# Touch and virtual controls

## Status

DRAFT — behavior target for review. No implementation is authorized by this
draft. Tracking issue: `issue-3fa886e967d7`. Dependencies: normalized input and
action ownership in `issue-22e043046cd0`; cross-platform program
`issue-7630cc571a8f`.

## Purpose, scope, and authority

Define a visible in-game toggle and virtual controls for movement, camera look,
and common gameplay actions. Native touch and a desktop pointer both feed the
existing normalized input and action owners. The desktop pointer path allows a
player using remote desktop without convenient keyboard controls to operate the
game by clicking and dragging the visible controls.

This contract does not claim that native touch events or Android/iOS builds
exist. Platform event delivery and packaging belong to the host/platform
specifications. Gameplay action meaning belongs to the active mode and shared
action owners. Presentation belongs to `docs/specs/gui/guiv2.md` and its JSON
definitions.

## Evidence contract

Required bounded runtime events (event names are proposed until added to the
canonical event catalog):

| Class | Event | Required fields / proof |
|---|---|---|
| Good | `input.virtual_controls.visibility` | enabled state, input source, active context, run id; one event per toggle edge |
| Good | `input.virtual_controls.action` | control id, source, canonical action, phase/value, active context; confirms the shared owner received it |
| Good | `input.virtual_controls.look` | source, pointer/contact id, finite yaw and pitch deltas; confirms drag reached the camera look owner |
| Good | `input.virtual_controls.released` | reason and count of held actions cleared on pointer/contact up, cancel, focus loss, pause, or context change |
| Bad | `input.virtual_controls.blocked` | disabled, covered, or higher-priority UI context prevented gameplay input, with reason |
| Bad | `input.virtual_controls.stuck` | an action remains held after its pointer/contact ended or input context was interrupted |
| Bad | `input.virtual_controls.duplicate_owner` | one pointer/contact is consumed by more than one control or camera-look owner |
| Accuracy | movement | neutral is `(0,0)`; normalized vector magnitude is at most `1.0`; direction follows the drag displacement |
| Accuracy | look | finite drag deltas have correct direction; no delta is emitted while the look surface is idle |
| Accuracy | responsiveness | press-to-action and drag-to-look each take no more than 50 ms at p95 over 100 actions in a visible run |

The named events above are proposed and are not evidence of existing
implementation. Any added event must be registered in the canonical event
catalog. Event logging is edge-based or bounded aggregates, never an unbounded
record per render frame.

## Current state and facts

- `InputRouter` in `src/input/input-router.h/.cpp` owns normalized local input
  and currently lists `Host`, `Win32`, `Agent`, and `Scenario` sources; its
  documented touch source is future work.
- `GameInputKind` in `src/host/abi/game-host-abi.h` has no touch contact event.
- `InputCommandSystem` in `src/input/input-commands.h` owns the current named
  keyboard actions and exposes `pulseAction`; the header describes scheduled
  action ticks as a scenario path, not a general second gameplay input path.
- `InputCommandSystem::getMoveVector` owns the current combined keyboard
  movement vector. Camera look is routed by `InputRouter` and the resident
  window input path.
- `docs/specs/gui/guiv2.md` requires JSON-defined, resolution-independent GUI
  presentation and names touch as an intended abstract interaction.
- Reconnaissance on 2026-12-08 found no live MiMITA process in
  `python devscripts/evidence-watch.py list --json`; this is not runtime proof.
- Existing touch-control issue evidence says the Windows build has no native
  mobile host/toolchain. Remote-desktop pointer operation is therefore a
  separate input adapter/use path, not native touch proof.

## Existing owners / reuse map

| Concern | Existing owner to reuse |
|---|---|
| Normalize local inputs and own look deltas | `InputRouter` in `src/input/input-router.h/.cpp` |
| Named keyboard action states and movement vector | `InputCommandSystem` in `src/input/input-commands.h` and `src/input/input-commands.cpp` |
| Resident mouse/cursor delivery | `HostRuntime::installInputCallbacks` and `handleGameInputEvent` in `src/host/host-runtime.cpp` and `src/game/game-input-module.cpp` |
| GUI layout, interaction, and named action activation | shared GUI system in `src/gui` and JSON definitions under `config/gui` as specified by `docs/specs/gui/guiv2.md` |
| Host window pointer/focus state | `WindowCapabilityV1` and `game/window-bridge-module`, as specified by `docs/specs/input/host-window-capability.md` |
| Shared action semantics | existing mode/gameplay action owners; extend the normalized input owner before adding any device-specific action path |

No virtual-control renderer or native touch adapter was observed in the current
Windows source search. Before implementation, owners must identify the exact
GUI definition and action dispatch function; this draft does not authorize a
parallel gameplay input path.

## Terms

- **Virtual controls:** on-screen movement/look surfaces and action buttons.
- **Toggle:** a visible GUI button that switches virtual controls between
  enabled and disabled; its own visibility does not depend on that state.
- **Pointer source:** mouse or remote-desktop pointer input operating one
  virtual control at a time.
- **Touch source:** native contact input with stable contact ids; distinct
  contacts can operate movement, look, and action controls simultaneously.
- **Active context:** the input owner currently entitled to receive input, such
  as gameplay, a menu, text entry, or an editor.

## Desired behavior

### Toggle and visibility

The gameplay HUD MUST present a discoverable button labeled with both purpose
and state, such as `Controls: Off` / `Controls: On`. The button MUST remain
available while the controls are off. Activating it toggles the virtual control
surface without changing keyboard, mouse, controller, or gameplay state. The
initial default is off so enabling the feature is explicit; the current state
is visible and announced accessibly. The setting is local to the client and
does not affect other players.

When enabled, the movement surface, camera-look surface, and actions supported
by the active input context are visible and clickable. When disabled, those
surfaces are hidden, emit no gameplay input, and release every action they
previously held. The toggle itself remains interactive. GUI visibility,
position, sizing, safe-area insets, labels, contrast, and opacity are defined by
hot-reloadable JSON, not feature-specific drawing code.

### Movement, look, and action mapping

- A left-side virtual movement surface maps pointer/contact displacement to the
  canonical normalized move vector. Returning to its center or releasing its
  pointer/contact produces neutral movement.
- A right-side look surface maps drag displacement to the existing camera look
  owner. Releasing or cancelling the drag emits no further look delta. Look
  sensitivity and inversion use the existing camera/input settings owner.
- Visible action buttons map to named actions available in the active context.
  A held action is active only while at least one valid pointer/contact holds
  its button; an edge action fires once on activation. A mode that lacks an
  action hides or disables that button and reports it as unavailable; it MUST
  NOT redirect the button to another action.
- Pointer and touch controls feed the same normalized action owner used by
  keyboard and controller. They MUST NOT invoke gameplay or camera code
  directly.
- The pointer path MUST allow a single mouse/remote pointer to operate each
  visible surface by click-and-drag. The UI clearly indicates that a mouse
  pointer can operate one control at a time. Native multi-touch may operate
  movement, look, and an action simultaneously using independent contact ids.
- When a mouse drag begins on the look surface, it requests temporary pointer
  capture through the resident host/input owner so relative movement can drive
  look while the cursor remains hidden. Pointer capture ends on mouse release,
  cancel, focus loss, pause, control disable, or context change and restores a
  visible cursor. The virtual control layer MUST NOT create a second camera
  look owner or call a platform cursor API directly.

### Ownership, lifecycle, and contexts

Each active pointer/contact belongs to exactly one control. Touch contacts are
identified by stable contact id from down through up/cancel. A pointer/contact
cannot activate the gameplay surface behind another GUI element. The active
context has priority: text entry, modal menu, editor, then gameplay. A higher
priority context blocks gameplay virtual controls and releases held actions.

Pointer/contact up, cancel, focus loss, pause, window deactivation, control
disable, and context/mode transition MUST clear every held action owned by the
virtual controls. Re-entry begins neutral and requires a fresh activation.
Invalid, duplicate, or out-of-order contact events are rejected without
creating a stuck action.

### Layout and access

All controls MUST stay inside the GUI safe area and scale with resolution and
aspect ratio. Hit targets MUST remain large enough to activate reliably at the
configured UI scale. Users can reach and activate the toggle with mouse,
keyboard navigation, or a supported controller UI-navigation path. State is
communicated with text and visible focus as well as color. Layout settings are
validated; invalid JSON preserves the last valid layout and reports a bounded
diagnostic.

## Ordering and authority

The toggle is handled by the GUI action system. The shared input/action owner
updates normalized input once per render frame and exposes action edges/held
state to fixed-tick gameplay once under the existing input contract. Camera
look remains immediate under its existing owner. The host owns native event
delivery; adapters normalize events; the GUI owns control hit testing and
presentation; named action owners alone decide gameplay effects.

## Numbers and performance

Values belong in validated configuration, not hidden constants:

- `enabled_by_default`: `false` (initial default for the current client).
- `movement_radius_normalized`: proposed default `0.10` of the shorter viewport
  dimension.
- `action_hit_target_min_normalized`: proposed minimum `0.06` of the shorter
  viewport dimension.
- `input_action_p95_ms`: `50` ms over 100 activations.
- `input_look_p95_ms`: `50` ms over 100 drag samples.
- no per-render-frame allocation, filesystem access, or unbounded event log.

Proposed values are pending config/schema implementation and review. Drag
normalization clamps movement magnitude to `1.0`; all position and look values
must be finite. Measure latency from host event timestamp to normalized action
or camera-look application on the same pinned process/run.

## Failure behavior

If control JSON is invalid, keep the last valid layout; if none exists, show the
toggle and a minimal default layout. If an input event has no valid owner or
the active context is not gameplay, reject it and clear any action it might
have held. If input focus is lost, all virtual controls return to neutral. The
failure reason is visible in bounded diagnostics and never silently remaps an
action.

## Acceptance

On a visible pinned Windows client run using a mouse or remote-desktop pointer:

1. The toggle is visible while controls are off; 100 on/off activations produce
   100 matching state transitions and the controls appear/disappear accordingly.
2. Click-drag movement produces the same canonical move value as other input;
   center/release returns movement to neutral.
3. Click-drag look produces a finite camera delta with the correct direction;
   release returns the look surface to idle.
4. Enabled action buttons reach the shared named-action owner; unavailable
   actions do not fire.
5. Focus loss, pause, context change, and disabling controls clear all held
   virtual actions by the next rendered frame and no later than the next fixed
   tick.
6. At least 100 toggles/actions are sampled; p95 event-to-action and
   event-to-look latency are each at most 50 ms; the exact build identity, run
   id, visible `events.jsonl`, sample count, and event counts are recorded.
7. Keyboard and controller positive controls still reach the same action
   owners. Human review confirms the toggle and controls are discoverable and
   usable at 1280×720 and 1920×1080.
8. Native touch proof is a separate claim and requires a pinned touch-capable
   device/run, simultaneous move+look+action contacts, cancel/focus tests, and
   device review. Remote-pointer proof MUST NOT be reported as native-touch or
   mobile-platform support.

No build, runtime proof, or human acceptance is currently recorded for this
behavior.

## Non-goals

- Defining or claiming an Android, iOS, browser, console, or VR build target.
- Replacing keyboard, mouse, gamepad, or existing gameplay action semantics.
- Providing simultaneous multi-control operation from a single mouse pointer.
- Selecting per-mode action sets beyond requiring buttons to reflect the active
  context's named actions.

## Evidence, regressions, and history

- **Tried and did not work:** no implementation attempt recorded.
- **Currently working:** no virtual controls are verified in a running game.
- **Open gap:** Windows pointer-driven controls and toggle are not implemented;
  broader native touch and mobile host support remain unverified. Tracked by
  `issue-3fa886e967d7`.
- **Related input architecture:** `docs/specs/input/input-router.md` and
  `issue-22e043046cd0`.
- **Related GUI contract:** `docs/specs/gui/guiv2.md`.
- **Regression links:** none recorded yet; add a regression record after a
  confirmed failure.

## Open decisions

- The first game mode and its exact visible action buttons.
- The persistent scope for the enabled state (per-run, per-device, or per-user).
- The exact existing GUI JSON schema and action invocation API to extend.
- Whether the current implementation should use the label “Controls” or
  “Mobile Controls” on a Windows remote desktop session.
- Native touch platform, orientation, device/safe-area matrix, and proof device.
- The shared action-owner changes needed for move, look, and fire to be driven
  by normalized non-keyboard sources.

These decisions must be resolved with the GUI and input owners before the
behavior contract is marked agreed and implementation begins.

### R-INPUT-VIRTUAL-CONTROLS-01 — Toggleable virtual controls

| Status | Applies | Owner | Supersedes | Last reviewed |
|---|---|---|---|---|
| draft | gameplay HUD and virtual input | this spec; `InputRouter` in `src/input/input-router.cpp`; GUI interaction system in `src/gui` | - | 2026-12-08 |

The gameplay HUD MUST keep a visible controls toggle available while virtual
controls are disabled. Enabling the controls exposes movement, look, and
active-context action controls. Disabling them hides the surfaces and releases
their held actions. Pointer/touch input MUST enter the existing normalized
input/action owners. Interruptions MUST restore neutral input and end any
temporary pointer capture. Native touch and remote pointer are distinct source
claims and require separate evidence.

Numbers: `virtual_controls.enabled_by_default`,
`virtual_controls.movement_radius_normalized`,
`virtual_controls.action_hit_target_min_normalized`,
`virtual_controls.input_action_p95_ms`, and
`virtual_controls.input_look_p95_ms` are proposed in this spec and pending
`issue-3fa886e967d7`.
Good events: `input.virtual_controls.visibility`,
`input.virtual_controls.action`, `input.virtual_controls.look`, and
`input.virtual_controls.released` with fields defined in the Evidence contract.
Bad events: `input.virtual_controls.blocked`,
`input.virtual_controls.stuck`, and
`input.virtual_controls.duplicate_owner` with fields defined in the Evidence
contract.
Falsifier: a visible enabled-controls run where pointer/touch input fails to
reach the shared action/look owners, where disabling/interruption leaves an
action held, or where one contact has multiple owners.
Pending: `issue-3fa886e967d7`.

## Review checklist

- `docs/specs/input/input-router.md`
- `docs/specs/input/host-window-capability.md`
- `docs/specs/gui/guiv2.md`
- `docs/architecture/accessibility/accessibility.md`
- `docs/workflows/runtime-scenario-validation.md`
- `docs/skills/spec-behavior-review-v1.md`
- `issue-3fa886e967d7`, `issue-22e043046cd0`, and `issue-7630cc571a8f`

## Migration phases

1. Agree the GUI toggle label/state lifecycle, exact action context, and JSON
   interaction owner. Confirm the pointer path can deliver movement and look
   through the normalized input/action owners.
2. Add the GUI toggle and pointer-driven movement/look/actions, then prove the
   visible Windows remote-desktop scenario and interruption cleanup.
3. Add stable touch-contact host events and adapter; prove multi-touch action
   ownership and cancellation on a touch-capable runtime.
4. Add mobile platform targets and device-matrix safe-area/usability proof.

Each phase records source/build/runtime/human evidence separately. The desired
behavior above is not reduced by phase order.

## Decision log

| Date | Decision | Rationale | Context / issue | Agreed by |
|---|---|---|---|---|
| 2026-12-08 | Define the first requested use path as pointer-operable in-game virtual controls for a Windows remote-desktop session, with a visible on/off toggle, movement, look, and active-context action buttons. Native touch remains a separate input adapter and proof claim. | The user's immediate barrier is lacking movement and aim input through remote desktop. A pointer-operable host path can address that while preserving one shared input/action owner and not implying that mobile host support exists. | `ctx-2fa77d42164a`; `issue-3fa886e967d7` | admin requested; owner review pending |

