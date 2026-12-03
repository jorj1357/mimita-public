# Handoff: shot funnel, queued fire, NPC stuck/swarm (combat lane)

Date: 2026-12-03. Lane: **shot-and-swarm**. Parallel lane: **perf-60-240**
(60 Hz / 240 FPS). Issue: `issue-8bfc1ca56222`.

Read first: `docs/specs/weapons/weapons.md` (queued fire),
`docs/specs/npc-behavior/npc-behavior.md` (hit registration, movement),
`docs/specs/debug-logging/debug-logging.md` (combat traceability),
`docs/specs/dev-loop/dev-loop.md` (live hot-reload testing).

## State at handoff (gen 983, verified live)

- NPC hit registration is fixed: run `20261203_172446` has 1,786 `npc.shot`
  with **735 `hit_entity`** (was 0 of 22,565), NPC→player damage 11
  (health 100→56). Keep the beam-vs-capsule fallback in
  `src/combat/weapon-fire-raycast.cpp` as a guard.
- Engagement is the remaining horde problem: `npc.attack-gate`
  `no_visible_target` 3,405 vs `eligible` 32.
- Shots are still eaten by cooldown: `weapon.attack.result` returns
  `next_allowed_fire_tick`; early requests are rejected and there is no queue.
- NPCs get stuck: `npc.root.pushout` 742 on solid 401 with 302 rejected;
  thousands of `npc.stuck-episode`.
- Corrections: server `movement.server-position-corrected` 1,496; client
  applied 791 with 2–4 m errors; snapshot chunk timeouts 65.
- `SERVER ACTUAL` in `perf_report` is dead code (`serverActualValid` never set);
  only `SERVER RX` shows.

## Tasks, in order

1. **Shot funnel** (no behavior change). Joinable `request_id` records:
   `weapon.attack.local_request` (client), `weapon.attack.received`,
   `weapon.attack.queued`, `weapon.attack.rejected{reason}`,
   `weapon.attack.fired{requested_tick,fired_tick,waited_ticks}`,
   `weapon.shot.hit{hit_entity,part,distance}`, `weapon.damage.applied`.
   Add 1 Hz `player.combat.window`: requested/queued/fired/rejected by reason/
   expired, queue depth, oldest wait, hit ratio, damage dealt/taken.
   Reasons: `cooldown`, `ammo`, `reloading`, `dead`, `suppressed`,
   `queue_full`, `expired`, `aim_invalid`, `mode_gate`, `unknown_reason`.
   Acceptance: every client request has exactly one terminal record.
2. **Queued fire**, wall-clock scheduler. Per player per weapon: depth-4 queue,
   250 ms max age, ammo reserved at enqueue; `last_fire_ms`, `cadence_ms`.
   Each tick: `while queue && now_ms >= last_fire_ms + cadence_ms && ammo > 0:
   fire(pop); last_fire_ms += cadence_ms;` (not `= now`). Never reject for
   “too early”. Client renders a dark-blue `QUEUED: N ticks` placeholder,
   converts it on `fired`, fades it on reject.
   Acceptance: same shots/s at 10 Hz and 60 Hz; no `cooldown` rejections.
3. **Low-tick validation and projectile ownership.** Validate against positions
   at the requested tick (short history for players and NPCs). Spawn the
   authoritative projectile only on commit; predicted projectiles stay
   client-local until confirmed. Damage once per `request_id`.
   Acceptance: at 1–10 Hz, no hit rejected, no damage mismatch, no
   spawn-then-despawn.
4. **Actual server Hz** in `perf_report`: add `server_hz_x10` and
   `server_p99_ms_x10` to the periodic snapshot header or a 1 Hz
   `server.stats`; client displays `SERVER ACTUAL: <hz> P99: <ms>` with a stale
   marker, RX kept separate. Needs one EXE/protocol build (human seal).
5. **NPC stuck and swarm.** Pushout must never be rejected when it clears
   penetration (try the next exit axis first); recovery after a bounded timeout
   to the last safe point; `npc.path.blocked{blocker_id}`,
   `npc.stuck-episode{reason,solid_id}`, `npc.recovery.teleport{ticks,solid}`.
   For `jugger_horde`: `direct_rush`, `dash_to_target`, persistent pursuit,
   squad slots around the juggernaut, no climb detour unless proven needed.
   Acceptance: no NPC stuck >1 s; `eligible` gate samples rise materially.

## File ownership

- **shot-and-swarm**: `src/combat/weapon-fire*`, `src/combat/weapon-system*`,
  `src/network/server-attack.cpp`, `src/network/server-packets.cpp`,
  `src/network/server-contact.cpp`, `src/entities/player*` hit/aim,
  `src/npc/npc.cpp`, `src/npc/npc-combat.cpp`, `src/npc/npc-utility.cpp`,
  `src/network/server-npcs.cpp`, `config/behavior-profiles.json`,
  `config/debuglogger.json`.
- **perf-60-240**: `src/perf/*`, `src/render/*`,
  `src/network/multiplayer-interpolation.cpp`, `src/npc/npc-nav-graph.*`,
  `src/npc/npc-navigator.cpp` perf-only, `src/physics/movement/*` collision
  perf, `src/network/server.cpp` (resident; seal).
- **Shared, ask first**: `config/behavior-profiles.json`, `src/npc/npc.cpp`,
  `src/network/server-npcs.cpp`, `src/network/server.cpp`,
  `src/npc/npc-navigator.cpp`. One owner at a time via
  `agent-coord edit begin/commit`.

## Coordination

- One shared live pair; do not stop the other lane’s run.
- One build request at a time; queue a build note before the first compiler
  input; read the postmortem after every build.
- `sync`/`board` each activation; record activity with paths and blocker.
- Shared-file conflict: one bounded message with the exact path and evidence,
  then the smallest change if no reply within one build cycle.

## Commands

```
python devscripts/agent-coord.py begin --agent shot-and-swarm --task "..."
python devscripts/agent-coord.py sync
python devscripts/dev-loop.py --status
python devscripts/dev-loop.py --start-test-run --test-profile networking-validation \
  --test-launch-mode 44 --test-map dust2cyberiav4 \
  --test-build-id 2026-12-02T11:50:21.385428Z --test-game-generation <gen>
python devscripts/dev-loop.py --stop-test-run <run>
```
