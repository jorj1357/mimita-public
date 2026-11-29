# Handoff: Payload vertical traversal, metrics, and the NPC spawn crash

## 1. Read this first

- Previous owner: agent `payload-pipes-ultra` (several work sessions on
  2026-11-28/29). This document supersedes the continuation sections of
  `docs/handoffs/2026-11-28-payload-cart-human-collision-handoff.md`; keep that
  older file for the cart proof and header-split history.
- Checkout: `C:\mimita-v9`, branch
  `checkpoint/one-checkout-condensation-20261111`. Shared, dirty tree.
- Published game generation at handoff: **851**.
- A clean rebuild is **running** at handoff: attempt
  `game-dll-20261129T001258503932Z-d3aa4f`, revision
  `016b9f8aa37074e162f707308f18f4d683f72b913d77f8d18f70a95edcfab08b`,
  generation 852/853 target, fresh object cache. Do not start a second build
  while it runs.

## 1b. Update 2026-11-29T00:52Z — the crash blocker is closed (measured)

Owner `payload-vertical-continue` (human-assigned; `animation-m2m3` moved to
reviewer) proved the crash is a **stale-object cache fault**, not an NPC source
bug, and then proved the clean generation is crash-free.

- Generation 851 mixed two `Npc` layouts in one DLL: `serverTeamBrainTick`
  stepped `npcSystem.all()` by `0x59a0` (`game-g851.dll 0x180754ea0`, fault at
  `0x180754eb3`) while the one recompiled TU, `server-npcs.cpp`, stepped the same
  vector by `0x59a8` (object `c4a85c981c6ffcbc522e.o` at `0x19b20`). The 8-byte
  difference is the `npc.h` edit at 23:24:38Z. The range-for exit test is
  equality only, so a wrong stride walks off the heap — exactly the reported
  wild read.
- Recorded as a regression occurrence and as `issue-c89d18d3b52b`
  (header-only layout edits must invalidate dependent TUs).
- Clean build: attempt `game-dll-20261129T003256085104Z-2bfc62` published
  generation **855** (146 compiled + 506 warm). `game-g855.dll` `serverTeamBrainTick`
  now strides `0x59a8` at all sites with zero `0x59a0` occurrences.
- Proof run: `20261129_004202`, gen 855, `mimita-pipes`, payload,
  `tdm-validation`, launch mode 15 — 23/23 roster NPCs adopted
  (`npc.adoption.breakdown`, `total_ms` 257.3), **0 `process.crash`** over
  `tick 22818 / 460 s`, `npcs=23, players=1`. Proof task
  `task-proof-c5944c6cc121` = `proven`. Report:
  `.dev/measurements/20261129_004202-payload-crashfix.json`.

Still open, from the same runs (do not confuse with the crash):

- `npc.below-map.respawned` = 7 in 460 s vs the 843 baseline of 0
  (`issue-1d1b9c62ac08`, evidence appended).
- `npc.ledge-guard` is `Verbose` under `npc_movement: important`, so it cannot
  appear in any journal (`issue-31a01cd8c970`).
- `npc.movement-metric` is gated to `fun_cs_rush` profiles, so payload runs can
  never emit `life_path_efficiency`; the proof expectation needs amending
  (also noted in `issue-31a01cd8c970`).
- `payload1` cannot reach active mode: one NPC tick takes ~25.5 s
  (`issue-11b5b11aea32`; the 843 baseline already had 12.6 s).
- `payload.team-metrics` samples arrive in duplicate bursts and
  `blocked_meters` was 0 because attackers and defenders never shared the box in
  the same tick.

## 1c. Update 2026-11-29T02:57Z — crash issue closed, ledge clause validated

- `npc.ledge-guard` now writes at `Important` instead of `Verbose`
  (`src/npc/npc.cpp`, build note `cdcb8c63535c`, request
  `build-request-6a6cd3928def`). Generation 867 contains it.
- Acceptance run `20261129_025029` (gen 867, `mimita-pipes`, payload, 23 roster
  NPCs, 298.1 s, final tick 13427): zero `process.crash`, 23 NPCs throughout,
  **248 `npc.ledge-guard`** events at the 1 s bound (about 0.83/s, multiple
  actors on both teams, `probe_m` 1.2-4.0), `payload.team-metrics` 19 samples
  with `blocked_meters` up to **113.3 m** and `both_seconds` up to 9.4 s, and
  **0 `npc.below-map.respawned`**.
- `issue-b2e5188f5c90` is **closed/done** on that evidence
  (`evidence-68536aa37d17`); the proof expectation was amended to
  payload-observable events because `npc.movement-metric` is gated to
  `fun_cs_rush*`.
