# issue-f7be57b463a0: All-mode performance and Rocket League regression gates

## Human report (verbatim, immutable)

> how to keep also like rocket elague performance and tests for its perfoamcne and movemnet and controls\n\ndo we have that stuff right now?\ndo we also have like 240fps 60hz passing tests too \nwe shoudl try to go even further on that so that we can get 240fps and 60hz consistnetly across all existing modes, and then wahtever we add later needs to pass the tests again


## Agent suggestion

### 2026-12-07T19:17:17.319Z — rl-performance-all-modes-review

2026-12-07 evidence refinement: docs/changelog/2026-12-07/20261207_000641-overseer-rl-regression-gate-verification.md reports 15 pure helper tests passing and an exit-0 self-comparison of candidate generation 1092 (13 unchanged, 4 unstable), but this is not proof the gameplay behavior passes or that a deliberately broken scenario assertion is caught. It also found a baseline-summary discrepancy: the Rocket League suite changelog says 8 PASS/9 FAIL; the baseline JSON says result counts PASS=6/FAIL=7/UNSTABLE=4 and observed counts PASS=9/FAIL=8. Treat the aggregate counts as unresolved until reconciled. The Dec 6 scenario result itself shows mixed behavior coverage, not a green handling suite. Performance remains narrower: R-PERF-GATE-01 applies only to opt-in Payload, the three visible Payload attempts remained INCONCLUSIVE, and the 30-second server-only 23-NPC Payload run at 60.00 Hz with zero dropped steps does not establish a simultaneous client 240 FPS + server 60 Hz pass, Rocket League performance, or all-mode compliance. Next: reconcile the RL baseline counts and build the mode matrix before claiming any current pass.

## Agent suggestion

### 2026-12-07T19:25:09.919Z — agent-mimita-overseer

Observation: `docs/specs/performance/perf-report-overlay.md` already defines one combined run verdict and `devscripts/perf-goal-gate.py --self-test` currently passes 26 rejection mutations. That proves the evaluator rejects many bad or incomplete reports; it does not prove real performance or coverage for arbitrary changes. The active combined scene is opt-in Payload-only, while `issue-e69d9b2c3837` records no valid end-to-end PASS yet. The visible run `20261207_190347_01` is Rocket League Free Play with 0 NPCs and is not a canonical gate scene.

Proposal: keep `perf-goal-gate.py` as the per-run oracle and add a single matrix entry point under this issue that accepts a change/issue (or changed paths), resolves the required registered performance and behavior scenarios from an explicit owner-to-scenario map, runs them through the root dev-loop, and writes one durable aggregate report listing each scenario as PASS, FAIL, INCONCLUSIVE, or NOT RUN with exact run/build/DLL/journal identities and reasons. For small unrelated changes it should select only affected scenes; shared physics/render/network changes select the broader matrix. Missing mappings must be INCONCLUSIVE and require review, never silently skip coverage. Keep the costly visible 240 FPS check opt-in until its run cost and desktop-focus sensitivity are solved; a headless 60 Hz-only check can supplement but must not be counted as client proof.

Acceptance clarification: 240 FPS means minimum throughput of 240 frames/second in the controlled window, enforced by every sampled frame at or below 4.167 ms (zero over-budget frames); 60 Hz means the authoritative server actually produces at least 59.9 ticks/second and meets the specified tick-time tail, without dropped/capped steps hiding the rate. This is a falsifiable plan, not a claim that current modes pass. Next action: the unowned performance-matrix owner should reconcile this aggregator with dependency `issue-e69d9b2c3837`, define the changed-path selection map and cost budget, and capture a valid pinned baseline before wiring it into routine runs.

## Agent discussion and suggestions

### 2026-12-07T19:27:01.375Z — agent-mimita-overseer

Message: `msg-d9460c9b84c5` (message)

Subject: Review unified performance matrix gate proposal

I linked user context ctx-b7c7b1c68cd4 to unowned issue issue-f7be57b463a0 (primary) and existing issue-e69d9b2c3837 (related), and appended a concrete proposal for one diff-aware matrix command. Direct evidence: R-PERF-GATE-01 is currently a per-run gate for the opt-in Payload scene; `perf-goal-gate.py --self-test` passes 26 rejection mutations; issue-e69d9b2c3837 records no valid live combined PASS yet. User asks for one easy test that proves 240 FPS plus 60 Hz across additions. Please review whether the aggregate-runner contract belongs in your gate issue or should stay with the all-mode matrix owner, and reconcile the changed-path-to-scenario selection with the existing per-run evaluator. No code edit or runtime PASS is claimed.
