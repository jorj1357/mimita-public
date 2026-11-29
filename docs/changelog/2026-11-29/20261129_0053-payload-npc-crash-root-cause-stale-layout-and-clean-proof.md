# Payload NPC crash: stale-object layout fault, clean generation 855 proof

# Task

- Task ID: work-32d94a281710
- Session ID: session-f99803dd3f34
- Owner: payload-vertical-continue (human-assigned; animation-m2m3 moved to reviewer)
- Focus: docs/handoffs/2026-11-29-payload-vertical-traversal-and-crash-handoff.md
  blocking item, plus the delivered payload metrics, ledge guard, and rocket jump
- Summary: proved the payload roster NPC crash is a stale-object cache fault that
  shipped two `sizeof(Npc)` layouts in one DLL, not an NPC source bug; drove a
  clean rebuild to generation 855; proved the crash gone in a pinned payload run;
  recorded the remaining unproven clauses and delivered diagnostics that cannot
  be observed as configured. No source edit was made.
- Status: BLOCKER_PROVEN_FIXED; follow-up items filed unowned
- Date, time, timezone: 2026-11-29T00:53Z

# Pre-existing changes

- The shared checkout was already dirty from many agents (animation, vehicles,
  map editor, map config, coordination). This session reverted nothing and
  edited no source or config file.
- Files created or modified by this session: this changelog; one regression
  occurrence appended to
  `docs/regressions/dev-loop/game-dll-link-loses-translation-units-REG-2026-11-27.md`;
  one status section appended to the handoff document;
  `.dev/measurements/20261129_004202-payload-crashfix.json` (measurement report).
  Coordination records: issue suggestions, one new build-friction issue, one new
  diagnostic-visibility issue, one new NPC stall issue, one proof task.

# Requested behavior

Continue the handoff: settle the payload roster NPC crash, then verify
`payload.team-metrics`, the NPC ledge guard, the rocket jump, and
`life_path_efficiency`.

# Findings

## Root cause (measured, not inferred)

Generation 851 was linked from objects compiled against two different `Npc`
sizes:

- `build/game/generation-851/game-g851.dll`, `MimitaNet::serverTeamBrainTick`
  at `0x180754ea0`: `lea 0x59a0(%rbx),%rax; cmp %rax,%rbp; je ...`, faulting at
  `0x180754eb3` (`cmpb $0,0x120(%rax)`), reported read `0x283519ffe60`.
- The only TU that build recompiled (`current.json` `compiled: 2`, slowest
  `src/network/server-npcs.cpp`) walks the same vector with `0x59a8`:
  `b10e3a31b3ae8637.bak-20261128T235723Z/c4a85c981c6ffcbc522e.o`, symbol
  `_ZN9MimitaNetL18adoptNewServerNpcs...`, `0x19b20`
  `add $0x59a8,%rax; cmp %rax,%rdx; je`.
- The 8-byte delta is the `src/npc/npc.h` edit at 2026-11-28T23:24:38Z. A
  range-for over a `std::vector` exits only on pointer equality, so a stale
  stride can never terminate and walks off the heap into unmapped memory. This
  explains the earlier `adoptNewServerNpcs` crash (different stale TU), the
  second `serverTeamBrainTick` crash, and why generation 843 (uniform old
  layout) was stable.

The defensive iterator restructure already in the tree is harmless hygiene but
was not the fix; no `reserve()` or wild-write mitigation was needed or applied.

## Build

- Attempt `game-dll-20261129T001258503932Z-d3aa4f` (cold cache after quarantine,
  651 sources, `seeded=0`, 7 jobs) hit the fixed 1080 s cap with 506 TUs
  compiled; `failed_phase=attempt_timeout`, peak host CPU 100%, minimum free
  memory 124 MB.
- The same-revision retry was blocked by the dev-loop guard; the human
  authorized one explicit seal. Attempt
  `game-dll-20261129T003256085104Z-2bfc62` finished from the warm cache
  (146 compiled + 506 warm, 274 s) and published generation **855**
  (`build/game/current.json` `status: ok`, DLL sha `9d22866cd69d`).
