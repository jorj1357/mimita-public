# Handoff — perf-60-240: Phase 1 (server 60 Hz) / Phase 2 (client 240 FPS)

Date: 2026-12-03. Agent: `perf-60-240`. Issue: `issue-8bfc1ca56222`.
Owner lane: server tick + client frame time. Do not touch `shot-and-swarm` files.

## Current state (exact)

- Shared checkout, current branch. No worktrees.
- Running processes: **stopped my horde pair** (`20261203_181925`) to free the
  build worker. `rl-input-physics`'s `rl_arena` pair is not mine — leave it.
- Active game DLL: **generation 985** (`build/game/generation-985/game-g985.dll`),
  containing the collision early-outs. It hot-reloaded into the live pair and
  `collision.early-out-window` proves it ran.
- Working tree also contains an **unbuilt** second change set (nav A* budget +
  collision substage attribution). It is in the shared tree; the next build
  picks it up. `build/game/current.json` still says 985, so that code is NOT
  live yet.
- Build request `build-request-7bc153e2130f` = failed (worker timeout 1082 s,
  `compiled=0`, attempt `game-dll-20261203T183444091090Z-ffecfc`). Friction
  recorded in `issue-896af62a1aec`.

## Measured (contended host — label every number this way)

Run `20261203_181925`, `dust2cyberiav4`, juggernaut horde, 99 NPCs,
`logs/2026-12-03/20261203_181925/server-01/events*.jsonl`.

| Metric | gen 983 (before) | gen 985 (after) |
|---|---:|---:|
| collision per actor-update p50 | 95.2 µs | 88.8 µs |
| collision ms/s p50 | 164.1 | 166.3 |
| tick total_avg_ms p50 | 57.2 | 48.6 |
| npc_avg_ms p50 | 54.5 | 45.8 |

Skip proof: `solves 4509/s, depenetration_clean 4461, stuck_check_skipped 4450`.

Host was saturated (two pairs alive, ~600 MB free RAM). **Not gate evidence.**
The 99.99 % / 59.9 Hz gate needs the quiet-host protocol in
`docs/specs/performance/server-tick-budget.md`.

## What the numbers say to do next (highest value first)

1. **Collision is sweep-slide, not the stages removed here.** Outlier
   `npc.collision.substage-sample` rows show `sweep_slide_ms` 10.1-13.6 ms of a
   10.3-13.9 ms solve; depen/floor/emergency are ~0.01 ms. Next cut must be in
   `doGLBSweepSlide` / `gatherGLBTriangles` (`physics-collision-glb-sweep-slide.cpp`,
   `physics-collision-glb-setup.cpp`, `physics-collision.cpp` `appendChunkTrianglesForAABB`).
   Open questions to answer with the new 1 Hz `collision.early-out-window`
   substage sums (once built):
   - is `preferWorldTree && worldCollisionTreesCoverAll(world)` true on
     `dust2cyberiav4`? If not, the gather falls to the chunk-cell path.
   - how many candidate gathers per actor per tick does the sweep do (initial +
     per iteration + slide) and do their AABBs hit the per-frame triangle cache?
   - `Perf::recordCollisionQuery` + `extractEntityInfo` run on every gather
     (bounded by `MAX_QUERY_RECORDS`, verify the bound is reached).
2. **EXE attribution (Phase 1 step 1) needs a human seal.** Re-file an
   integration request for `src/network/server.cpp`, then a human runs
   `python devscripts/dev-loop.py --request build --build-request <id>`.
   After it publishes, read `performance.server-loop-window` `players_ms`,
   `ice_ms`, `other_ms` to name the ~7.7 ms non-NPC share.
3. **Journal volume (Phase 1 step 4).** Run `20261203_181925` produced 100 MB
   segments in ~4 min from per-actor 1 Hz families (`npc.shot`,
   `npc.movement-decision`, `game.transport.path`, collision samples) at 99
   actors. `issue-1bb242d61fb0` owns the decision; implement the per-family
   rate cap + round-robin actor sampling. `config/debuglogger.json` belongs to
   `shot-and-swarm` — coordinate before touching it.
4. **Phase 2 untouched.** Next owner starts at base frame 3.5-5.7 ms → <2 ms:
   find the ~22k allocations/frame (1.34 M per 60 frames), then
   UI/HUD/skybox/present. `FramePacer` already shares the precise-wait helper.

## Files I own / touched

- `src/physics/movement/physics-collision-glb-main.cpp` (edit lease taken)
- `src/physics/movement/physics-collision-glb-safety.cpp/.h` (edit lease taken)
- `src/npc/npc-nav-graph.cpp` (edit lease taken)
- `docs/changelog/2026-12-03/20261203_1900-perf-60-240-phase1-collision-early-outs.md`

Leases expire ~19:0x UTC; release with
`agent-coord.py --agent perf-60-240 edit commit <path>` when adopting.

## Re-measure recipe

```
python devscripts/dev-loop.py --start-test-run --test-profile networking-validation \
  --test-launch-mode 44 --test-map dust2cyberiav4 \
  --test-build-id 2026-12-02T11:50:21.385428Z --test-game-generation <gen>
# wait ~2 min for the 100-actor roster, then:
python devscripts/measure-events.py <run> --preset server-tick
python devscripts/measure-events.py <run> --event npc.phase-window --field collision_ms --field updates
python devscripts/measure-events.py <run> --event collision.early-out-window --field per_solve_us --field sweep_slide_ms
```

Compare only windows with `npcs == 99` on both sides, and only when no other
build/test is active (the spec calls contended runs non-evidence).
