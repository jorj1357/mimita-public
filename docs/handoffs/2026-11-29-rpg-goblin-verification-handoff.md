# RPG goblin — verification handoff (Tasks 1-3 follow-up)

- **From:** `rpg-goblin-next` (interactive session `ses_dd6c8f6e2ffe`)
- **Date:** 2026-11-29 22:20Z
- **Issue:** `issue-f671d8d149fd`; blocker thread: `issue-29115dfd03db`
  (message `msg-16b5690d9d68`)
- **Changelog:** `docs/changelog/2026-11-29/20261129_2205-rpg-goblin-managed-start-claw-mesh-swing.md`
- **Spec:** `docs/specs/gamemodes/rpg.md` ("Managed mode lifecycle", "Decision log")

## Proven already (do not redo)

Pinned generation 905, run `20261129_214849`, dev-loop status **online**:

- server `gamemode.match.configured` -> `match.countdown.start` (tick 1199) ->
  `match.countdown.complete` (tick 1360) -> `network.mode.start` stage=active
  (tick 1406, participants=10); client observed phases 4 -> 1 -> 7 -> 2;
- roster NPCs `npc.roster-profile-resolved` role=goblin, weapon set 34,
  `weapon.action.start` claw_swing on 200004+, `server.damage.applied` from
  roster goblin 200008 (11 dmg);
- claw mesh: zero `weapon.contact.pose_unavailable`, contact capsule derived
  from `assets/objects/weapons/goblin-claws.glb`;
- proof record `evidence-51bfb6b2b64a`, task proof
  `task-proof-8e33d6f635dd` (verify against `server-01/events-0001.jsonl`,
  because the 100 MB journal rolled into a segment).

## Unverified changes in the working tree (blocked)

1. `src/network/server-gamemode.cpp` — `gamemode.lifecycle.classified`
   diagnostic, one event per match (mode, registry presence, spawn policy,
   win/victory, objective rounds, phase, map-only, enabled, teams, active
   players, NPC count). Purpose: a managed mode must never silently fall
   through into the 1v1 duel machine again.
2. `src/network/server-gamemode.cpp` — `reconcileTeamRosterNpc` sets
   `npc.avatarName` from the team's authored `npc_role` (else `role`) avatar at
   mirror creation. Root cause: the mirror is broadcast before the real body
   exists, the client binds actors 200004+ with
   `client.npc.avatar.bind fallback_reason=empty_identity`, and NPCs never
   re-bind to an avatar that arrives after the first snapshot. Without this, the
   four roster goblins render as the default model even though they have role
   goblin, 90 HP and claws.
3. `src/network/multiplayer-tick.cpp` — build repair: the TU-local anonymous
   `copyName` collided with the `server.h` declaration; renamed to
   `copyTickName` (definition + one call site). Owner `rpg-profile-sync` holds
   the lease and was notified (`msg-ee830a465a9a`).

## Current blocker (not ours to design)

The shared tree does not compile: `src/network/schema/packet-gamemode.h:334`
`static_assert(sizeof(SnapshotPacket) < MAX_RECEIVE_PACKET_BYTES)` reduces to
`121232 < 32768` after a concurrent packet change (`src/network/schema/
packet-rpg-profile.h`, `src/network/packets.h`, owner `rpg-profile-sync`).
Build attempts fail in compile (`game-dll-20261129T2215...`). Last published
generation is 905. Do not shrink or split the snapshot without the packet owner.

## Next steps

1. Wait for `rpg-profile-sync` to restore the packet size (watch
   `dev-loop --status` until `game-build status` is not `failed`, or their
   reply).
2. `python devscripts/packet_registry_codegen.py` immediately before the build;
   file/approve an `integration` request for `src/network/server-gamemode.cpp`
   and seal with `dev-loop --request agent-build`. The build note
   `1f5fbccefbcc` is already queued for the avatar change.
3. Run mode 77 pinned to the new generation and require:
   - `gamemode.lifecycle.classified` `managed_lifecycle:true`,
     `npc_spawn_policy=team_roster`;
   - `client.npc.avatar.bind` for 200004+ with `avatar:"goblin"`,
     `fallback_reason:"none"` (this is the avatar fix's proof);
   - still `network.mode.start` stage=active and the dev-loop run online.
4. Human visual check: goblins in the green/brown avatar, claws, red right arm
   only during the active window, ragdoll death with blood.
5. Then record proof and close Task 3.

## Ownership traps

- `src/network/server-npcs.cpp` and `src/npc/*` belong to
  `horde-npc-stationary-fix`.
- `src/rpg/*`, `src/terminal/rpg-profile-commands.cpp`, packet schema and
  `src/network/multiplayer-tick.cpp` belong to `rpg-profile-sync`.
- `userdata/` is gitignored; RPG profiles move to the per-user world root.
- The dev-loop launch reconciliation killed an unrelated `Vehicle Freeplay`
  client earlier; disclosed to `rocket-rl-parity` (`msg-6e6ad0a6539e`).
