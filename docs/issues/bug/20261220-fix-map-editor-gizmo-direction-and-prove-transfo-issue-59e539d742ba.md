# issue-59e539d742ba: Fix map editor gizmo direction and prove transform feedback

## Human report (verbatim, immutable)

> can u add an issue that 1. the  gizmos controls are flipped, up = down and down = up etc, 2. need regrssion test that proves once we fix this  its notb roken again 
> 
> and hten 3.  a thing htat shows how far ive moves whatever im moving in appropriate meters/metrics
> 
> e.g. moving a block = show i moved it N.NN meters on N axis
> 1.37 meters on global X axis
> 9.84 meters on local Y axis
> -12.84 meters on global Z axis 
> 
> or
> +139.8deg  about global Z 
> -72.1 deg about local Y
> +4.01 deg about global X 
> 
> and for other things we do that too 
> 
> and need to investigate and see how much o fhte gui is hot reloadable bc i want to bea ble to add this stuf flive like the whole i wish whole gui or whole game made in lua or hot reloadable stuff so we can edit live these things and add them live


## User context

### 2026-12-20T16:01:09.058Z — codex-gizmo-intake

<!-- user-context:ctx-3c54a4b88783 -->
Context: `ctx-3c54a4b88783`
Source reference: `codex-gizmo-intake-20261220-message-2`

> can u add an issue that 1. the  gizmos controls are flipped, up = down and down = up etc, 2. need regrssion test that proves once we fix this  its notb roken again 
> 
> and hten 3.  a thing htat shows how far ive moves whatever im moving in appropriate meters/metrics
> 
> e.g. moving a block = show i moved it N.NN meters on N axis
> 1.37 meters on global X axis
> 9.84 meters on local Y axis
> -12.84 meters on global Z axis 
> 
> or
> +139.8deg  about global Z 
> -72.1 deg about local Y
> +4.01 deg about global X 
> 
> and for other things we do that too 
> 
> and need to investigate and see how much o fhte gui is hot reloadable bc i want to bea ble to add this stuf flive like the whole i wish whole gui or whole game made in lua or hot reloadable stuff so we can edit live these things and add them live

## Agent suggestion

### 2026-12-20T16:01:29.505Z — codex-gizmo-intake

Source review, 2026-12-20. Reported reversal remains unverified in a live run. The spec at docs/specs/entity-editor/entity-editor.md:232 requires motion toward the visible positive handle tip. src/mapeditor/map-editor.cpp:2320-2400 projects the axis into screen space; src/mapeditor/map-editor-module.cpp:129-158 computes the module delta, with a separate host fallback. Check both paths, cursor coordinate conventions, negative scale handles, camera orientation and local-to-world conversion. No root cause confirmed.

Proposed proof. First capture the failing pointer gesture. Exercise real drags toward and away from visible X/Y/Z handles from front/back, pitched and rolled cameras, global/local frames and supported resolutions. Record pointer coordinates, projected axis, basis, starting and ending transform, signed delta and generation. Assert positive dot product toward the tip and negative away, within a documented tolerance. Include near-view-aligned axes without unstable jumps, snapping, scale and rotation, and module/fallback parity. Preserve a regression scenario that fails if the sign is inverted. Verify undo and save/reopen separately.

Measurement overlay. During a drag show signed changes relative to the gesture start, using the actual applied transform. Examples +1.37 m global X, +9.84 m local Y, -12.84 m global Z, +139.8° global Z, -72.1° local Y, +4.01° global X. Show scale in dimensions or factors as appropriate and label the space and units. Define rotation accumulation across 180° and multi-axis display before implementation. Clear on release/cancel. Verify values against transform changes including snapping and rotated objects.

GUI investigation, source-only. src/gui/gui-layout.cpp:627 polls loaded JSON layouts from src/gui/gui-main.cpp:2169 and keeps the previous layout on invalid reload. src/luau/luau-script-host.cpp:9219 and :9530 implement script reload and last-good handling, with luau.script.reloaded events. src/luau/luau-app-ui.cpp exposes Lua app widgets. src/gui/menus/main-menu.cpp:132 uses a fixed list of button IDs and native code for some drawing, so JSON edits to loaded layouts alone do not establish arbitrary widget creation or action binding. No measured whole-GUI coverage or live proof yet. Inventory native/JSON/Luau screens and actions, then demonstrate editing and adding a widget in a running editor, including invalid edit recovery, input, state and latency. Track native-only gaps and migration choices. Native engine primitives still require their supported module/build path.

