# TDM full Luau pose ownership and live reload

- Session: codex-tdm-lua-animation
- Agent: tdm-lua-animation
- Context: ctx-d1346ed9b04e
- Status: partial visual acceptance, issue-20cff49865e3 remains open

## Decision record

The user reported animation jitter and requested full Luau control live.
TDM staggered three pose submissions across the roster, and remote clients
evaluated legacy procedural animation before applying the received pose.
The full-pose client path could retain unlisted legacy node transforms.
Select the existing Luau claim and replication path, refresh the whole
roster together, skip legacy remote evaluation while a Luau pose is active,
and reset unlisted nodes and gait root offset. Raising the refresh rate alone
would retain competing native work. Removing legacy animation globally would
break modes without Luau claims. Check that full claims report zero legacy
contribution, live reload changes the script hash, and client presentation
remains continuous. Roll back the specific changes below if those checks fail.

Specification decision
`docs/specs/gamemodes/luau-authored-teamdeathmatch.md:111-127`,
`R-TDM-LUAU-RIG-01`.

## Exact changes

- `scripts/modes/tdm/init.luau:460-502` and the editable
  `WorldProjects/tdm-luau/working/scripts/tdm.luau` received the same changes.
  Removed `if claimsThisTick >= 2 then break end` and
  `local budget = math.min(3, #living)`. Claims and poses now iterate
  `for i = 1, #living do`. Replaced `local wave = math.sin(tick * 0.12)`
  and `local phase = tick * 0.12 + (id % 5) * 0.4 + n * 0.6`
  with `local poseTick = math.floor(mimita.world.get_time() * 60.0 + 0.5)`,
  `local wave = math.sin(poseTick * 0.12)` and
  `local phase = poseTick * 0.12 + (id % 5) * 0.4 + n * 0.6`.
  Added `world.get_time` to the capability header.
- `src/network/multiplayer-interpolation.cpp:1147,2389-2396,2429-2436,2623-2643`
  previously called `player.updateProceduralAnimation(` unconditionally.
  Now `if (!luauPoseOwned)` guards it, and
  `if (!luauPoseOwned && player.isNpcActor && LuauMotionPolicy::proceduralRagdollActive() &&`
  guards remote aim. The original five-argument entry point is retained
  for initial snapshot creation.
- `src/entities/player-animation.cpp:852,1029-1032,1059,1126` previously
  retained the gait offset and unlisted client nodes. Added
  `AnimGait::setScriptRenderRootOffset(player, 0.0f);` and
  `skeleton.nodes[i].localTransform = i < skeleton.restLocalTransforms.size()`
  with the rest transform or identity for each node.
- `docs/specs/gamemodes/luau-authored-teamdeathmatch.md:111-127`
  adds the whole-roster and server-clock contract under `R-TDM-LUAU-RIG-01`.
- New issue file for `issue-20cff49865e3` had no previous text.
  It records the user report and remaining visual verification.

## Evidence

Build generation 1764, hash
`d81e57a43d62325cea952c6c293743ae4e48e619f84e867a4974b4dde789b5853f`.
Postmortem `.dev/build-timings/game-dll-20261231T193735273570Z-370d4c.json`.
Build 34.16 s, source preflight 22.50 s, link 4.97 s. Preflight dominated;
review its scan measurements before a future build. The initial build failed
because the original five-argument caller lacked its entry point. It was
restored before the successful build.

Live visible-configured TDM run `20261231_193825` remains online for review.
Server journal `logs/2026-12-31/20261231_193825/server-01/events-0003.jsonl`
recorded a live reload at tick 4933 in 12 ms with zero rejections, followed
by 11 full Luau claims. A later 5,060-sample check matched the authored
head rotation within 0.000001 degrees and reported legacy contribution 0.
The client journal in the same run's `client-01` records mode-5 poses
for 11 actors. It also reports `anim.pose.snap` step-over-budget warnings.
Their cause and visual continuity remain unverified. The Windows
computer-use window inventory did not expose the game window for visual
inspection. Human review remains open.
