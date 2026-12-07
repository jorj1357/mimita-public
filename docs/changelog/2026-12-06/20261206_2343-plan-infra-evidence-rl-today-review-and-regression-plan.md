# Rocket League today-vs-prior review and tiered regression plan

- Task ID: wake-8182d682b5ca / ctx-7156ae6260ee
- Session ID: OPENCODE_SESSION_ID (plan-infra-evidence wake)
- Owner: plan-infra-evidence
- Focus: issue-52c98d955e08, issue-37a27bfdc575, devscripts/scenarios, devscripts/performance-scenes.json
- Summary: Reviewed what 2026-12-06 changed versus prior days for Rocket League and performance, separated direct evidence from inference, and proposed a tiered regression plan that reuses the existing scenario recorder/playback, perf gate, and proof ledger.
- Status: Plan recorded; no source/config change, no build, no runtime started.
- Date, time, timezone: 2026-12-06T23:43:00Z
- Branch: codex/creative-studio
- Base commit: fa2a9e59cb0530a8bb799f1d900e81e32b531f3c (shared tree had unrelated uncommitted changes)

# Requested behavior

- User context ctx-7156ae6260ee: Rocket League is the best it has felt so far, performance feels very good, almost 1:1, a few small things off. The user asks to review what was done differently today versus other days, learn from it, and add regression tests so the good behavior cannot silently regress.
- A second user context (ctx-ebde80dec254) asks for the same regression discipline for animations and every editor; that slice is routed through issue-37a27bfdc575.

# Evidence reviewed

- Git: 6 commits and 82 changelogs on 2026-12-06, versus 1/25 on 12-05, 1/49 on 12-04, 13/32 on 12-03.
- RL handling delta since 7a156d0a: vehicle-system.cpp +310, physical-entity.cpp +568, collision-glb-main.cpp +32. 00d73157 added the 3-ray wheel contact envelope; 614d969b and d1606c0c changed the shared contact solver. fa2a9e59's vehicle change is diagnostics only.
- 2e2d3ecf changed fullscreen 0->6 and dash_grace_seconds 1.0->0.2. Whether RL freeplay consumes dash_grace is unverified.
- Perf gate payload attempts were INCONCLUSIVE (host contention, unfocused, gameplay absent); payload client p50 moved 10.21 -> 6.36 ms, still above 4.167 ms. RL freeplay run 20261206_231402 tail summary was p95-of-p95 6.068 ms, p99-of-p99 9.370 ms; server total-max p95 16.777 ms, max 92.426 ms.
- RL scenario audit at 21:36: 34 sidecars = 5 PASS, 17 FAIL, 12 INCONCLUSIVE.
- Existing capability: scenario_startrecord/scenario_endrecord, input_playback, merged schema-2 tracks (src/devtools/scenario-tracks.h), spec docs/specs/dev-loop/scenario-input-recording.md, perf-goal-gate.py, client-240-ratchet.py.

# Decision record

- Problem and observed evidence: the user reports the best feel yet, but no matched before/after run, recorded input route, or passing performance gate exists. Today's commits mix contact-solver changes, presentation config, gameplay tuning, and diagnostics, so the improvement cannot be attributed and the current good behavior is unprotected. The RL scenario matrix is mostly non-PASS and only the perf gate has mutation-tested assertions.
- Options considered:
  1. Claim today's commits caused the improvement and tune further now. Rejected: no matched evidence; a wrong attribution would change the best-known behavior blindly.
  2. Do nothing until the performance gate passes. Rejected: the feel baseline does not depend on the frame gate passing, and waiting loses the still-live session.
  3. Freeze identity plus a recorded input route, add per-observable track comparison and event predicates, then ratchet performance separately. Chosen: it protects the accepted behavior with the capability that already exists and keeps human feel, client FPS, and server Hz as separate claims.
- Why this option: the recorder/playback and sidecar result system already exist; the missing pieces are a recorded RL route, a track-comparison step, and a mutation check that proves the test can fail. It also avoids inventing a second gate or a second journal.
- Falsifiable check: replay the recorded route on a known-worse build or a one-constant perturbation and require FAIL; then replay on the accepted build and require PASS within the named tolerances. Change one pinned config hash and confirm the baseline is marked stale before a new completion claim.
- Rollback: no behavior changed; delete this changelog entry and the appended issue review/suggestion if the plan is rejected.

# Changed records

- issue-52c98d955e08: review `today-delta-review-and-tiered-regression-plan` appended.
- issue-37a27bfdc575: suggestion appended (baseline pins config hashes; editor smoke buckets).
- No source, config, spec, or build artifact changed.

# Validation

- Read-only git/changelog/scenario/resource-sidecar inspection; no build, no run, no compiler.
- `brain_check.build_resource_gaps` keys a00735, 769fb1, 8a8000 were checked against docs/issues and are already recorded in issue-136d4553ff92 (and b9edd402e658/dad84e4e7c50); no duplicate report was appended.

# Risks and open items

- The remaining feel gaps are still unnamed; the gold route needs the user driving.
- The client exited during a hot-swap, so the accepted session cannot be re-observed; the baseline must be captured on a fresh session.
- Host contention blocks a valid performance ratchet run; that is a scheduling problem, not a gate setting.

# Human acceptance

Not claimed. The user's "best so far" is preserved as human evidence, not as a numerical pass.

# Agent handoff context

- Owner: issue-52c98d955e08 owner for the gold record; rl-physics-evidence/vehicle owner for the in-flight fuzz-probe fix; infra-evidence for the RL perf scene and track comparison.
- Next exact step: record rl_gold_route_01 in-game with `scenario_startrecord`, then replay it on a pinned generation.
