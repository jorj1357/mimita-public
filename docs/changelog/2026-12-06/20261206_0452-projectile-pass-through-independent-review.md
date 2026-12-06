# Projectile pass-through issue: independent source review and ownership routing

## Changes

- Reviewed high-priority user context `ctx-03912d1d1b0f` (wake
  `wake-77756a838061`), already linked to `issue-2be3a893dc5e` ("Payload
  deathball projectiles saturate the per-tick step budget and cost ~11
  ms/tick"). No duplicate issue created.
- Assigned `issue-2be3a893dc5e` to `npc-server-perf`, the author named by build
  note `a24d80b199ff` for the in-flight projectile change; reassign if wrong.
- Appended one source-level review (review id 892, verdict
  `needs-runtime-proof`) with direct observations, inference/uncertainty, and
  the smallest discriminating runtime check.
- Acknowledged `ctx-03912d1d1b0f` for `map-save-investigation`.

## Findings

- Direct: at HEAD, `simulateProjectileTick` runs the full 7-feature
  `sweepSphereTriangle` test over every broadphase triangle candidate,
  regardless of pass-through flags; each capsule sweep binary-refines 10
  iterations (`src/combat/projectile-simulation.cpp:295-297`).
- Direct: the shared tree has an uncommitted 35+/10- change to
  `src/combat/projectile-simulation.cpp` (working-tree lines 469-507) that
  gates that loop for `passThroughWorld && !bounceEnabled && maxBounceCount <= 0`
  and reports world pass-through from the broadphase candidate set. It was not
  edited by this session.
- Direct: `queryTrianglesSwept` is an AABB gather inflated by radius
  (`src/network/server-projectiles.cpp:479-487`), and `passedThroughWorld`
  drives wall decay `age += tickDt * (wallDecayMultiplier - 1)` plus the
  rate-limited `deathball.wall-pass` log (`server-projectiles.cpp:1970-1988`).
- Inference, not measured: 244 active projectiles matches 23 NPCs x 1/s x 10 s
  lifetime, so baseline deathballs mostly live their full lifetime; if the AABB
  set flags most ticks, wall decay at multiplier 3 would materially shorten
  lifetimes and change payload pressure.
- Unknown: the claimed `<3 ms/tick` projectile phase, `>=59 Hz`, and continued
  actor pass-through damage. The issue has no run manifest, exact build
  identity, or journal (development-overseer already asked for them). This
  review is not runtime proof.

## Gate status

- Source: no source or config edited; append-only issue/coordination records
  and this changelog only.
- Build: none requested or performed. The in-flight gen-1059 attempt
  `game-dll-20261206T044829718243Z-0092ff` was observed read-only.
- Runtime: no test run started; no process stopped or adopted.
- Proof: none claimed; the issue stays open and unproven.

## Next step

After the in-flight build publishes, rerun the pinned 24-actor payload
baseline and compare with generation 1059: `server.world-phase-window`
projectiles_ms; `server.projectile.tick-cost`
active/moving/budget_skipped/simulation_ms/p50/p95/max;
`deathball.wall-pass` per projectile-second and mean age at despawn; and at
least one `deathball.contact` actor-damage event. If the wall-pass rate rises
materially, gate the decay on an exact sphere-vs-candidate distance
(`closestPointOnTriangle`) instead of AABB overlap.
