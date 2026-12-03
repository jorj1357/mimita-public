# Handoff: NPC hit registration, queued fire, live hot-reload testing

Date: 2026-12-03. Previous agent: `horde-perf-3`. Issue:
`issue-8bfc1ca56222`. Specs: `weapons.md`, `npc-behavior.md`,
`debug-logging.md`, `dev-loop.md`, `performance.md`.

## State

- Live pair used for the investigation: run `20261203_031017` (gen 976, 99
  NPCs, `jugger_horde`, `dust2cyberiav4`). It is no longer running; a different
  pair (`20261203_034054`, client 24244 / server 3684) was left untouched.
- **gen 979 build is in flight** (`game-dll-20261203T034313557380Z-926bbe`,
  source_generation 10). It is slow because the pending source set includes a
  reverted `npc-behavior.h` change that touched 100 TUs; the previous attempt
  timed out at 1080 s. Check `dev-loop.py --status`; if it failed, re-request
  one build and hot reload the live pair.
- The one-TU fix in `src/combat/weapon-fire-raycast.cpp` is approved and in
  that build (`build-request-9a80ea6a6da4`).

## Root cause (proven)

`npc.shot` fired 22,565 in the live session with **0** `hit_entity`, **0**
mirror damage, **0** `npc.damage-sync`. NPC combat fires into a `Player`
mirror; the mirror has no body parts, so `collideBeam` falls back to
`standardPlayerBodyTemplate()`; that template is empty in the process, so the
beam has no target boxes and only hits world geometry. This is why juggernaut
bullets pass through the player and why NPCs never damage each other.

Fix implemented in `weapon-fire-raycast.cpp`: when the mirror has no parts and
the template is empty, test a server-only box around the mirror capsule and emit
one-shot `weapon.trace.no-target-hitbox` with `template_parts` and `target_pos`.

## Also measured in the live session

- Attack gates: `no_visible_target` 7,678 vs `eligible` 31; LOS 8.5 %.
  Live A/B `max_attackers_per_target` 32 -> 3: LOS 8.5 -> 13.1 %, eligible
  31 -> 58. Slot cap is not the main limiter.
- Corrections: server `movement.server-position-corrected` 1,496; client
  `position-correction.applied` 791 (2–4 m errors); `actor.collision.reconcile`
  488; `npc.root.pushout` 742 (solid 401); snapshot chunk timeouts 65.
- Player fire: server returns `next_allowed_fire_tick` and drops early
  requests; there is no queue.

## Specs written (2026-12-03)

- `weapons.md`: queued fire (depth 4 / 250 ms), ammo reservation, client
  dark-blue `QUEUED: N ticks` placeholder, wall-clock cadence so fire rate is
  independent of server tick rate, request-id events.
- `npc-behavior.md`: hit registration rules + rocket jump, air strafe, bhop,
  down-dash/slope repertoire (rocket jump section added earlier).
- `debug-logging.md`: combat traceability fields, `player.combat.window` 1 Hz,
  correction reason fields.
- `dev-loop.md`: live hot-reload testing is the default; keep ≥1 client+server
  pair, activate new generations, compare before/after windows in one journal.
- `performance.md`: 999-actor capacity target at 60 Hz / 240 FPS with a
  full-activity stress run.

## Proved

Live hot reload works: changing `config/debuglogger.json` (`npc_combat` to
`important`) applied to the running pair without a restart and
`npc.attack-gate` events appeared in the same run journal.

## Next steps

1. Confirm gen 979 published; keep one client+server pair alive and always
   focused for client measurements.
2. Verify `npc.shot.hit_entity=true`, `npc.damage-sync`, and
   `server.damage.applied` with `attacker_type=npc` after the hot reload. If
   still zero, check `weapon.trace.no-target-hitbox` (`template_parts`).
3. Implement the queued-fire server queue + client placeholder from the
   weapons spec; add `player.combat.window` and correction-reason fields.
4. Reapply the climb-step A/B as its own build (header fanout 100) when the
   host is quiet; then the 999-actor stress run.

## Commands

```
python devscripts/agent-coord.py --agent <you> sync
python devscripts/dev-loop.py --status
python devscripts/dev-loop.py --start-test-run --test-profile networking-validation \
  --test-launch-mode 44 --test-map dust2cyberiav4 \
  --test-build-id 2026-12-02T11:50:21.385428Z --test-game-generation <gen>
python devscripts/dev-loop.py --stop-test-run <run>
```