- `issue-31a01cd8c970` is **closed/done** (`evidence-08f15817951d`).
- Below-map falls: the 855 sample (7/460 s) and the 867 sample (0/298 s) differ;
  the counter-sample is posted to `issue-1d1b9c62ac08`. Do not call it fixed.
- Still open: `issue-1d1b9c62ac08` (falls), `issue-11b5b11aea32` (25 s payload1
  NPC tick, which still fails payload1 readiness intermittently on 867),
  `issue-c89d18d3b52b` (cache layout invalidation), and the unexercised
  `npc.rocket-jump`.

## 2. What the next agent owns

1. Evaluate the clean rebuild and use it to settle the payload NPC crash
   (section 5). This is the blocking item.
2. Verify the newly implemented payload metrics, ledge guard, rocket jump, and
   down-dash chain at runtime (section 4).
3. Only then extend the vertical planner further (goal-directed intermediate
   climb targets and actor bounce); those are not implemented.

## 3. Delivered and already compiled (generation 848)

Build `game-dll-20261128T232727565887Z-a91980` (109 TUs, success):

- **`payload.team-metrics`** — `src/gamemode/payload-runtime.{h,cpp}` +
  `src/network/server-gamemode.cpp`. Per-round accumulators:
  `metricsElapsedSeconds`, `metricsAttackerSeconds`, `metricsDefenderSeconds`,
  `metricsBothSeconds`, `metricsBlockedSeconds`, `metricsBlockedMeters`,
  `metricsMaxAttackers`, `metricsMaxDefenders`. Emitted every 10 s and once
  with `final=true` at cart finish / overtime expiry. `payload.cart-state`
  also carries `pushed_meters`, `blocked_meters`, `blocked_seconds`.
- **`npc.movement-metric`** gained `life_path_efficiency` (net planar
  displacement / planar path length). Do not duplicate the 1 Hz event; extend
  it if a new field is needed.
- **NPC ledge guard** — `src/npc/npc.cpp` after the navigator update. A
  grounded actor whose steering direction has no floor within 2 m under a
  speed-scaled 1.2-4.0 m probe tries +/-35/70/110 degree alternatives, else
  holds. Intended drops (`heightDelta < -1.5`) and gaps are exempt. Bounded
  `npc.ledge-guard` event (1 Hz).
- **Rocket jump** — `src/npc/npc.h` (`rocketJumpRequested`,
  `rocketJumpCooldown`), `src/npc/npc-combat.{h,cpp}`
  (`NpcCombat::trySelfLaunch`), `src/npc/npc-traversal.{h,cpp}`
  (`TraversalType::RocketJump`), `src/npc/npc.cpp` (request handling).
  Selection: rise > jump + 2.5 m dash reach, rocket-family weapon with ammo,
  >= 45 HP, cooldown ready. Self-launch aims below/behind the feet, marks the
  shared shot, and lets the normal server projectile + explosion apply
  self-damage and knockback. 3 s cooldown, bounded `npc.rocket-jump` event.
- **Down-dash chain** — a completed down-dash converts to a forward dash on
  landing while the shared dash is available.

## 4. Earlier delivered work (keep, do not revert)

- **Player-vs-cart collision proven** on generation 843, run
  `20261128_225951`: 4 `collision.arcade_entity.near` for `NPC Dev`
  (shape 1 = Box, 12 triangles, server-driven) and 2
  `collision.arcade_entity.sweep` vs entity 1
  ((37.33,-0.71,843.13) and (61.44,1.67,844.88), surface velocity
  [29.96,0,1.52]). Proof record id 43, result `proven`.
- `config/maps/mimita-pipes.json` now authors `payload_attacker_spawn`
  (26.0,-0.833,843.101) and `payload_defender_spawn` (-120,215,904); the map
  previously had no spawnpoints and payload fell back to a generic spawn
  ~90 m from the cart.
- **Header split**: `src/terminal/terminal-state.h` forward-declares
  `NpcSystem`; 24 TUs include `npc/npc.h` directly. `npc.h` fan-out
  144 -> 104 (`npc-behavior.h` 146 -> 106). Build 845 compiled it. The <50
  target in `issue-196c3045b4cb` needs a deeper npc.h split.
- `config/behavior-profiles.json` has `payload_ultra` (ultra_elite tier,
  tdm flags + `objective_rush`), selected by `config/gamemodes/payload.json`.
  `shared_enemy_knowledge` and `enemy_positions_through_walls` are currently
  `true` (restored after they were toggled false for a crash test).

## 5. The blocker: payload NPC crash (open)

