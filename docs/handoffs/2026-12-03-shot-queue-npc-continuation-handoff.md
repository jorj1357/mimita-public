# Handoff: shot funnel + queued fire continuation (gen987)

Date: 2026-12-03. Lane: **shot-and-swarm**. Parent:
`docs/handoffs/2026-12-03-shot-queue-and-npc-stuck-handoff.md`.
Issues: `issue-058f36d86d25` (late legal requests rejected by cooldown),
`issue-8bfc1ca56222` (perf parent), `issue-d2a8614db704` (client never observes
active phase, proof blocker), `issue-efeaa9effcc3` (NPC live-tunable values +
vertical navigation + movement variety, unowned).

## State at handoff

- **Published: generation 987**
  (`game-dll-20261203T185334678445Z-fba98d`, exit 0, 206.9 s, 60 sources,
  under the 240 s budget). It contains handoff tasks 1-2:
  `ServerWeaponRuntime` wall-clock cadence + depth-4 queued fire drained from
  the world tick, request-time rewind, informational ammo reservation/refund,
  client/server funnel records, `weapon.shot.hit`, and the 1 Hz
  `player.combat.window`.
- **Working tree has two follow-up edits that did not publish:** the server
  `weapon.attack.received` record and the queued-HUD
  `clientSimulationTick` fix. Both **compiled** in attempt
  `game-dll-20261203T192501978510Z-581dc4`, but that attempt was aborted while
  the dev-loop was `stop_requested`/host-saturated and never published.
  `build/game/current.json` is still generation 987.
- Task 3 was already implemented (player/NPC rewind, predicted-projectile
  adopt/rollback, `contactId == requestId` dedupe); only the queue-specific
  request-time rewind rule was added.
- The queued-HUD text is `QUEUED: <ticks>` next to the crosshair; it clears
  when the terminal result arrives (the full dark-blue 3D placeholder is not
  implemented).

## Evidence

Run `20261203_191244` (gen987, isolated counterstrike, `dust2cyberiav4`):
42 client `weapon.attack.local_request` -> 42 server `weapon.attack.result` ->
42 `weapon.attack.rejected{spawn_invalid}`. Every unique request has exactly
one terminal record; the 1 Hz windows match. This proves the terminal-record
acceptance for the reject path only.

**Proof blocker:** the client's spawn generation advanced 1 -> 3 while the
reliable spawn activations were lost. `network.server.reliable-event.delivery-degraded`
reports `attempts-exhausted` for packet types 43/47/49/55/68 with
`last_heard_ms` ~8.0e6; the server's cached attack result is
`spawn_invalid` even though request and server generation match (spawn_state is
not Active). The same symptom reproduces on gen985. Details are appended to
`issue-d2a8614db704`. The isolated test-run readiness gate also fails with
"client did not observe active mode" (`issue-fa63aa4e218f`).

Before the blocker, no `fired`/`queued` sample exists from a live run. The
queue math is straightforward and compile-proven, but it is **not**
runtime-proven. A loopback counterstrike run with a live player is the right
first check; then a horde/low-tick run for the queue.

## Next steps (in order)

1. Publish the two follow-up edits. File a build note (one is queued:
   `fd86495241bf`), approve a request, and build when the slot is free. Verify
   `build/game/current.json` includes `server-attack.cpp` and the HUD, then
   confirm `weapon.attack.received` joins a live request.
2. Restore or work around the reliable spawn/ack path so the client reaches
   `gameplayActive=true` reliably (issue-d2a8614db704). Recommended test
   profile: `devscripts/dev-profiles/combat-funnel.json` (readiness without the
   match-start gate); counterstrike with `dust2cyberiav4` is the working
   weapon-carrying case when the spawn delivers.
3. Prove `fired`/`queued` at a low server tick. A horde run with 100 NPCs plus
   a live player is the acceptance scenario; the old baseline run
   `20261203_172446` (gen983) is dead but its journals are the pre-change
   reference. Persist numbers with `measure-events.py`.
4. Handoff task 5a (root containment) spec is already in
   `docs/specs/npc-behavior/npc-behavior.md` ("NPC root containment and bounded
   recovery"). Implement the ordered non-downward pushout and bounded recovery
   next; `src/physics/movement/actor-final-pose.cpp`,
   `src/network/server-npcs.cpp`, `src/npc/npc.cpp` need edit leases, and
   perf-60-240 was messaged (no reply) about shared ownership.
5. Handoff task 4 (server actual Hz/P99) is not started. Design decision is in
   `docs/specs/performance/` to be amended: one self-describing
   `PACKET_SERVER_STATS` payload, server DLL owns the JSON, client rows are
   config-driven, one EXE/protocol seal only. Do not put fixed metric fields in
   the snapshot header.

## Build/coordination notes

- A stale human-approved EXE request (`build-request-4da6218d7ba6`) was
  released with the user's authorization after it blocked the slot; the
  perf-60-240 session heartbeat is stale (last seen 17:50).
- The combined retry hit host memory pressure (1.7 GB free) and a
  `stop_requested` lifecycle; it aborted without publishing. Do not treat
  "status=building" as success.
- My edit leases on the combat files should be released/committed at the end of
  this session.
