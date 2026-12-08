# Rocket League physics-first handoff and regression proof plan

**Date:** 2026-12-07  
**Status:** planning handoff only; no gameplay change, runtime reproduction, or performance pass is claimed.  
**New user context:** `ctx-35f68ee1cda7` (verbatim, linked in the shared brain)  
**Primary backlog:** `issue-76c1a6c2ff82`  
**Related owners:** `issue-9a83c12db29a` (RL physics parity), `issue-f7be57b463a0` (all-mode performance and RL regressions), `issue-e69d9b2c3837` (existing per-run performance evaluator).  
**Prior handoff:** [`2026-12-06-rl-physics-evidence-driven-handoff.md`](2026-12-06-rl-physics-evidence-driven-handoff.md)

## User priority

The latest request says “but lets physics first”; NPC behavior and 1v1/2v2/3v3 combat modes come later. It adds side-dodge cancellation, car/ball contact for dribbling, air dribbles and flip resets, wheel contact across wall/floor transitions, wall landings, fixed-tick variable jump height, and a request for a handoff proving controls plus the 240 FPS client / 60 Hz simulation goals.

Keep the quoted values from the user as requirements to review: jump starts immediately; holding for 1–5 60 Hz ticks yields minimum jump, 6–15 ticks ramps linearly to maximum. “Client side ticks” needs interpretation against the authoritative 60 Hz simulation and networking contracts before implementation; do not make gameplay authority render-rate dependent.

## Evidence boundary at handoff time

**Direct observations:** the current dev-loop reports run `20261207_190347_01`, map `rl_arena`, mode `vehicle_freeplay`, zero NPCs, EXE build identity `2026-12-06T19:03:00.569282Z:932e6f5d13b5e7eb074e3fa18d83c02a8a72de1b80bf014ce6ef738165faed2f`, game-DLL generation 1092, and `published_stale`. A client/server process pair is live. Its journals are large and active.

**What that proves:** a relevant RL freeplay session exists for read-only discovery and is pinned to an older/stale published EXE. It does not reproduce the newly reported dodge, dribble, flip-reset, wheel-transition, wall-landing, or jump-hold symptoms.

**Unknown:** whether any symptom currently reproduces, its first incorrect simulation state/owner, whether present controls meet the 240 FPS and fixed 60 Hz targets under the requested workload, and whether the current build meets the latest source state. Do not adopt, stop, or relaunch the live session as part of this handoff.

## Ordered work

1. **Pin and reproduce one physics case at a time.** Use `rl_arena`; record exact input/controller action, initial state, build and DLL generation, run IDs, client/server journals, and user-visible result. Start with ball movement and car-ball contact because the existing backlog prioritizes ball authority and the user again says physics first. Include dribble, air-dribble, and flip-reset cases as separate cases, not one broad “ball works” assertion.
2. **Trace the first divergence before tuning.** For ball continuity, distinguish local prediction, authoritative server trajectory, reconciliation correction, and rendered pose. For wheel/wall contact, capture per-wheel support/contact and transition state at floor-wall corners and curved transitions. The suggested wheel-size/hitbox explanation is a hypothesis only. Compare current behavior with the RocketSim/Bullet-owned contracts and the shared collision owner; do not add special cases or copy constants without evidence and spec review.
3. **Specify and verify controls separately.** Reproduce side-dodge rotation and cancellation, then define the intended cancel input and stop condition in the owning behavior rule. For variable jump, specify tick counting, min/max impulse, ramp, release behavior, network replication/authority, and reset/edge cases before editing. Prove the user’s 1–5 and 6–15 tick bands at fixed 60 Hz and show render FPS does not change jump results. Keep camera assistance for flip resets as a separate presentation case after ball/car physics is understood.
4. **Preserve known-good behavior.** Capture and compare the currently improved landing behavior as a guard case on the same map and geometry. A new physics result cannot pass by regressing accepted landing behavior.
5. **Only after creator acceptance, convert routes into regressions.** Follow the recovery plan: creator-led visible play first; repeat the same accepted route; then add/repair narrowly scoped cases in existing `devscripts/rl-regression.py` and `devscripts/scenarios/suites/rl_gold_baseline_v1.json`. Do not create a parallel runner. Report each case as `PASS`, `FAIL`, `INCONCLUSIVE`, or `NOT RUN`; missing event, identity, sample, or route evidence is never PASS. Validate each important assertion with a known-bad fixture/mutation so the evaluator is shown to reject a broken result; this validates the test, not gameplay.
6. **Run performance as a separate, matched gate.** Client target is every rendered frame at or below 4.167 ms for the qualifying window under `R-PERF-CLIENT-240-01`; server simulation remains fixed 60 Hz and its tick-cost/overrun gate is separately reported. Pin hardware/display, map, workload, actors, frame count/window, executable/build and DLL generation, and journals. Report distributions and over-budget counts, not average FPS alone. Run behavior regressions and performance workloads against the same artifact when possible, but do not let a performance pass imply control correctness or vice versa.
7. **Aggregate without hiding gaps.** The requested “one test” should be one command/report orchestrating the existing behavior suite plus the canonical client/server performance evaluators. It should list every case, exact evidence identity, required and forbidden events, threshold, and result. It is a dashboard over distinct proofs, not one synthetic test claiming all behavior. Missing controls or workload coverage remain visibly `NOT RUN`/`INCONCLUSIVE` until added and reviewed.
8. **Defer NPC difficulty and duel/team modes.** Keep them in backlog for after physics. Do not mix NPC tuning or mode work into the physics-first acceptance run.

## Acceptance evidence

- Separate pinned live client/server evidence for each accepted physics/control case, plus creator visual/feel acceptance.
- Ball trajectory and contact evidence across client prediction/server authority, including dribble, aerial contact, and flip-reset routes.
- Wheel support/contact evidence across flat floor, wall, curved transition, and landing cases; hypothesized geometry cause either confirmed or rejected with trace evidence.
- Side-dodge cancellation and jump-height results tied to exact input and fixed simulation ticks; same input sequence produces the same tick-level result at different render rates.
- Existing accepted landing route remains passing.
- A single documented invocation produces a complete matrix report; all missing evidence is explicit and no unrun case is green.
- Separate client 240 FPS per-frame and server 60 Hz evidence with pinned workload and artifact. Do not claim the gate is met from an average, old run, or successful build.
- Negative controls make the evaluator fail when a required behavior event/result is removed or an invalid performance sample is supplied.

## Specs and ownership to resolve

Follow `docs/ROUTER.md`. The recovery plan, `docs/specs/vehicles/rl-freeplay-1to1.md`, and `docs/specs/vehicles/rocketsim-parity.md` own scenario discipline and behavior contracts; `docs/specs/performance/performance.md` owns client/server thresholds; `docs/specs/performance/perf-report-overlay.md` owns performance reporting. The parent backlog and existing regression/performance issues should be updated by their owners to include these new cases and the aggregate command/report. This handoff does not assign implementation work or replace those specs.

## Immediate next steps

1. `rl-issue-spec` reviews `ctx-35f68ee1cda7` and updates `issue-76c1a6c2ff82` task order/acceptance while retaining the verbatim context and accepted landing guard.
2. `perf-gate` aligns the RL workload report with `issue-f7be57b463a0` and the existing evaluator issue `issue-e69d9b2c3837`; state the exact remaining coverage gap for one-command proof.
3. Physics/control feature work remains unowned until explicitly claimed through the coordinator. First implementation should wait for the relevant behavior contract and a reproduced case.
