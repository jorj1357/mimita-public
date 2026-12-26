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
