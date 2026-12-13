# Juggernaut arm proof contract

## Task

- Issue: issue-7c963343e9bf
- Focus: Convert the low-arm report into a measurable runtime proof plan.
- Date/time: 2026-12-13 (UTC)
- Status: Proof contract recorded; gameplay remains NOT TESTED.
- Build/run: none. No source or config changed.

## Evidence

- Existing owner rule: camera-dominant upper-body pose in docs/specs/animations/animations.md: 99% camera-facing blend; residual <= 1% of pre-blend error + 0.25 degrees; joint-pivot translation <= 0.001 m.
- Existing runtime diagnostics do not report all arm-aim gates and are gated to a diagnostic actor at 1 Hz. Oscillation/snap detectors named by the animation spec are not implemented.
- evidence-watch list returned no live MiMITA process. Earlier source trace found only a Juggernaut server waiting for a client, with no player animation sample; published artifact was stale with a batch pending.
- Evaluator contract checks: python -m unittest devscripts.quality.test_dev_loop_scenario_contract -v — 20 tests passed, including ordered/reordered events, ID/causal matching, setup exclusion, and tolerance boundaries. These are evaluator tests, not gameplay proof.

## Decision record

- Problem: The Juggernaut report needs evidence that separates skipped arm aim, arm pose error, and held-weapon barrel misalignment.
- Options considered: increase a global aim weight or add an upward pitch offset; rejected because source already applies a 0.99 camera-facing correction and no live sample identifies that as the failing stage. Record a runtime proof contract on the existing issue; chosen because the current animation rule and scenario runner already own the needed behavior and assertions.
- Falsifiable check: a pinned visible Juggernaut walking-and-aiming run must report each aim gate, camera-to-arm residual, pivot delta, final barrel direction, and linked authoritative shot outcome; assertions must fail under missing/reordered/mismatched evidence and a controlled disabled-aim mutation.
- Decision scope: proof design only; no tuning or behavior change.

## Changed work

- Appended the proposed gates, predicates, mutation controls, performance baseline handling, known gaps, and next implementation step to issue-7c963343e9bf through the coordination issue discussion.
- No C++/Lua/JSON/config/spec behavior edits. No build or runtime behavior claim.

## Validation and limits

- Scenario evaluator focused tests: 20 passed.
- Changelog validator: run before completion.
- Human visual acceptance, runtime proof, 240 FPS/60 Hz candidate measurements, and the controlled game-level mutation remain NOT TESTED.
