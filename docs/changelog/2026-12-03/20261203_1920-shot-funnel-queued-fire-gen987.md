# Shot funnel + wall-clock queued fire (gen987)

Date: 2026-12-03. Lane: shot-and-swarm (handoff
`docs/handoffs/2026-12-03-shot-queue-and-npc-stuck-handoff.md`, tasks 1-2).
Issues: `issue-058f36d86d25` (late legal requests rejected by cooldown),
`issue-8bfc1ca56222` (perf parent), `issue-d2a8614db704` (client never observes
active phase, proof blocker).

## What changed

- **Shot funnel.** Client owns `weapon.attack.local_request` at the network
  request-id owner (`mpSendAttackRequest`) and `weapon.attack.local_result` on
  the terminal packet. Server adds `weapon.attack.received`, `queued`, `fired`
  (`requested_tick`, `fired_tick`, `waited_ticks`), `rejected`
  (`reason`, `reason_code`), `weapon.shot.hit` (`hit_entity`, part, distance),
  and the 1 Hz `player.combat.window` (requested/queued/fired/rejected by
  reason/expired, queue depth, oldest wait, hit ratio, damage dealt/taken).
  `server.damage.applied` now carries `request_id`. The terminal command record
  was renamed to `weapon.attack.command` so it cannot collide with the funnel.
- **Queued fire.** `ServerWeaponRuntime` owns `lastFireMs`, `cadenceMs`, and a
  depth-4 queued-request array. An early request is queued (250 ms max age,
  deduped against the client's 50 ms retries) and drained from the world tick
  through the same `handleAttackRequest` path. Cadence is wall-clock;
  `lastFireMs += cadenceMs`, not `= now`. Queued shots use the request-time
  rewind tick and the shooter's pose at that tick. Ammo is reserved/refunded on
  the server's informational counter; the client remains clip-authoritative.
  `nextAllowedFireTick` stays populated as a tick deadline for client
  prediction.
- **Reuse, not rebuild.** Task 3's player/NPC rewind history, client-first
  claims, predicted-projectile adoption/rollback, and `contactId == requestId`
  damage dedupe were already implemented and are reused. No protocol change.
- New test profile `devscripts/dev-profiles/combat-funnel.json` (readiness
  without the match-start gate) for focused combat runs.

Files: `src/network/server.h`, `server-attack.cpp`, `server-players.cpp`,
`server-damage.cpp`, `server-projectiles.cpp`, `multiplayer-packets.cpp`,
`multiplayer-projectiles.cpp`, `src/game/server-runtime-module.cpp`,
`src/terminal/weapon-commands.cpp`, `src/engine/engine-tick-ui-game-hud.cpp`,
`docs/specs/weapons/weapons.md`, plus the test profile.

## Build evidence

- Attempt `game-dll-20261203T185334678445Z-fba98d`: **published generation
  987**, exit 0, 206.9 s, 60 sources compiled, under the 240 s note budget.
  `src/network/server.h` fanout is 77 sources; the build stayed inside budget
  after worker capacity ramped to 8. Postmortem suggests no action beyond the
  normal fanout cost.
- Current `build/game/current.json` generation 987, status ok; changed sources
  include the ten combat files above.
- The earlier attempt `ffecfc` timed out at 1080 s while host-saturated; it did
  not publish and is not claimed as evidence.
- The follow-up `weapon.attack.received` + HUD edits **compiled** in attempt
  `game-dll-20261203T192501978510Z-581dc4` (`server-attack.cpp` 63.7 s,
  `engine-tick-ui-game-hud.cpp` 53.7 s), but that attempt was aborted under
  `stop_requested`/host memory pressure and did **not** publish. They are not
  in gen987.

## Runtime evidence (partial)

Run `20261203_191244` (gen987, isolated counterstrike, `dust2cyberiav4`):
42 client `weapon.attack.local_request` → 42 server `weapon.attack.result` →
42 `weapon.attack.rejected{spawn_invalid}`. Every unique request had exactly
one terminal record, and the 1 Hz windows reported `requested`/`rejected` with
`rejected_by_reason={"spawn_invalid": N}`. This proves the terminal-record
acceptance for the reject path.

**Not proven yet:** `fired`/`queued` at a low server tick. The client's spawn
generation advanced 1→3 while the reliable spawn activations were lost; the
server cached every attack as `spawn_invalid` (request and server generation
both 3, `spawn_state` not Active). `network.server.reliable-event.delivery-degraded`
reports `attempts-exhausted` for packet types 43/47/49/55/68 with
`last_heard_ms` ≈ 8.0e6. The same symptom occurs on gen985, so it is not caused
by this change. Recorded in `issue-d2a8614db704`.

## Pending

- Build request `build-request-7e4da01ed47d` adds the server `received` record
  and the queued HUD simulation-tick fix. It is waiting behind the human-sealed
  EXE request `build-request-4da6218d7ba6`.
- Handoff tasks 4 (sealed server-Hz packet) and 5 (NPC containment/swarm) are
  not started. The spec for task 5a is in
  `docs/specs/npc-behavior/npc-behavior.md`.
