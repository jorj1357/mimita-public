# Server 60 Hz / 240 FPS program — handoff 2026-12-02

Status: **two fixes landed and verified; the remaining deficit is actor work.**
Owner: server performance (fixed-tick loop, NPC budget). Related issue:
`issue-8bfc1ca56222`. Specs:
`docs/specs/performance/server-tick-budget.md`,
`docs/specs/performance/performance.md`.

## What was fixed today

1. **Fixed-tick loop deadline (audit S1/S2).** `src/network/server.cpp`
   dedicated and listen loops waited a full `SERVER_DT` *after* the work, so the
   period was `work + 16.667` and production could never reach 60 Hz. They now
   wait to the next deadline before the work, one step per loop, one-step+drop.
2. **Shared precise wait.** `src/perf/precise-wait.h` (1 ms
   `timeBeginPeriod`, high-resolution waitable timer) used by both the server
   loops and `FramePacer`.
3. **Config reload at 1 Hz.** `serverPolicyPollReload` was called every outer
   loop (60/s) and fans out to 14 config pollers; measured 5.6-12 ms per loop.
   Now gated to 1 Hz in both server loops.
4. **Attribution only** (no behavior change): loop sub-phases
   (`config/drain/loop_tail/poll/pre_tick/tick/post`), NPC per-actor
   `tail_ms`/`untimed_tail_ms`, and `ground_clamp_ms`.

## Measured state

| Measurement | Before | After |
|---|---|---|
| 0 actors, `actual_hz` | 40.6 | **60.16-60.82** |
| 0 actors, period | 25-42 ms | **16.41 ms** (sleep 14.87) |
| 0 actors, `config_avg_ms` | 5.6-12 | **0.07-0.46** |
| 99 actors horde, p50 | 17.6 Hz | **36.2 Hz** (gen 953, quiet host) |

Per-tick actor cost at 99 actors (~25 ms NPC AI): collision **10.3 ms**,
physics total 13, decision **10** (1/4-tick gated), navigator+path 3.5, sense 2,
untimed tail 1-3. `ground_clamp_ms` 0.37 and `pair_ms` 0.6 are **not** the
problem.

## Build / run identities

- EXE `2026-12-02T07:17:39.859026Z` — loop + config fixes (accepted).
- EXE `2026-12-02T07:11:41.788095Z` — sub-phase attribution.
- Game DLL gen 959 — NPC attribution (`npc.cpp`, `server-npcs.cpp`).
- Runs: `20261202_071341` (attribution), `20261202_071928` (0-actor floor),
  `20261202_072447` (99 actors, quiet, gen 953), `20261202_101344`
  (99 actors, gen 959).

## Open items (in order)

1. **Quiet-host A/B gen 953 vs gen 959.** Same EXE measured 36.2 Hz (953) and
   17.3 Hz (959) with similar NPC AI per tick. Resolve before building on 959.
2. **Collision 10.3 ms/tick.** It is `doCollisions` inside
   `physicsMainUpdate` (`src/physics/physics-mini.cpp:398-405`), shared with
   players, not the pair pass. Next: count substeps per NPC per tick and
   collision candidates per query; a cached-broadphase check is mandatory
   (`AGENTS.md` runtime safety invariants). Do not cap substeps — collision
   fidelity is not negotiable.
3. **Decision 10 ms/tick.** Replace the 7 O(n²) roster scans
   (`server-npcs.cpp:2475,2573,2648,2676,2718,2753,2778`) with one per-tick
   spatial grid; keep the `thinkingDue` cadence unchanged.
4. **Per-actor spikes.** `npc.slow-update` shows single actors at 34.9 ms
   (`combat_ms`, `tryFire`) and 18.5 ms (`physics_ms`). Name the inner
   operation before changing it.
5. **Client 240 FPS with 99 actors visible** is still unmeasured; the client's
   `npcs_active` reads 0 in these runs. Needed after the server fits.
6. **Tech-debt issue `issue-c318afb992d4`**: one shared config watcher instead
   of 14 pollers (and the duplicate `RoleMovementCache::pollReload` call).

## Do not redo

- The loop deadline change, the shared precise-wait helper, the 1 Hz config
  gate, or the ground-clamp investigation (measured 0.37 ms/tick).
- Do not treat a contended run as evidence: three of the agent's own test pairs
  plus the shared run were alive for `20261202_072148` (non-evidence).

## Notes for the next agent

- Builds: EXE via an approved `agent-build`? No — EXE changes use
  `--request build` after an approved request; game-DLL changes use
  `--request agent-build --build-request <id>`. Queue `build-note.py` first.
- Attack is 1 Hz in the resident loop; config changes now apply up to 1 s later.
- Isolated test runs: `--start-test-run --test-profile <p> --test-launch-mode
  <n> --test-map <m> --test-build-id <exe> --test-game-generation <gen>`.
  `devscripts/dev-profiles/zero-actor-floor.json` was added for the 0-actor
  floor; note that its TDM mode never reaches "active" for the client, so
  `--start-test-run` reports failure while the server journal is still valid.
- Stop your own test runs before measuring another run; leftover pairs inflate
  tick cost and make the numbers non-evidence.