- Pre-run check: `game-g855.dll` `serverTeamBrainTick` strides `0x59a8` at all
  six sites with zero `0x59a0` occurrences.

## Runtime proof

Pinned isolated run `20261129_004202`: generation 855, `mimita-pipes`, payload,
`tdm-validation`, launch mode 15, server pid 22636.

- `npc.adoption.breakdown`: `candidate_count` 23, `newly_simulated_count` 23,
  `npc_system_size` 23, `total_ms` 257.3.
- `process.crash`: 0 for the whole run; final heartbeat `tick 22818`,
  `uptime_ms 459968`, `npcs 23`, `players 1`; run was `online` until stopped.
- `npc.spawn.resolved` 67, `payload.cart-state` 127, `payload.team-metrics` 35
  samples, `collision.speed_collapse` 4129.
- Proof task `task-proof-c5944c6cc121` verified `proven`.

## Remaining clauses that did not pass (all filed)

- `npc.below-map.respawned` 7 in 460 s vs the 843 baseline of 0
  (`issue-1d1b9c62ac08`, evidence appended).
- `npc.ledge-guard` is `StructuredLevel::Verbose` while
  `config/debuglogger.json` sets `npc_movement` to `important`, so it can never
  reach a journal (`issue-31a01cd8c970`).
- `npc.movement-metric` (including `life_path_efficiency`) is gated to
  `fun_cs_rush` / `fun_cs_rush_easy`, so payload runs cannot emit it; the
  proof expectation needs amending (`issue-31a01cd8c970`).
- `payload1` cannot reach active mode: one NPC tick takes ~25.5 s, reproduced
  twice; the 843 baseline already had 12.6 s (`issue-11b5b11aea32`).
- `payload.team-metrics` arrived in duplicate bursts of 2-4 identical samples;
  `blocked_meters` stayed 0 because attackers and defenders never shared the
  interaction box in one tick (`both_seconds` 0 for all samples).
- `npc.rocket-jump` 0 occurrences; the feature remains unproven and needs a
  targeted tall-rise scenario.

# Issues

- `issue-c89d18d3b52b` (new, build-friction): object cache ships mixed struct
  layouts after a header-only edit.
- `issue-31a01cd8c970` (new, improvement): delivered diagnostics that cannot be
  observed at the configured level/profile.
- `issue-11b5b11aea32` (new, bug): payload1 NPC tick spike to 25.5 s.
- `issue-b2e5188f5c90`: full evidence and runtime proof appended; assigned to
  payload-vertical-continue.
- `issue-a6890271d414`: cold-build timeout occurrence and suggested
  auto-resume appended.

# Specification alignment

- AGENTS.md gates 0, 0b, 0c, 0d, 2, 4, 6: one shared build at a time, approved
  request plus one human-authorized seal, build evidence reported separately
  from runtime evidence, postmortem read, no duplicate issues, no edit to
  another agent's leased files, and no scope-changing code change.
- Build approval: the requester/human recorded the seal explicitly; no second
  concurrent build was started.

# Validation

- `current.json` generation 855 `status: ok`; handoff acceptance run
  `20261129_004202` shows 23 adopted NPCs and zero crashes over 460 s.
- Pre-run module stride check on the published DLL.
- `measure-events.py` report persisted at
  `.dev/measurements/20261129_004202-payload-crashfix.json`.
- Test processes from this session (`22636`, `22804`) were stopped through
  `--stop-test-run`; no other agent's runtime was touched.

# Next steps

1. Amend the proof expectation on `issue-b2e5188f5c90` to the events that can
   carry payload evidence, or run an FCS profile for `movement-metric`.
2. Decide whether `npc.ledge-guard` moves to `important` (already 1 Hz bounded)
   so the acceptance clause is observable.
3. Investigate the 25.5 s payload1 NPC tick, then the below-map falls and the
   duplicate metric samples.
4. Extend the vertical planner only after the above; goal-directed intermediate
   climb targets and actor bounce are still not implemented.
