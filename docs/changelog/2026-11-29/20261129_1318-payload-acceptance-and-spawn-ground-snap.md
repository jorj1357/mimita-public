# Payload acceptance on gen 884 and server NPC spawn ground snap

- Task ID: `work-f15c0001c5cc`
- Agent: `payload-falls-acceptance`
- Issue: `issue-1d1b9c62ac08` (Payload Arcade NPCs fall through the world)
- Handoff source: `docs/handoffs/2026-11-29-payload-vertical-traversal-and-crash-handoff.md`
  and its continuation `docs/handoffs/2026-11-29-payload-recast-bake-and-remaining-work-handoff.md`
- Date, time, timezone: 2026-11-29T18:18Z, ISO 8601

# Requested behavior

The user asked to continue the payload vertical-traversal/crash handoff and
confirmed the scope "acceptance + fix falls": prove the payload acceptance
criteria on the current published generation, then reduce the payload NPC falls.

# What was already done (not changed by this session)

The handoff's blocking items were already closed before this session: the
stale-object stride crash (`issue-b2e5188f5c90`), the ledge-guard log level
(`issue-31a01cd8c970`), the Recast in-tick bake (`issue-11b5b11aea32`), and the
climb-step / actor-bounce / rocket-jump features (gens 874-880). This session
did not revert or re-claim any of them.

# Acceptance evidence (build and runtime are separate claims)

Build: generation 884, `game-g884.dll`, code hash `6198c3d9d33f` (published
2026-11-29T05:02Z). The tree `npc.cpp`, `npc-navigator.cpp`, and
`npc-traversal.cpp` hashes equal the gen-884 build snapshot.

Runtime (pinned gen 884, `mimita-pipes`, payload, launch mode 15, 23 roster
NPCs, run `20261129_175010`, stopped by me at t 188.1 s / tick 8247):

| Evidence | Value |
|---|---|
| `npc.adoption.breakdown` | candidate_count 23, npc_system_size 23, total_ms 186.1 |
| `process.crash` | 0 |
| `npc.below-map.respawned` | 0 |
| `npc.ledge-guard` | 145 |
| `npc.climb-step` | 3 (rise 19.3-20.2 vs jump_reach 6.31) |
| `payload.team-metrics` | 11 samples, `blocked_meters` max 23.0 m, `both_seconds` 2.3 s, `pushed_meters` 218.2 m |

Proof task `task-proof-459461fcaa22` = `proven`. Persisted report:
`.dev/measurements/20261129_175010-mimita-pipes-acceptance.json`.

Harness note: the first attempt `20261129_174809` failed readiness with
`client did not observe active mode` and client
`network.join.map-required-missing required_map_id="" snapshots_received=0`.
The server still ran 2400 ticks with 23 spawns, 0 crash, 0 below-map, and 17
ledge-guard events. This is the known client join defect, not a server fault.

# Exact implementation change

`src/network/server-npcs.cpp`, spawn-pose check in `simulateSharedNpcs`:

- After `containActorFinalPose` reports a clear spawn pose, probe for floor
  support with `NpcNavigation::groundHeightAt(..., 4.0f, 0.35f)`.
- If there is no floor within 4 units, take the cached safe spawn
  (`resolveNpcSpawnCached` on `body.respawnPosition`) and snap to it when that
  point has support. Reset velocity/external impulse and the mirror.
- Emit `npc.spawn.grounded` (Important, once per spawn) with `from`, `to`,
  `corrected_m`.

Why: the gamemode roster path sets `npc.body.pos = gamemodeSpawnPointForActor(...)`
and calls `finalizeServerNpcSpawn`, which never applies
`resolveSafeStandingSpawn`. On payload1 the defender spawn is raw z 2256.3 while
the resolved safe point is z 2221.8 (34.52 m), so defenders started in mid-air
and free-fell ~1150 units; the attacker spawn equals the cart origin
(-234,-22,1429), raw inside the cart, and the safe point is 5.4 m higher.

Intentional airborne spawns are untouched: the snap only happens when the safe
point itself has support. No per-tick cost; the probe runs once per spawn.

Build note `f6d24ca3e6f9`; request `build-request-cd3303be2439` (auto-approved
`auto:no_peers`); attempt `game-dll-20261129T180140320515Z-5215c5` published
generation 885 (`game-g885.dll`, code hash `5451ffaa0c3d`).

# Proof of the change

Runtime, gen 885, `payload1`, 71.6 s, run `20261129_181420`:
`npc.spawn.grounded` 23, `corrected_m` min 5.40 (attackers, out of the cart),
max 34.52 (defenders). 0 `process.crash`. Proof task
`task-proof-d76096c002e9` = `proven`. Persisted report:
`.dev/measurements/20261129_181420-payload1-spawn-snap.json`.

