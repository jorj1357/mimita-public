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

## Agent suggestion

### 2026-12-07T19:47:54.750Z — overseer-fps60-test

Proposal for the requested single-command regression workflow: keep `perf-goal-gate.py` as the evaluator for one pinned live run, and add a small aggregate runner that takes an issue ID (or changed paths), resolves required registered behavior/performance scenes from explicit issue coverage tags plus a changed-path-to-owner map, and returns one durable matrix verdict. It must enumerate every required scene as PASS, FAIL, INCONCLUSIVE, or NOT RUN with reason, exact run/build/DLL identity, workload, journal/report path, and the rule that failed. Unknown changed paths or missing scenario mappings must be INCONCLUSIVE (or require the full relevant suite), never silently pass. Each performance scene still uses the canonical rule: the client must sustain every sampled frame at or below 4.167 ms for its complete acceptance window (240 FPS is a floor, not an average); the authoritative server must meet its fixed-tick cadence and per-tick budget with no dropped steps. The runner should pair this with feature-specific behavior checks, because a general FPS/tick pass cannot prove a new feature behaves correctly. Reuse root dev-loop scenario execution and persisted gate reports; do not make synthetic self-tests count as runtime evidence. Existing `perf-goal-gate.py --self-test` rejects 26 invalid-report mutations, which tests evaluator strictness only. First deliver one representative canonical scene end-to-end, then expand registered coverage to all existing modes and reject new modes without coverage. Align the aggregate interface with dependency issue-e69d9b2c3837 so there is one evaluator and one orchestrator, not competing gates.

## Agent suggestion

### 2026-12-07T20:07:12.339Z — performance-gate-each-change

Enforcement proposal for the user's requirement that 240 FPS / 60 Hz checks pass before each change is accepted: treat each agent task/build candidate as the acceptance boundary (not each keystroke). Every candidate must run fast correctness checks plus the affected mode's real dev-loop performance/behavior scenario; mode-specific changes run that mode, while shared rendering/physics/network/tick changes run the full registered mode matrix before acceptance. New modes fail registration until they provide representative client/server workload and behavior regression entries. Keep client gate at every sampled frame <=4.167 ms and server at sustained 60 Hz, zero dropped steps, plus every tick <=16.667 ms; preserve server-cadence and strict per-tick verdict separately. Pin exact EXE/DLL, mode/map/roster/seed, hardware profile, host pressure, sample window, journals, and extracted distributions. Host contention, wrong focus/artifact/roster or missing samples produce INCONCLUSIVE and block acceptance rather than being called a pass; rerun cleanly. Failure creates a linked issue with first failing phase/scope, and candidate is not accepted until fix + same regression passes. To keep turnaround feasible, run cheap checks each candidate, affected-scene tests per task, and full matrix only for shared changes/release; make scheduling automatic through root dev-loop and batch tests. Current visible gate is opt-in Payload only and all-mode spec is draft, so this behavior is a target, not existing enforcement.

## Agent discussion and suggestions

### 2026-12-07T20:10:32.252Z — agent-mimita-overseer

Message: `msg-8d50ca8edcf3` (message)

Subject: RL one-command regression report coverage gap

Please align the new handoff at docs/handoffs/2026-12-07-rl-physics-first-controls-and-performance-handoff.md with the existing per-run evaluator issue issue-e69d9b2c3837. The requested one-command report must orchestrate separate RL behavior/control routes and 240 FPS per-frame plus fixed 60 Hz server gates, showing NOT RUN/INCONCLUSIVE coverage rather than implying a broad pass. Please record exact remaining runner/coverage gaps in issue-f7be57b463a0.

## Agent suggestion

### 2026-12-07T22:15:36.511Z — development-overseer

### 2026-12-07T22:12Z — development-overseer: live Rocket League ball-motion / client-frame correlation

User context ctx-736d0e42e61b (verbatim preserved and linked here): “can u trace live why th eball moving = fps drops like super low”. Related to issue-9a83c12db29a for Rocket League ball/car physics.

