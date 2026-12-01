# Performance audit: server 60 Hz and client 240 FPS — 2026-12-01

Status: **OPEN — code audit and baseline.** No fix is claimed here.

This record collects the code-level defects behind the recurring
"server is 10-20 Hz / client is not 240 FPS" reports, the changes that grew
the workload in the last 48 h, and the deterministic checks each fix must
satisfy. It is the detail record for entries 15-19 in
[README.md](README.md) and is referenced by `issue-8bfc1ca56222` and
`issue-549680e53b26`.

Audit IDs are stable: `S` server loop, `N` server NPC, `C` client frame,
`I` instrumentation. Fixes and regression entries reference these IDs.

## Deterministic vs measured

Two kinds of claim are kept separate:

- **Deterministic** (provable from source alone): loop period arithmetic,
  call counts, allocation counts, linear scans. These do not need a run.
- **Measured** (needs a pinned run): scope milliseconds, tick tails, FPS.

## Server loop

### S1. The fixed-step loop sleeps a full tick after doing the tick

`src/network/server.cpp` (phase 1, 2026-11-30):

```cpp
accumulator = 0.0;                        // drop the debt after one step
...
if (accumulator < (double)SERVER_DT) {
    double sleepSec = (double)SERVER_DT - accumulator;  // always full 16.667 ms
    std::this_thread::sleep_for(std::chrono::microseconds(sleepUs));
}
```

The tick has already taken `T` ms; the reset then sleeps a full `SERVER_DT` on
top. Loop period = `T + 16.667 ms`, so the best possible Hz is
`1000 / (T + 16.667)`.

| Tick cost T | Best possible Hz |
|---|---|
| 1.5 ms | 54.9 |
| 11.9 ms | 35.1 |
| 25 ms | 24.0 |

The listen-server loop (`listenServerThreadFunc`) does not do this; host and
dedicated server pace differently.

### S2. The sleep is quantized to ~15.6 ms

No `timeBeginPeriod` exists in the repository. `sleep_for` therefore wakes on
the default Windows timer (~15.6 ms), adding 7-10 ms of overshoot to S1. This
is why a 1.5 ms tick reports ~38 Hz instead of ~55.

### S3. Per-loop work outside the measured tick

`ModuleHost::poll()` and `HostRuntime::poll()` run before `loopStart`; ICE
polling and the structured-logger tick run on the loop thread. They are not in
`performance.server-tick-window`, so the "unaccounted" gap is invisible.

## Server NPC

### N1. Every living NPC updates every tick with no per-actor budget

`server-npcs.cpp:2307` loops all NPCs and calls `updateOneWithTarget` at
`:2914`. `thinkingDue` (1 in 4 ticks) gates target selection only; movement,
physics, collision, animation, aim and pose containment run for every actor
every tick. One actor can consume the tick.

### N2. An extra world query per NPC per tick

`server-npcs.cpp:2930-2933`, inside the loop, every tick:
`NpcNavigation::groundHeightAt(world, pos, 4.0f, 5.0f)`.

### N3. Full pose history copied every tick for every NPC

`server.h:759` stores root + 16 body-part AABBs (~560 B). `pushNpcPositionHistory`
(`server-npcs.cpp:1676`, called at `3496`) runs for every NPC every tick into a
`std::deque` (`MAX_POS_HISTORY = 600`). At 99 NPCs that is ~3.3 MB/s of copies
and ~33 MB resident, written every tick but read only on a validated hit
(`getNpcBodyPartsAtTick`).

### N4. O(n^2) roster scans inside the per-actor loop

Full-roster loops at `server-npcs.cpp:2475`, `2573`, `2648`, `2676`, `2718`,
`2753`, `2778`, plus `MAX_TARGET_CANDIDATES = 64`. Gated to 1/4 ticks, but still
O(n^2/4) distance/team checks per tick.

### N5. Last-24 h per-tick movement additions

`src/npc/npc.cpp` (commit `97a0bf89`): slope probe on every grounded NPC every
tick, an extra `groundNormalAt` for `lipAhead`, wall jump allowed while
following a route, wall jump no longer gated by cooldown (can chain every
tick), ramp range widened to 5-85 deg, and three new per-actor
`unordered_map`s (`sSlopeProbeTimes`, `sAirGain`, `sAirGainTicks`, `sBhopGain`).

### N6. Navmesh build and path search run inside the AI update

`npc-navigator.cpp` / `recast-navigation.cpp` build meshes/chunks and run path
queries synchronously in `updateOneWithTarget`; a first query can take a second
or more.

### N7. JSON logging inside the NPC loop

`npc.wall-jump`, `npc.slope-probe`, `npc.movement-metric`, `npc.slow-update`,
`npc.weapon-choice.module` build `nlohmann::json` and call the synchronous
logger from the tick thread.

