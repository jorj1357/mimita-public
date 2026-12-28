# Luau-authored TDM — slice 1 runtime evidence

Issue: `issue-734b62c71cd1`
Spec: `docs/specs/gamemodes/luau-authored-teamdeathmatch.md`
Date: 2026-12-28

## Build and pinned run

- Build request: `build-request-df3c6a89cdf6`
- Build attempt: `game-dll-20261228T032021826578Z-6d5030`
- Published generation: 1674 (artifact was later pruned by subsequent builds).
- Tested artifact: generation 1682, `build/game/generation-1682/game-g1682.dll`,
  SHA-256 `d2182aac8be5df430dcfcd88308988fa703a7630643b15275eb6f8179a426ce4`.
  Current generation 1682 reused the compiled object cache from the requested
  generation and is the retained artifact available for the test run.
- EXE build/artifact: `2026-12-27T19:28:18.986367Z`, SHA-256
  `96df71e6d7c91deafc7d13e43603116b4b7b6df92c63e77c143836e1243b9aec`.
- Isolated run: `20261228_042522`.
- Map/mode: `atdm`, `team_deathmatch`, gamemode `tdm`, 8 server NPCs.
- Server journal: `logs/2026-12-28/20261228_042522/server-01/events.jsonl`.
- Client journals: `logs/2026-12-28/20261228_042522/client-01/events.jsonl` and
  `client-02/events.jsonl`.

## Script identity

Initial bundled script `scripts/modes/tdm/init.luau`, SHA-256
`5ba5a60c687cd6e06bc7d9b5df3ff4f99984089db8f7f0281f980f15b2815eb9`.
Loaded project copy path inside the server: `scripts/tdm.luau`, project
`tdm-luau`.

Observed events:

- `luau.tdm.project_loaded`: once, project `tdm-luau`, script hash `5ba5…`.
- `luau.script.loaded`: once, server context, path `scripts/tdm.luau`, hash
  `5ba5…`.
- `motion.policy.activated`: revision 1, hash `5ba5…`, ground speed 18.0.
- `luau.world.npc_move_input`: 4608 accepted rows from living NPCs with
  `script_id=tdm-main`, hash `5ba5…`.
- `npc.move-input.applied`: 4203 rows; `npc.move-input.outcome`: 4599 rows.
- `motion.movement.sample`: 877 samples, policy revision 1, TDM ground speed
  reached 18.0 m/s.

## Live edit

The live project copy was edited while the run remained active:

- Changed `ground_speed` 18.0 -> 11.0, `engage_distance_m` 4.5 -> 10.0,
  `limb_amplitude_deg` 12 -> 30.
- New live hash: `748b723813f7050a603b03fe0ea95d112ca016530c70421061382100faa6d63d`.
- Tick 9406: `luau.script.reloaded` hash `5ba5…` -> `748b…`; same tick
  `motion.policy.activated` revision 2 with ground speed 11.0.
- After reload: 1368 further `luau.world.npc_move_input` rows carried hash
  `748b…`; 20 `motion.movement.sample` rows carried policy revision 2 and
  observed 11.0 m/s samples; the NPC input vectors changed.
- The copy was restored to the bundled source hash `5ba5…` at tick 13656
  (`luau.script.reloaded` back to `5ba5…`).

## Two clients

- `client-01`: local player 1, latest observed `remote_players=1`,
  `remote_npcs=8`, authoritative spawn accepted with generation 17.
- `client-02`: local player 2, latest observed `remote_players=1`,
  `remote_npcs=8`, authoritative spawn accepted with generation 2.
- Both clients received server snapshots and loaded the pinned generation
  1682. Snapshot miss counters were non-zero during the busy shared build
  window (client-01 38, client-02 177); this is recorded as a measurement
  limitation, not a clean snapshot-health proof.

## Remaining gap found during proof

- No `anim.script.activated` or `anim.script.pose_applied` rows occurred.
  `animation.rig_info` returned raw skeleton node names, while TDM avatars
  expose canonical limb names (`head`, `torso`, `leftArm`, `rightArm`,
  `leftLeg`, `rightLeg`) as physical body parts. The script therefore never
  found a limb name to claim.
- Proposed disjoint patch `.dev/patches/lua-tdm-rig-info.patch` updates
  `describeRig` in `src/entities/player-animation.cpp` to append valid
  physical-part names to `RigInfo::nodes`; it is waiting on the lease owner
  `header-fanout-b6-8`. Limb proof remains open until that patch builds and
  runs.
- Client-visible replication of Luau-owned limb poses is still not
  implemented.
- Match lifecycle, scoring, map picker/voting and weapon authoring remain
  native and are not claimed as migrated by this slice.
