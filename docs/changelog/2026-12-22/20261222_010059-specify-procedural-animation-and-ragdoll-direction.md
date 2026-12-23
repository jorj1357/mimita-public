# Specify procedural animation and ragdoll direction

- Task ID: work-f630f2ae0479
- Session ID: work-f630f2ae0479
- Owner: procedural-animation-issue
- Issue: issue-00cc93774728
- Status: issue ready for implementation; runtime work pending.

## Requested behavior

Expand ffatest with Lua-authored look tracking, planted-foot stepping and
look-driven ragdoll motion for players and NPCs. C++ may provide raycasts,
IK and physics primitives. Model creation is deferred.

## Decision record

- Problem: generation 1465 proved clip selection and movement policy, while
  the creator wants procedural poses and physical body motion.
- Options considered: clip selection alone cannot express the requested
  behavior. A global change would affect existing modes.
- Chosen option: specify an opt-in ffatest policy using the existing pose
  owner and bounded engine primitives, with Luau authoring.
- Falsifiable check: pinned player and NPC runs show look response, planted
  feet and stable ragdoll transitions with live script reload. Default modes
  retain their behavior.

## Changes and validation

Created the full issue through agent-issue.py with six dependent tasks and
linked related issues. Updated the animation specification decision log.
Issue readiness reports 10/10. No engine changes, build or runtime proof
were performed.