## Client frame

### C1. Full JSON per remote actor per frame

`src/render/render-player.cpp:360-382` builds an 11-key `nlohmann::json`,
`.dump()`s it and compares strings for every remote actor every frame, even
when nothing changed. Same shape in `traceReplica`
(`engine-tick-render.cpp:685-716`).

### C2. Per-part string allocation and uniform-by-name

`player-render.cpp:525-542`: `renderUploadKey() + "|layer" + to_string(...)`
allocates per part per frame, and `shader.uniform("uHoleCount")` does a name
lookup per part. `renderUploadKey()` (`player.h:858`) itself builds a string.

### C3. The outline pass doubles body work and disables the fast path

`render-player.cpp:482` requires `!outlinePass` for `drawCombinedBodyParts`, so
`drawOutline` at `:1052` always renders the whole body per part a second time.

### C4. No animation budget

`multiplayer-interpolation.cpp:2127-2154` advances every remote actor whose
server tick changed, with no per-frame cap.

### C5. String allocation per actor per animation update

`player-animation.cpp:263-275`: `"profile:" + def->animationProfile` then a
registry map lookup, per actor per update.

### C6. Blood decal raycasts on the render frame

`effect-part-system.cpp:51-99` calls `processDeferredBloodDecals()` every
frame; up to `ray_budget_per_frame` (12) requests, each up to 3 traces, and
each trace (`effect-part-blood.cpp:152-189`) scans candidate triangles and all
`world.blocks`.

### C7. Debug formatting on effect expiry

`effect-part-system.cpp:74-83`: unconditional `Debug::log` for damage numbers
and impact spheres on expiry.

## Instrumentation

### I1. Scope saturation is silent

`perf-spike.h:84` caps at 1024 records; `perf-spike.cpp:211-214` stops
recording. When it fills during simulation, late render scopes are dropped.

### I2. The 60-frame report is truncated

`host-log-bridge-module.cpp:41` truncates `fieldsJson` at
`kMaxLogPayloadBytes` (16 KB). The host then stores the invalid JSON as
`{"raw": ...}`, so `performance.resource-window` is unparsable.

### I3. GPU timing is off

`PerfGpu::enabled()` is false in sampled runs, so `Swap` stalls cannot be
separated from CPU.

## Last-48 h workload changes

| Commit | Date | Change | Audit link |
|---|---|---|---|
| `5f7e08d3` | 2026-11-28 | animation rewrite | C4, C5 |
| `7cbbbbbb` | 2026-11-28 | `maxFrames=999` | C1-C5 exposed |
| `64d53b22` | 2026-11-29 | 99-NPC horde, nav/traversal | N1, N4, N6 |
| `97a0bf89` | 2026-11-30 | slope/wall-jump per tick; loop cap | N5, S1 |

The payload 23-NPC tail (6-56 ms NPC phase) predates these commits, so the
horde made an existing tail constant rather than creating it.

## Baseline (measured, for comparison)

- Server, 9 NPCs (`20261130_072103`): `server.tick.rate` p50 ~28 Hz, p10 ~7;
  2,218 ticks > 100 ms; `npc.slow-update` 323 events, all actor 100004, path
  436 ms / navigator 294 ms.
- Server, 99 NPCs (`20261130_070225`): hz p50 16.4; NPC phase 289 ms/s.
- Client, 99 NPCs: frame median 68 ms; over-budget top scopes
  `Rendering::Actors::NetworkEntities`, `PlayerBody`, `PlayerAnimation`,
  `Network::RemoteEntities`, `Cosmetics`, `EffectPartSystem::Update`.
- Client, vehicle (`20261130_072103` tail): frame median 7.1 ms,
  `EffectPartSystem::Update` 4.75 ms self when present, `Swap` 711/1,060
  over-budget frames.

## What a fix must prove

| Fix | Deterministic check | Run check |
|---|---|---|
| S1/S2 loop | period = `T + 16.667` removed; one deadline | 0-NPC and 9-NPC >= 59.9 Hz |
| N1/N2 budget | no per-tick ground query; slice event | NPC AI/nav/anim <= 1.0 ms |
| N3 rewind | ring, <= 64 B/tick, 0 allocations | no allocation growth; rewind miss = 0 |
| N4 grid | no roster loop inside actor loop | decision phase drops |
| N6 nav | no build on tick | `npc.nav.deferred`, 0 on-tick builds |
| N7/C1/C5 logging | no hot-path JSON | log on/off delta < 0.05 ms |
| C2/C3 render | upload key cached; outline combined | outline scope halves |
| C6 effects | 0 rays on frame path | `EffectPartSystem::Update` <= 0.2 ms |
| I1/I2 evidence | report parses; saturation event | gate event present in journal |

## Verification log

- 2026-12-01: audit written from source; no runtime claim.
