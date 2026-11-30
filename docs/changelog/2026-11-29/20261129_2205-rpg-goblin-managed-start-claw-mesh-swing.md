# RPG goblin handoff: managed round start, claw mesh, authored swing

- Timestamp: `2026-11-29T22:05:00Z`
- Agent: `rpg-goblin-next` (interactive session; co-worked with the agent-wake
  session of the same handoff)
- Issue: `issue-f671d8d149fd`; friction: `issue-eb93e2a0f547`
- Handoff: `docs/handoffs/2026-11-29-rpg-goblin-next-agent-handoff.md`
- User context: `ctx-ca79fa5a6f79` ("docs/handoffs/2026-11-29-rpg-goblin-next-agent-handoff.md can u do tihs totally?")
- Result: Tasks 1 and 2 are runtime-proven; Task 3 is wired and fires on the
  server, with the red active-phase flash still awaiting a human visual check.

## Task 1 — `rpg_goblin` now starts rounds

Root cause, corrected from the handoff: the shared managed lifecycle was
selected from a hardcoded mode-name list (`ffa`, `tdm`, `bloodtest`,
`npc_waves`, persistent spawns, generic win conditions). `goblin_test` matched
none of them, so the tick fell through to the 1v1 duel machine, which has no
`INTERMISSION` case. The authoritative phase stayed
`DUEL_PHASE_INTERMISSION` (4) forever and the only lifecycle journal event was
`gamemode.match.configured`; the walk-only NPCs were the startup spawns, not a
round roster. Re-running `modestart 25` reproduced the same silence, confirming
the classification, not the launch, was wrong.

Fix, in the working tree: a mode whose gamemode config declares
`npc_spawn.policy = team_roster` is on the shared lifecycle, so a newly
registered community mode starts rounds from data instead of a name branch.
This session added one bounded `gamemode.lifecycle.classified` event per match
(mode, registry presence, spawn policy, win/victory condition, objective
rounds, phase, map-only, enabled, teams, active players, NPC count) so the same
silent fall-through cannot hide again. The contract is recorded in
`docs/specs/gamemodes/rpg.md` ("Managed mode lifecycle").

Evidence, pinned generation 905, run `20261129_214849`, status **online**:

| Boundary | Event |
|---|---|
| waiting for client | server `network.mode.start` stage=waiting, tick 599 |
| countdown | `match.countdown.start` tick 1199, `network.mode.start` stage=countdown |
| GO | `match.countdown.complete` tick 1360; client phase=7 |
| active | server `network.mode.start` stage=active tick 1406, participants=10, npcs=9 |

Client `network.mode.start` observed phase 4 → 1 → 7 → 2 itself. Proof record:
`evidence-51bfb6b2b64a` (`network.mode.start`, generation 905).

Follow-up found during acceptance: the shared `reconcileTeamRosterNpc` path
broadcasts the roster NPC mirror before the real body exists, so the client
binds actors 200004+ with an empty avatar identity
(`client.npc.avatar.bind` `fallback_reason: "empty_identity"`) and renders the
default model; the claws and role still work. The mirror now carries the
team's authored `npc_role` (else `role`) avatar at creation in
`src/network/server-gamemode.cpp`. That fix and the classification diagnostic
are **not yet compiled or proven**: the shared tree currently fails to build
because a concurrent packet change makes `SnapshotPacket` 121232 bytes against
a 32768-byte receive buffer (`src/network/schema/packet-gamemode.h:334`). Last
good published generation is 905.

## Task 2 — real claw mesh

`assets/objects/weapons/goblin-claws.glb` is a new GLB (1 mesh, 90 vertices,
1 material; bounds x −0.05..0.90, y ±0.22, z −0.20..0.09, so it is elongated
along its longest axis as the attachment resolver expects) and
`config/weapons/monster_goblin_claws/config.json` points `model.path` at it.
On the pinned run there were zero `weapon.contact.pose_unavailable` events,
`weapon.contact.shape` derived base/tip capsules 0.31–0.89 m with radius ~0.08,
and `server.damage.applied` landed from startup goblin 1000 (4 dmg, head) and
roster goblin 200008 (11 dmg, torso).

## Task 3 — authored swing and active-phase tint

The claws now carry a presentation-only `claw_swing` action (windup 6, active 8,
recovery 12 ticks, procedural right-arm/torso pose, swing audio) with
`animation_only: true`; the physical-contact path remains the damage owner.
Server journal shows `weapon.action.start` (`action=claw_swing`,
`weapon=monster_goblin_claws`, `animation_only=true`) on NPC 1000 and roster
NPCs 200004+, and the client loaded the moveset (`action_count=1`,
hash 302977160). The red flash is wired in `src/entities/player-render.cpp`
(right-arm skin tint while the replicated pose state ends in `_active`) with the
phase string produced for animation-only sets in
`src/network/multiplayer-interpolation.cpp`. **A human visual check of the red
active window, the swing motion, and the ragdoll/blood death is still required**
before Task 3 is accepted.

## Observations for follow-up

- Roster goblins currently render the default model until the avatar identity
  fix above is built and proven. The authored identity is otherwise correct
  (`npc.roster-profile-resolved` role=goblin, weapon set 34, claws).
- The mode keeps the 5 startup NPCs and adds 4 roster goblins (9 total) even
  though `npc_spawn.max_count = 4`. Decide whether an RPG mode should clear
  startup NPCs.
- The local human avatar falls back `goblin` → `abusiveboy` through the mode
  avatar group (`client.avatar.policy_fallback`); expected, but worth
  documenting for the RPG mode.
- Two build attempts failed at the packet codegen gate because a peer was
  saving packet sources during the request window; the failed attempt consumed
  the queued build note. Recorded as `issue-eb93e2a0f547`.
- The dev-loop launch reconciliation stopped an unrelated `Vehicle Freeplay`
  client (run `20261129_213657`, pid 17952) while this session launched a run;
  disclosed to `rocket-rl-parity` with the event evidence. Its server was
  retained.

## Still open

Reward-on-kill remains owned by `rpg-data-saving-implementation`. The later RPG
slices (per-world overrides, materials, surface footsteps, inventory/shop,
drop/pickup, NPC chat, Luau) are not started by this session.