# What it did not fix (measured, not inferred)

`payload1` still logs `npc.below-map.respawned` 19 in 71.6 s (gen-884 baseline
17 in 65.1 s), so the spawn snap is necessary but not sufficient. Remaining
falls are not spawn free-falls: e.g. actor 100004 at t 69.8 is grounded at
z 1435.0 with planar velocity 85.4 m/s, then falls to z 1113. Movement
`max_speed` is 20 and fall cap 175, so a second cause remains: high planar
speed departures from payload1's floating platforms.

`mimita-pipes` regression sample on gen 885 (run `20261129_181601`, 83.1 s):
0 crash, 23 NPCs, 0 `npc.spawn.grounded` (raw/safe differ ~0.4 m, so the snap
does not fire), 64 ledge-guard, 6 `payload.team-metrics` samples, 1
`npc.below-map.respawned` (actor 100001 from z 583.9 vs map floor 606.3, the
same below-floor signature as the gen-855 mimita-pipes fall; not on the spawn
path). Gen 884 had 0 in 188 s, so this sample is not a strict pass against the
843 baseline of 0; it is either sampling variance or a rare through-floor event.

# Changed files and reverse steps

| File | Before | After | Why | Reverse |
|---|---|---|---|---|
| `src/network/server-npcs.cpp` | spawn pose check only rejected penetrating poses | + spawn ground snap and `npc.spawn.grounded` event | issue-1d1b9c62ac08 falls | delete the added block; revert the file |
| `.dev/measurements/20261129_175010-mimita-pipes-acceptance.json` | absent | new report | durable acceptance evidence | delete file |
| `.dev/measurements/20261129_181420-payload1-spawn-snap.json` | absent | new report | durable fix evidence | delete file |
| `.dev/measurements/20261129_181601-mimita-pipes-gen885.json` | absent | new report | durable regression evidence | delete file |
| `docs/changelog/2026-11-29/20261129_1318-payload-acceptance-and-spawn-ground-snap.md` | absent | new changelog | one changelog per session | delete file |
| `build/game/generation-885/*` | absent | published generation 885 | compiled fix | keep; generations are append-only artifacts |

# Contract / ABI changes

None. The change is inside `simulateSharedNpcs`; no public signature changed.
`npc.h` layout is unchanged, so no dependent-TU fanout.

# Evidence classes

- Source: read `server-npcs.cpp`, `server-gamemode.cpp`, `payload-runtime.cpp`,
  `npc-traversal.cpp`, `npc-navigation.cpp`, `config/maps/payload1.json`,
  `config/gamemodes/payload.json`, `config/movement/movement-source.json`.
- Build: gen 884 pre-existing; gen 885 compiled and published (postmortem
  success, 747.1 s total, compile 709.2 s, over the 60 s note budget by 687.1 s
  under host saturation, recorded in `issue-3f042868af54`).
- Runtime: the pinned server journals above.
- Human/visual: none. I did not observe the game visually and do not claim it.

# Build friction observed

- Build attempt 885 took 747.1 s against a 60 s note budget (over-5x) at mean
  host CPU 95.7%, peak 100%, minimum free memory 410.8 MB with 4 jobs.
- The postmortem's `why`/`agent` fields were taken from a different agent's
  queued note ("rl_soccar engine_auto_start..." / `rocket-rl-boost-smooth-proof`)
  while `changed_paths` was `src/network/server-npcs.cpp` (my note
  `f6d24ca3e6f9`). Notes must stay attached to their attempt.

# Pre-existing changes

The shared checkout is dirty with other agents' work (config files,
`devscripts/*`, animation and vehicle source, docs, changelogs). This session
preserved all of it, did not touch the quarantined object caches
(`build/game/objects/b10e3a31b3ae8637.bak-*`), did not stop or adopt the live
dashboard run `20261129_170954_01`, and stopped only its own test runs
(`20261129_174809`, `20261129_175010`, `20261129_175802`, `20261129_181420`,
`20261129_181601`).

# Remaining work, unowned

1. Payload1 planar-speed departures: actor-pair impulse / packed spawn stack and
   floating platforms. Options: spread the roster spawn stack or suppress
   actor-pair impulse during spawn protection; or map/scenario work on payload1.
2. The rare mimita-pipes through-floor fall (candidate gathering in
   `physics-collision-glb-main.cpp`, shared physics) needs an owner decision.
3. `issue-c89d18d3b52b` (object cache mixed layouts) is build-owner work and was
   not touched.
