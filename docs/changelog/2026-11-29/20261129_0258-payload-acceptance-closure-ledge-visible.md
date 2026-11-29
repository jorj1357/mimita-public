# Payload acceptance closure: ledge guard observable, crash issue done

# Task

- Task ID: work-e7c9b4c09ff7
- Session ID: session-a474467d45cc
- Owner: payload-vertical-continue
- Focus: close the remaining payload acceptance clauses from the 2026-11-29 handoff
- Summary: promoted the bounded ledge-guard diagnostic to `Important` so its
  acceptance clause is observable, amended the crash issue proof expectation to
  payload-observable events, validated both in a 298 s pinned payload run, and
  closed the crash and diagnostic issues. No gameplay behaviour changed.
- Status: ACCEPTANCE_CLAUSES_CLOSED
- Date, time, timezone: 2026-11-29T02:58Z

# Pre-existing changes

- The shared checkout was dirty from other agents (vehicles, collision,
  animation, map editor). This session edited exactly one source line plus a
  comment block in `src/npc/npc.cpp`, two coordination-visible docs, and its own
  evidence reports. Nothing else was reverted or overwritten.
- Files created or modified by this session: `src/npc/npc.cpp` (ledge-guard
  level), `docs/handoffs/2026-11-29-payload-vertical-traversal-and-crash-handoff.md`
  (status section), this changelog,
  `.dev/measurements/20261129_025029-ledge-guard-visible.json`.

# Requested behavior

Close the remaining payload acceptance clauses: make `npc.ledge-guard` evidence
possible, decide the `npc.movement-metric` proof question without emitting 23
events per second, and re-check the below-map respawn clause.

# Exact implementation changes

## File: `src/npc/npc.cpp`

- Lines/functions/headings: the ledge-guard diagnostic inside
  `NpcSystem::updateOneNpc` (about line 2836).
- Old content: `StructuredLevel::Verbose, "npc.ledge-guard"`.
- New content: `StructuredLevel::Important, "npc.ledge-guard"` plus a comment
  explaining that `npc_movement` is configured at `important` and that the 1 Hz
  thread-local bound above keeps the event bounded.
- Reason: the handoff acceptance requires ledge-guard evidence, and a Verbose
  event never reaches `events.jsonl` under the shipped configuration.

# Specification alignment

- AGENTS.md gates 0/0b/4/6: one approved build request (auto policy,
  `build-request-6a6cd3928def`), build note `cdcb8c63535c`, no second
  concurrent build, edit lease taken and released, proof recorded separately
  from build evidence.
- No gameplay tuning changed; only diagnostic visibility.

# Validation

- Build: generation 867 published (revision `a87197e0`, snapshot `fde81b`
  contains the change), `current.json` status ok.
- Pinned run `20261129_025029`: gen 867, `mimita-pipes`, payload,
  `tdm-validation`, launch mode 15, 23 roster NPCs, 298.1 s, final tick 13427.
  - `process.crash` 0.
  - `npc.adoption.breakdown` 23/23.
  - `npc.ledge-guard` 248 events, about 0.83/s, `probe_m` 1.2-4.0, both teams.
  - `payload.team-metrics` 19 samples, `blocked_meters` max 113.3,
    `both_seconds` max 9.4 (contest finally occurred).
  - `npc.below-map.respawned` 0 (counter-sample to 7 on generation 855).
- Evidence ids: `evidence-68536aa37d17` (crash issue) and
  `evidence-08f15817951d` (diagnostic issue); proof tasks
  `task-proof-d3db4b76eab8` and `task-proof-c5944c6cc121` proven.
- Report: `.dev/measurements/20261129_025029-ledge-guard-visible.json`.

# Issues

- `issue-b2e5188f5c90`: proof expectation amended (payload cannot emit
  `npc.movement-metric`), then **closed/done**.
- `issue-31a01cd8c970`: **closed/done**.
- `issue-1d1b9c62ac08`: counter-sample posted; stays open.
- `issue-11b5b11aea32`: unchanged; payload1 still fails readiness intermittently
  on a ~25 s NPC tick (a repeat attempt on 867 failed, then a retry reached
  online).

# Next steps

1. Investigate the ~25 s payload1 NPC tick; it is the only thing still blocking
   the smaller payload map.
2. Decide whether the below-map fall class is closed now that 867 shows 0 in
   298 s, with a longer or repeated sample.
3. Exercise `npc.rocket-jump` with a tall-rise scenario.
4. Extend the vertical planner only after those.
