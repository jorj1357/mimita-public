# Clarify fully Lua-authored poses

- Task ID: work-344848840ca7
- Session ID: work-344848840ca7
- Owner: lua-pose-clarify
- Issue: `issue-aba1be512746`
- Status: specification clarified; implementation and runtime proof pending.

## Requested behavior

The user clarified that players and NPCs should remain in a neutral standing
pose while moving unless Luau explicitly authors animation. The existing body
GLBs should remain usable. Jason is a tentative ffatest avatar candidate.

## Decision record

- Problem and evidence: generation 1465 exposes clip selection and movement
  policy, while native locomotion chooses states and can fall back to legacy
  animation. This does not provide a guaranteed neutral pose.
- Options considered: retaining the clip-only policy cannot express full
  authored poses. Disabling animation globally would change other modes.
- Chosen direction: specify an opt-in neutral pose and Luau-authored animation
  composition for players and NPCs, keeping existing modes unchanged.
- Falsifiable check: with motion enabled and no authored animation, the
  rendered rig remains neutral during movement; scripted poses then drive both
  actors without legacy fallback. See R-LUA-MOTION-05 for proof requirements.

## Changes and validation

Updated `docs/specs/movement/luau-player-npc-motion.md` and linked the
clarification to the existing animation and movement issues. No engine or
configuration changes, build, or runtime proof were performed in this session.