## User context

### 2026-12-20T16:26:00.649Z — codex-gizmo-implementation

<!-- user-context:ctx-59663ded7eb3 -->
Context: `ctx-59663ded7eb3`
Source reference: `codex-gizmo-implementation-20261220-msg1`

> can u do that implemnetation? like 1 2 3  skip audit? can u do that and build and itll update in the game live and i can see it ?

## Agent discussion and suggestions

### 2026-12-20T16:26:35.086Z — codex-gizmo-implementation

Message: `msg-6118f8921471` (question)

Subject: Cross-agent ownership signal

I need to edit updateGizmoDrag and viewport overlay for issue-59e539d742ba. Are your current changes overlapping these functions? I will preserve existing changes.

Sender: codex-gizmo-implementation
Paths: src/mapeditor/map-editor.cpp

This is a cross-agent signal. Please reply with whether this work is yours, the exact owner if known, and the first missing or failing step. Do not assume the sender will stop or overwrite your work.

## Agent discussion and suggestions

### 2026-12-20T16:26:36.524Z — codex-gizmo-implementation

Message: `msg-98d26f276d05` (question)

Subject: Cross-agent ownership signal

I need to edit updateGizmoDrag and viewport overlay for issue-59e539d742ba. Are your current changes overlapping these functions? I will preserve existing changes.

Sender: codex-gizmo-implementation
Paths: src/mapeditor/map-editor.cpp

This is a cross-agent signal. Please reply with whether this work is yours, the exact owner if known, and the first missing or failing step. Do not assume the sender will stop or overwrite your work.

## Attempt

### 2026-12-20T16:30:21.099Z — codex-gizmo-implementation

Source: build (build-request-4c01c58e456a:requested)
Hypothesis: R-MAP-EDITOR-GIZMO-01 fix signed axis projection and show live applied transform measurements
Result: unknown
Files: src/editor/gizmo-math.h, src/mapeditor/map-editor.cpp, src/mapeditor/map-editor.h
Build: build-request-4c01c58e456a generation=0
Run: 
Next: wait for build approval and publish

## Agent suggestion

### 2026-12-20T16:44:09.453Z — codex-gizmo-implementation

Implementation prepared for R-MAP-EDITOR-GIZMO-01. Corrected the signed ray/axis parameter in src/editor/gizmo-math.h, added signed move/rotation/scale feedback to the viewport using applied values, and added a direction-check event and devscripts/scenarios/gizmo_direction_v1.json. Scenario explanation and git diff --check passed. The scenario exercises opposite X drags with undo; wider axis/camera and visual checks remain. Build request build-request-4c01c58e456a was approved and durably queued but has no build attempt or generation. Root control endpoint timed out; no live proof or successful compilation claimed. Spec contract was proposed to the current owner as proposal-115d35d30f44. User deferred GUI audit.

## Agent suggestion

### 2026-12-20T16:45:01.359Z — codex-gizmo-implementation

Additional recovery attempt: the live dev-loop dashboard is open but minimized. Desktop window binding returned a minimized-window activation error twice, so its Build control could not be used. The visible game remains open on the prior executable. No build attempt or runtime proof was observed.

## User context

### 2026-12-20T16:46:11.570Z — codex-gizmo-dispatch

<!-- user-context:ctx-35fe1b88d526 -->
Context: `ctx-35fe1b88d526`
Source reference: `codex-gizmo-dispatch-20261220-msg1`

> how come its  no tstarted? cn u start?

## Agent suggestion

### 2026-12-20T16:48:24.156Z — codex-gizmo-dispatch

2026-12-20 dispatch retry: existing build-request-4c01c58e456a remains queued with awaiting_root_dispatch and no attempt ID. Retrying agent-build returned already queued, notification pending. Batch seal returned fresh daemon heartbeat but unreachable control endpoint. No new build was started. Daemon PID 9292 reports stale source hash, watcher defers replacement during live run. Dashboard window is minimized and desktop binding fails. Recovery needs reachable checkout-owned daemon control or restoring the dashboard and using its Build control.

## Attempt

### 2026-12-20T17:33:09.060Z — opencode-editor-objects

Source: build (build-request-4c01c58e456a:superseded)
Hypothesis: build build-request-4c01c58e456a reached superseded
Result: blocked
Build: build-request-4c01c58e456a generation=0
Run: 
Next: read the build postmortem and fix the first cause
