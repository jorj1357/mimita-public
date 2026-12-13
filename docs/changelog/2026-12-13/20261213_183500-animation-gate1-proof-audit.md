# Animation Gate 1 proof audit

## Task

- Date: 2026-12-13 (UTC)
- Issue: issue-7c963343e9bf
- Status: Gate 1 checklist recorded; runtime proof remains blocked/not tested.

## Evidence

- The issue already includes broad animation scope, nine ordered child tasks, linked animation rules, numeric pose/arm limits, and evaluator capabilities for ordering, identity, causal links, setup exclusion, and numeric comparisons.
- Current source emits `anim.pose.aim` from `Player::updateProceduralAnimation` (`src/entities/player-animation.cpp`, around lines 2086-2197), but sampling is selected-actor/one-second gated and omits the four aim-gate booleans. The specified healthy interpolation, tick-pair, snap, and arm-oscillation events do not currently have source emitters in the searched code.
- Existing `npc_final_pose_soak_v1.json` checks pose containment/collision, and `arm_ragdoll_probe_v1.json` checks a mace ragdoll action. Neither establishes continuous walking/aim smoothness.
- `evidence-watch list --json` returned no live processes. Dev-loop status reported a stale published generation (20 versus source generation 89) and pending build state. These artifacts cannot prove the current candidate.
- Evaluator tests and old run notes are not runtime proof of the requested behavior.

## Decision record

- Problem: Strengthen Gate 1 for the animation issue without treating missing diagnostics, stale artifacts, or evaluator fixtures as proof that visible animation is smooth.
- Options considered: declare the current issue ready and use event absence as a pass (rejected because required samples/detectors are missing); add more ungrounded numeric limits (rejected because barrel-angle and some visual tolerances lack an accepted baseline); document an evidence-first run order and make detector coverage a prerequisite (chosen).
- Rationale: A valid Gate 1 needs pinned source/build/run identity, baseline and candidate workloads, covered actor/action samples, owner-level causal diagnostics, mutation-sensitive assertions, regression and performance results. Human visual acceptance remains a separate Gate 2.
- Falsifiable check: On a current pinned candidate, each required actor/action row emits valid experiment-scoped samples; every rule-backed assertion passes; evaluator and controlled behavior mutations fail their intended assertions; restoring the candidate passes again. Any missing sample or detector yields NOT TESTED/FAIL, not PASS.
- Residual: This audit does not implement diagnostics, fix behavior, publish a build, or claim visual smoothness.

## Changed work

- Appended a Gate 1 strength audit, blockers, run order, assertion IDs, mutation plan, and regression-lock conditions to issue-7c963343e9bf.
- No source, spec, runtime behavior, or executable regression was changed.

## Validation and limits

- Reviewed the current issue/task record and searched existing animation specs, source diagnostics, scenarios, and regression records.
- No build or live gameplay test was run; Gate 1 remains blocked/not tested and Gate 2 remains unaccepted.
