# Animation editor M2/M3 handoff

- Task/agent: `animation-m2-m3-handoff`
- Date, time, timezone: 2026-11-28T22:30Z, ISO 8601
- Status: documentation only; no source, build, or runtime change
- Related: `issue-2d4032ac8044` (umbrella), `issue-f9d02184d3dd` (local
  prediction), `issue-bddc51d31e8b` (visible=hit)

## Requested behavior

- Hand M2 (part gizmos, keyframes, undo, override save/reload) and M3
  (procedural/IK: feet, aim, head/torso, tether, weapon clearance) to the next
  agent.
- Include the small M1 fixes: unique gizmo button IDs and routing terminal
  `anim_play`/`anim_stop`/`anim_scrub` through `MapEditor`.
- Clarify whether M2/M3 are the animation smoothing edits: M3 is the IK/aim/
  feet/pose-layer smoothing work; local-player network snapping remains
  `issue-f9d02184d3dd`.

## Files added

- `docs/handoffs/2026-11-28-animation-editor-m2-m3-handoff.md`

## Current evidence used

- Generation 836 published the M1 files:
  - DLL SHA-256
    `ab0801facf9c8f6e4d7ac112476e8236c95f1e23d0ddb5ac95a4e970c1f0b022`
  - changed `src/entities/aim-commands.cpp`,
    `src/mapeditor/map-editor.cpp`, `src/mapeditor/map-editor.h`.
- Run `20261128_221052` proved `editor.anim.open/play/stop`,
  `editor.gizmo` 2/3/4, `anim.editor` command events, `agent.gui.scan`
  (37 widgets), and `agent.gui.button` Play/Step/Stop clicks.
- Proof records: `evidence-e5dc4b193c00`, `evidence-6fb1c9969cd5`,
  `evidence-bbb6f7e8db21`, `evidence-3af08a7e5416`,
  `evidence-f74f2036850b`, `evidence-f6558cc982e6`.
- The test run was stopped after evidence; journals are preserved.

## Clarification recorded

- M2 is editor functionality, not runtime smoothing.
- M3 is the pose-layer solution: foot IK, arm/head aim, torso lean, 0.01 m
  tether, and weapon clearance, evaluated at fixed tick and interpolated.
- M3 does **not** fix the local player reading a corrected/server transform.
  That is `issue-f9d02184d3dd`. “100% smooth body” needs both owners.
- M3 is not visible=hit; that is `issue-bddc51d31e8b`.

## Validation

- Documentation link check: the handoff references existing specs, issues,
  and paths.
- No C++ source, config, build, or runtime was changed by this session.
- No build or runtime proof is claimed for M2/M3.

## Next

1. Read the handoff and run `agent-coord sync`/`board`.
2. Implement Item 0 fixes.
3. Implement M2 keyframes/overrides.
4. Implement M3 foot IK, aim, head/torso, tether, and weapon clearance.
5. Keep prediction and visible=hit as separate issues.
