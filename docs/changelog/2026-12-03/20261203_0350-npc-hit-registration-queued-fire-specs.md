# 2026-12-03T03:50Z — NPC hit registration fix, queued-fire specs, live hot-reload testing

Agent: `horde-perf-3`. Issue: `issue-8bfc1ca56222`. Context: user report that
juggernaut bullets pass through the player and do no damage, that player shots
are eaten by server timing, and that position corrections bounce actors.

## Root cause proven from the live session

Live run `20261203_031017` (gen 976, `jugger_horde`, `dust2cyberiav4`, 99 NPCs,
client + server kept alive for hot reload):

- `npc.shot` fired **22,565**, `hit_entity=true` **0**, mirror damage **0**,
  `npc.damage-sync` **0**.
- `server.damage.applied` 4, all `attacker_type=player`; all 3,204 NPC
  projectiles were team 0; juggernauts (team 1) use hitscan.
- Attack gates: `no_visible_target` 7,678 vs `eligible` 31, LOS 8.5 %. Live A/B
  `max_attackers_per_target` 32 -> 3 moved LOS 8.5 -> 13.1 % and eligible
  31 -> 58, so the slot cap is not the main limiter.
- Corrections: server `movement.server-position-corrected` 1,496; client
  `movement.position-correction.applied` 791 with 2-4 m errors;
  `actor.collision.reconcile` 488; `npc.root.pushout` 742 (solid 401, 302
  rejected); client snapshot chunk timeouts 65.

Code cause: NPC combat fires into a `Player` mirror. The mirror has no body
parts, so `collideBeam` falls back to `standardPlayerBodyTemplate()`; that
template is empty in this process, so the beam has no target boxes and can only
hit world geometry. The same path is why NPCs never damage each other.

## Specs written first (2026-12-03)

- `docs/specs/weapons/weapons.md` — queued fire, depth 4 / 250 ms, ammo
  reservation, client dark-blue queued placeholder with tick countdown, and
  wall-clock cadence so fire rate is independent of server tick rate.
- `docs/specs/npc-behavior/npc-behavior.md` — NPC shot hit registration must
  always test a target hitbox; capsule fallback; one-shot
  `weapon.trace.no-target-hitbox`.
- `docs/specs/debug-logging/debug-logging.md` — combat traceability fields and
  the 1 Hz `player.combat.window` summary.
- `docs/specs/dev-loop/dev-loop.md` — live hot-reload testing is the default
  method: keep at least one client + server pair alive, activate new
  generations, compare before/after windows in the same journal.
- `docs/specs/performance/performance.md` — 999-actor capacity target at 60 Hz
  server / 240 FPS client, with a full dashing/shooting/running stress run.

## Implemented (build request pending)

- `src/combat/weapon-fire-raycast.cpp`: when the mirror target has no body parts
  and the template is empty, test a server-only box around the mirror capsule,
  set the hit part/normal/position, and emit one-shot
  `weapon.trace.no-target-hitbox` with `template_parts` and `target_pos`.
- Build note queued (`21aa268aafd2`), request `build-request-9a80ea6a6da4`
  (one TU). Not built yet: auto-approval was blocked by an active peer
  (`rl-live-proof`); the request is `proposed` and the two asks are recorded.

## Live hot reload proven

Enabling `npc_combat` to `important` in `config/debuglogger.json` took effect on
the running pair without a restart and `npc.attack-gate` events appeared in the
same run journal. Client pid 23308 / server pid 21408 were left running.

## Parked

The climb-step A/B (`climb_step_enabled`) was reverted before the build because
the `npc-behavior.h` change has a 100-source fanout and the previous build
attempt timed out at 1080 s under host load. Reapply it as its own build when
the host is quiet.

## Next steps

1. Approve `build-request-9a80ea6a6da4` when the peer is idle; hot reload the
   live pair; confirm `npc.shot.hit_entity=true` and `npc.damage-sync`.
2. Implement the queued-fire server queue + client queued placeholder per the
   weapons spec (request ids, wall-clock cadence, depth 4).
3. Add `player.combat.window` and correction-reason fields.
4. Reapply the climb A/B, then the 999-actor stress target.


## Verified on gen 983 (hot reload, same live pair)

The mirror fallback was upgraded from an AABB to an exact beam-vs-capsule test
(segment-segment closest approach, capsule inflated by beam thickness) in
src/combat/weapon-fire-raycast.cpp.

Live horde run 20261203_172446 (gen 983, dust2, 99 NPCs, client+server alive):

- before: 22,565 
pc.shot, 0 hit_entity;
- after: 1,786 
pc.shot, **735 hit_entity** (41 %), 0
  weapon.trace.no-target-hitbox (the template was available after the reload,
  so the fallback was not even needed in this process);
- server.damage.applied from NPCs: **11** (health 100 -> 99 -> 98 -> 56), plus
  8 player->NPC hits.
- Attack gates still show 
o_visible_target 3,405 vs ligible 32, so the
  remaining horde problem is engagement/LOS, not hit registration.
