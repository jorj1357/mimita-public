# issue-9badc87f2ef9: Infinite World movement-first presentation and high-speed generation

## Human report (verbatim, immutable)

> can we make the infinite world modes presented nicer and more movemnt focuse dlike
> 
> getting ti so u can go like 100k m/s and it is still auto generating


## Agent suggestion

### 2026-12-09T02:25:36.769Z — infinite-world-movement

Observed code/spec gap (2026-12-09): the existing Infinite XXITY target is 1,000 m/s (docs/specs/procedural-infinite-world/procedural-infinite-world.md), while the new user target is 100,000 m/s (100x). In src/procedural/infinite-world-runtime.cpp, grid cells are ordered by Manhattan distance from the current cell and installed using per-frame chunk-count/time budgets; no velocity-direction lookahead is visible in the inspected tick path. Current world-stream.update emits position, cell, added/pending/attempted/budget/loaded/desired/radius/revision, but not the spec-required travel_speed_mps/lookahead_distance_m fields. The existing spec's requested fast-travel fields and 1,000 m/s scenario therefore appear not yet implemented in this path. evidence-watch found no live game process, so this is source/spec inspection only. Recommend first extend the existing issue's proof baseline and establish measured chunk-ready p99.99 and coverage under 1,000 m/s, then design 100,000 m/s as a speed-aware predicted corridor with bounded near/mid/far representations; do not assume full-detail sequential generation can catch up.
