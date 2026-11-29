# Payload NPC stall: Recast bake root cause, remaining payload work handed off

# Task

- Task ID: work-592dbf3e7e35 (session started after the acceptance closure)
- Session ID: session-20c641fe98db
- Owner: payload-vertical-continue
- Focus: 25 s payload NPC tick, below-map fall sample, rocket jump, vertical planner
- Summary: proved the 25 s NPC tick is a synchronous full Recast navmesh bake
  inside the fixed simulation tick, because the documented pre-gameplay
  `prepare()` is never called; posted the measurement and fix options. Runtime
  sampling of the remaining items was blocked by host contention (five other
  agents' `mimita.exe` processes plus a build) and by the known client join
  defect. Wrote a continuation handoff.
- Status: STALL_ROOT_CAUSE_PROVEN; REMAINING ITEMS HANDED OFF
- Date, time, timezone: 2026-11-29T03:12Z

# Pre-existing changes

- The shared checkout was dirty from many agents. This session edited no source
  file. It created this changelog and
  `docs/handoffs/2026-11-29-payload-recast-bake-and-remaining-work-handoff.md`,
  and appended evidence to `issue-11b5b11aea32`.
- No test run of this session was left running; each `--start-test-run` that
  failed readiness exited on its own.

# Findings

## 25 s NPC tick (issue-11b5b11aea32)

- `npc.tick-cost` names `worst_ai_actor 100022`, `worst_ai_ms 24754.7`
  (mimita-pipes run `20261129_024917`) and `24542` (payload1 run
  `20261129_003911`).
- `npc.nav.recast-query-breakdown` for the same stall:
  `full_mesh_build_attempted=true`, `had_mesh_before_setup=false`,
  `mesh_setup_ms=24739.94`, `query_ms=24742.20`, `find_path_ms=0.0`,
  `source_triangles=17622`, `navmesh_polygons=3809`.
- `RecastNavigationBackend::prepare()` is documented in
  `src/npc/recast-navigation.h` as the pre-gameplay bake, and no call exists in
  `src/`. The navigator calls `query()` only, so the first long-range query
  builds the entire mesh inside the tick.

## Runtime blocking today

- Run `20261129_030515` (gen 868): client never observed active mode after 2400
  server ticks, max stall 262 ms — the server was healthy; this matches the
  known join defect, not a regression.
- Next attempt on gen 868 failed readiness at tick 493 with a 2.3 s stall and
  ~3 Hz tick progress, while five other `mimita.exe` processes and a build were
  running at ~71% host CPU. Sampling was therefore not trustworthy and was
  stopped rather than layered on more load.

# Specification alignment

- AGENTS.md gates 0b/0c/4: read the server journal instead of trusting the
  readiness message, separated build evidence from runtime evidence, did not
  stop other agents' processes, preserved quarantined caches and evidence
  reports, and recorded the wait reason.
- No source change was made, so no build request or note was needed.

# Validation

- Root cause is measured from two independent runs on two maps with the existing
  `npc.tick-cost` and `npc.nav.recast-query-breakdown` events; no new
  diagnostic was added.
- Closed items from the earlier session stay proven on
  `evidence-68536aa37d17` and `evidence-08f15817951d`.

# Next steps

1. Place the Recast bake before the fixed tick loop (or make it tiled and
   bounded) per the handoff section 2, then confirm `had_mesh_before_setup=true`.
2. Re-sample below-map falls on an idle machine (or with fewer competing runs).
3. Build a tall-rise rocket scenario to exercise `npc.rocket-jump`.
4. Only then add goal-directed climb targets and actor bounce.