Symptom: any payload map with roster NPCs crashes at the first active NPC
tick (the tick the last roster NPC's `payload.spawn_protection` expires).
`process.crash` ACCESS_VIOLATION with a wild read address; the run's readiness
check may report a join/timeout instead, so always read the **server** journal.

Symbolized with
`C:\important\msys64\mingw64\bin\addr2line.exe -f -C` and DLL image base
`0x180000000`:

- g848 `+0x7dfbd2` -> `adoptNewServerNpcs`
  (`src/network/server-npcs.cpp:795`), a `std::vector<Npc>::iterator`
  increment over `npcSystem.all()`.
- A defensive fix (find one Npc by id, process it without holding the
  iterator across `finalizeServerNpcSpawn`) is in the tree. After it, g851
  `+0x754eb3` -> `serverTeamBrainTick`
  (`src/network/server-gamemode.cpp:7800`), again the same iterator increment
  with a wild address.
- The crash persists with `payload_ultra` `shared_enemy_knowledge` and
  `enemy_positions_through_walls` set false, so the ultra shared-knowledge
  loop is not required.
- Generation 843 (`20261128_225951`) ran the same map/spawns for minutes
  without this crash.
- Working interpretation: `vector<Npc>` heap/layout corruption, not two
  independent loop bugs. A clean rebuild is the first discriminator.

Actions already taken:

- Object cache `build/game/objects/b10e3a31b3ae8637` quarantined to
  `b10e3a31b3ae8637.bak-20261128T235723Z`. **Preserve the .bak.** A prior
  quarantine `b10e3a31b3ae8637.bak-20261128T174023Z` also exists.
- Clean attempt `43cb66` did not publish (700.97 s, success false).
- Clean attempt `c5290d` failed at compile on a peer file:
  `src/entities/player-animation.cpp:1702 'rotation' is not a member of 'glm'`.
  The peer fixed that file at 00:12:51Z; a new attempt `d3aa4f` started at
  00:12:58Z from revision `016b9f8a...`.
- The first clean worker (PID 18680) wedged with `cc1plus` children at
  ~3 CPU-s after 9 min and no TU completions; it was stopped. The dev-loop
  daemon and the live run `235837` were preserved. Do not restart the daemon
  unless the control endpoint is actually wedged.
- Crash issue filed from the `ctx-0bae35d9ef9d` intake
  (created 2026-11-28T23:50:30Z). Add findings there; do not duplicate.

If the clean build does not fix it, bisect the 843->848 delta in this order:

1. Revert `rocketJumpRequested`/`rocketJumpCooldown` in `npc.h` (layout).
2. Revert the `terminal-state.h` split.
3. Inspect `TeamBrain::reportEnemySighting` / `mState.enemyReports`
   (`src/npc/team-brain.cpp:30-50`) and the peer animation changes
   (`src/entities/animation-procedural-solver.cpp`,
   `animation-overrides.cpp`) for a write past the report/part arrays.
4. Use the crash report + `addr2line` (image base `0x180000000`); the
   crash reports are in `C:\Users\guita\AppData\Local\MiMITA\crashes\`.

## 6. Exact next steps

```text
# 1. Wait for d3aa4f (or its successor) to publish.
python devscripts/dev-loop.py --status
# require build/game/current.json status ok, and changed_sources include the
# tree fixes.

# 2. Run payload1 first (smaller than mimita-pipes).
python devscripts/dev-loop.py --start-test-run --test-profile tdm-validation \
  --test-launch-mode 15 --test-map payload1 --test-game-generation <gen>

# 3. Inspect the SERVER journal (not just the readiness message):
#    logs/<date>/<run>/server-01/events.jsonl
#    - process.crash  => still broken; go to the bisect list above.
#    - no crash and tick advancing => proceed.

# 4. Repeat on mimita-pipes, then verify:
#    payload.team-metrics (every 10 s + final)
#    payload.cart-state pushed_meters/blocked_meters/blocked_seconds
#    npc.ledge-guard on exposed edges
#    npc.rocket-jump when a tall rise needs it
#    npc.movement-metric life_path_efficiency
```

Harness quirks that will waste your time if you trust them:

- A payload run can report `network.join.map-required-missing`
  (`required_map_id=""`) and a readiness timeout while the client was
  connected. It is a separate launch/join defect; the server may still have
  crashed, so check its journal.
- `--test-game-generation N` does not always hold: run.json can say N while
  the crash report shows `game-g<N+1>.dll`. Confirm the loaded DLL with
  `game.host.probe.started` fields.
- `addr2line` on the 241 MB debug DLL can take enormous memory; do not leave
  it running (a stale one held ~700 MB and contributed to a build wedge).

## 7. Files, ownership, and preservation

- Do not edit `src/physics/physical-entity.{h,cpp}` or vehicle files while
  `rocket-rl-bounce-settle` holds them.
- `config/maps/mimita-pipes.json` was authored by this agent (spawnpoints);
  preserve the spawnpoints. Other map/editor work may also be dirty.
- The animation files are being edited by `anim-editor-impl`/handoff agents;
  do not rewrite them for this task.
- All leases taken by `payload-pipes-ultra` were released. Re-run
  `python devscripts/agent-coord.py sync` and `board` before editing; take
  `edit begin` leases.
- The tree contains unrelated dirty files. Preserve them.

## 8. Acceptance for the remaining work

- Clean-build payload run on mimita-pipes with 23 roster NPCs reaches active
  mode, runs >= 60 s, and has `npc.below-map.respawned` no higher than the
  843 baseline while `npc.ledge-guard` fires on exposed edges.
- `payload.team-metrics` appears every ~10 s plus one `final=true`, with
  `blocked_meters > 0` when defenders contest.
- `npc.rocket-jump` appears only when a rise exceeds jump+dash reach, and the
  NPC is visibly lifted/advanced by the shared explosion (self-damage is
  expected; health budget must keep it alive).
- No `process.crash` in the pinned server journal.
- Keep the cart proof (gen 843, proof id 43) separate; do not claim it again
  from these runs unless a new player contact is observed.

## 9. Wake command

```text
python devscripts/agent-wake.py add --agent payload-vertical-continue \
  --when manual --adapter opencode \
  --prompt "Read AGENTS.md, docs/ROUTER.md, and docs/handoffs/2026-11-29-payload-vertical-traversal-and-crash-handoff.md. Continue the payload vertical traversal and NPC spawn-crash work: run agent-coord begin/sync, check the clean build, settle the payload crash, then verify payload.team-metrics, the ledge guard, and rocket jump. Preserve unrelated dirty files and the quarantined object cache."
python devscripts/agent-wake.py run --once
```

## 10. Update 2026-11-29T18:20Z — acceptance proven, spawn snap on 885

Owner `payload-falls-acceptance` (changelog
`docs/changelog/2026-11-29/20261129_1318-payload-acceptance-and-spawn-ground-snap.md`).

- Acceptance (§8) is met on generation 884, map `mimita-pipes`, payload,
  23 roster NPCs: run `20261129_175010`, 188.1 s / tick 8247, 0 crash,
  0 below-map respawns, 145 ledge-guard, 3 climb-step, 11 team-metrics samples
  with `blocked_meters` max 23.0 m. Proof `task-proof-459461fcaa22` = proven.
- New fix on generation 885: `src/network/server-npcs.cpp` snaps a spawn with
  no floor within 4 units to the cached resolved safe standing point
  (`npc.spawn.grounded`). On payload1 it corrected defenders by 34.52 m
  (raw z 2256.3 -> safe z 2221.8) and attackers by 5.40 m (out of the cart).
  Proof `task-proof-d76096c002e9` = proven.
- It is necessary but not sufficient: payload1 still logged 19 falls in 71.6 s
  (gen-884 baseline 17 in 65.1 s). Remaining falls are grounded actors leaving
  the floating platforms at 85 m/s planar speed. `mimita-pipes` on 885 logged
  1 fall in 83 s (the gen-855 below-floor signature, not the spawn path).
- Harness: the client join defect (`network.join.map-required-missing`,
  `required_map_id=""`) still fails readiness intermittently; retry the run.
- Next owner: decide between (a) roster spawn spread / actor-pair impulse during
  spawn protection, (b) payload1 map/scenario work, (c) collision candidate
  gathering for the through-floor event (shared physics).


## 11. Update 2026-11-29T21:35Z - NPC vs NPC contest and movement tech (batch 1)

Owner `payload-contest-tech` (changelog
`docs/changelog/2026-11-29/20261129_1632-payload-contest-and-movement-batch1.md`).

- All attackers now push and all defenders contest the cart box; the box is
  contested up to 10 vs 10. Bhop is enabled for elite and ultra_elite, rocket
  jumps arm the launcher from the loadout (106-130 events per round), air
  strafe and a slope-launch traversal were added, and every NPC emits the 1 Hz
  movement metric.
- The NPC game now finishes. Two generation-900 rounds ended by
  `payload.overtime-expired` + `round.result` winner Defense (reason 3), at
  160.9 m and 215.0 m of 787.34 m. Proofs `task-proof-b03a61010430`,
  `task-proof-fa01db187e68`.
- The attacker finish is NOT proven: the cart peaked at 215 m. The net-push rule
  lets surplus attackers move the cart, but defenders respawn in 0.01 s and are
  usually equal or greater in the box. Next lever: raise `respawn_seconds` or
  let defenders slow the cart instead of negating a pusher.
- `npc.slope-launch` is 0 on mimita-pipes (no qualifying ramp); do not claim it.
- Full rounds take 20+ minutes of wall time under host load; run proof rounds
  off-peak.
