# VR desktop control investigation handoff

- Session ID: work-e95169be8d5c
- Owner: quest-vr-launch-handoff
- Context: ctx-facc2fa57993
- Issue: issue-8109043933b1
- Status: Spec decision and agent prompt only.

# Decision record

- Problem and evidence: The current draft covers VR entry and exit but needs explicit proof of live PC viewing and control during VR.
- Options considered: A separate desktop game was rejected because it would not show the same session. A mirror alone was rejected because it would not prove PC input works.
- Chosen option: Document same-session PC control and in-headset console exit, and ask the next agent to investigate ownership and focus.
- Why this option: It preserves shared input and makes recovery and debugging accessible from both interfaces.
- Falsifiable check: While the headset renders, PC input changes the same live game and the headset reflects it. Run vr 0 from the headset console and verify desktop control.
- Specification decision: docs/specs/vr/pc-vr-openxr.md, PC control while VR is active.

# Validation

Documentation and coordination only. Runtime behavior and headset acceptance remain unproven.

# Exact changes

Prior text at the spec insertion point

````text
binding requirements.
````

Added to docs/specs/vr/pc-vr-openxr.md at lines 635-665

````text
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
````

New file docs/handoffs/2026-12-26-vr-desktop-control-investigation-prompt.md
had no prior text. Added

````text
# Investigate seamless PC VR and desktop control

Continue `issue-8109043933b1` in the shared MiMITA checkout. Your task is to
investigate the current implementation and make the issue implementation-ready.
The user wants one MiMITA session that works with a PC-connected headset and
remains visible and controllable from the PC while VR is active.

## Read first

- `AGENTS.md`, `docs/ROUTER.md`, and the coordinator's cold issue brief
- `docs/specs/vr/pc-vr-openxr.md` and
  `docs/specs/vr/pc-vr-capability-matrix.md`
- The shared input/bindings, terminal, renderer, hot-reload and logging contracts
- The current implementation in `src/host/vr-openxr.*`,
  `src/host/host-runtime.cpp`, `src/game/vr-bridge-module.*`,
  `src/terminal/vr-commands.cpp` and their actual consumers

```powershell
python devscripts/agent-coord.py issue brief issue-8109043933b1 --cold
python devscripts/agent-coord.py issue brief issue-8109043933b1 --prompt
```

## Desired experience

1. Connect a supported headset through the PC's OpenXR runtime and launch
   MiMITA. Automatic entry works when ready. Desktop preference and unavailable
   hardware remain usable with clear reasons.
2. `vr status` reports the actual current mode, session/focus state, runtime,
   headset system and any failure reason. Distinguish a requested transition
   from a completed one.
3. `vr 1` enters immersive VR in the existing session. `vr 0` returns to
   normal desktop play without a restart. Repeated requests are harmless.
   Unavailable hardware gives a clear failure and leaves desktop usable.
4. While wearing the headset, open the existing console through a remappable
   app control or visible menu, use VR text entry, and run `vr 0`. Provide
   an accessible exit route when tracking or focus is lost. Respect runtime
   reserved system controls.
5. While VR is active, the PC window shows a useful live view of the same
   session. Keyboard and mouse can control the game from the PC while the
   headset continues rendering. Headset and PC inputs use shared action and
   context owners. Define how simultaneous input, focus, pointer capture,
   camera look and text focus interact without duplicate actions.

## Investigation and issue deliverables

Trace startup, window rendering, XR submission, mirror composition, input
focus, terminal registration, status and exit through exact functions. Inspect
the current artifacts and journals. Check whether the PC mirror is a live
rendered view or a placeholder. Identify how keyboard/mouse reach the same
client while the XR session has focus. Test whether a VR-only exit is actually
reachable. Record hardware/runtime availability and unknowns.

Update the spec and append findings to `issue-8109043933b1`. Refine the
capability matrix and dependency-ordered tasks with owners, acceptance,
rollback and evidence. Specify event producers, fields, rates and falsifiers
for request versus completed state, mirror frames, desktop input accepted
while VR runs, controller console access and return to desktop. Reuse existing
events and add proposed names only where evidence is missing.

Prove the same build/run with a real headset and PC window. Exercise normal
launch, status, enter, exit from the headset, PC keyboard/mouse while VR is
active, VR input after PC interaction, focus loss, repeat commands and
re-entry. Verify the PC view and headset show the same evolving world.
Pin build, generation, runtime, headset, run and journals. Record technical
and human acceptance separately. A mirror screenshot or a successful command
response alone is insufficient.

Follow coordination and spec-first gates. Preserve other agents' work and
running processes. Do not start a build or change engine code during this
investigation pass. Report gaps, unresolved choices and the exact next task.
````

The coordinator appended the user requirement to issue-8109043933b1.
The changelog itself is new.