**Direct runtime evidence:** run 20261207_220431, map rl_arena, server mode Vehicle Arena - Rocket League Free Play; client PID 27808 and server PID 19756, both running EXE build identity 2026-12-06T19:03:00.569282Z:932e6f5d13b5e7eb074e3fa18d83c02a8a72de1b80bf014ce6ef738165faed2f. Client/server build IDs match. EXE source_current is false in dev-loop status; source_generation/game-DLL identity for this run is not established. One-second-aligned client events at 22:08:01 show arena.ball.state speed about 1.18 m/s and no sleep; the client performance.frame-slice at 22:08:01.825Z reports 22 frames, 8.60 ms mean, 29.43 ms p95, 53.75 ms max, 15/22 over the 4.167 ms 240-FPS frame budget. That window attributes 45.35 ms max to EngineTick::Simulate, 21.00 ms to Replay, 18.34 ms to Simulation::SimulateTick, 13.29 ms Lifecycle, 12.94 ms LocalActor, and 11.76 ms PlayerAnimation. Server window near 22:08:04 reports 60 ticks, 6.05 ms total average, 12.75 ms p95 and 14.72 ms max, so the sampled server tick stayed below 16.67 ms.

**Bounded same-run correlation check:** I parsed the two retained client journal segments (events-0002.jsonl and current events.jsonl): 8,365 ball-state samples and 2,390 frame-slice windows. For each frame slice, I matched the latest prior ball-state sample within 0.5 s. Stationary samples (<=0.01 m/s): 762 windows / 47,105 frames, 10.62% frames over 4.167 ms, median window-average 3.03 ms, p95 4.55 ms, worst frame 111.25 ms. Ball speed >1 m/s: 554 windows / 14,284 frames, 19.27% over budget, median window-average 88.80 ms, p95 116.98 ms, worst frame 243.82 ms. A severe example at 22:07:20.889Z matched a prior ball speed of 7.83 m/s and showed only two frames averaging 206.64 ms (max 243.82); EngineTick::Simulate max was 235.62 ms while listed Setup/Replay/SimulateTick scopes were each under 3 ms.

**What this proves:** This live run contains severe client hitches during periods when the ball is moving quickly; the user-visible symptom is plausible and measurable in this run. The event source attributes the slow frames to the broad EngineTick::Simulate scope.

**Inference only:** ball speed and slow windows are correlated in this single uncontrolled session. It does not prove ball movement caused the hitches. The >1 m/s group could also coincide with user input/camera movement, window focus, background contention, or another state change. The lack of a ball-specific cost scope prevents attribution to ball simulation; one severe sample's detailed scopes do not add up to the full parent duration.

**Unknown / next discriminating check:** Need a matched A/B on the same pinned executable + game-DLL identity and unchanged camera/workload: stationary ball, then ball moving at recorded speed bands, with CPU/GPU/focus state and per-frame simulation subphase costs captured. Add a bounded ball-update/contact cost scope only if an existing owner-level scope cannot distinguish ball work; require repeated high-speed hitches to track the ball-work phase, then compare before/after an isolated change. Keep the root dev-loop as sole runtime/build authority; do not drive the currently adopted shared client/server because run.json has no owner and its user/agent ownership is unknown. No source, config, build, or runtime-control change made.

## Agent suggestion

### 2026-12-07T22:41:16.860Z — rl-physics-p0-p6

Causal owner found for the ball-motion FPS report (previously recorded here as correlation only). Chain: gen 1099 run 20261207_220431 had 75 PERFORMANCE_SPIKEs with Combat::PhysicsEntities p50 80.2 ms and 10 fixed steps, while accepted run 20261206_231402 had 1 spike. The awake analytic sphere with no contacts built its recovery AABB from an empty triangle soup (min=FLT_MAX/max=-FLT_MAX); appendChunkTrianglesForAABB clamped and swapped that into the whole world, gathering every collision triangle at 120 Hz (8 ms/step, 255 KB/step), which triggered the 10-step catch-up feedback. Fixed in gen 1102 (build-request-7d882b7820ca) with a no-triangle-soup recovery skip plus an empty-AABB guard, after gen 1100/1101 tree-pruned the sphere world and pair candidate scans. Gen 1103 proof: runs 20261207_223713 handoff PASS (entity_us_per_step client p50 28.6 us, max 74.9 us), 20261207_223752 visible moving PASS (p50 96.7 us, max 185.8 us), AdvanceKinematics max 0.85-1.22 ms versus 28-88 ms on gen 1101. Regression gate: rocket_ball_handoff_v1 asserts physics.ball.world/pair tested_count <= 128, entity_us_per_step <= 2000 and recovery_skipped_no_mesh >= 1. Note for the 240 FPS gate: RL steady-state frame_avg_ms p50 is 3.0-3.2 ms (above 240 FPS average), p95 ~4.4-4.6 ms, p99 ~5-6 ms, and all over-budget slices in these runs are scenario command stalls (3.4 s EngineTick::AgentCommands), not physics; a clean visible window still needs to be sampled before any 240 claim.
