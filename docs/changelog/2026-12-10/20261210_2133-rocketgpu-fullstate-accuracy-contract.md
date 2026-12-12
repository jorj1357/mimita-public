# RocketGPU full-state replay accuracy contract

- Task: `RocketGPU replay reference and accuracy target`
- Agent: `rocketgpu-reference-audit`
- Session ID: session-fff0603066c5
- Issue: `issue-e5a086b0a441`
- User context: `ctx-8550d983173d`
- Status: Specification and issue updated; external dataset comparison remains unrun.

## Summary

Reviewed the RocketGPU Full-State Suite and catSim's published benchmark, then
recorded a two-score comparison contract in
`docs/specs/vehicles/rocketsim-parity.md` §2d. The contract separates exact
same-build MiMITA replay repeatability from full-state Rocket League reference
fidelity. It records the creator's target of 99.99999% of scored body-ticks
within per-field 0.001 SI limits and separately requires the exact body-tick
rate, discrete outcomes, critical failures, raw counts, and held-out scenarios.

The upstream suite describes full-state starts with bodies, broadphase,
contact manifolds and timers, and hash-checked recordings. Its v3 report covers
13,930,650 body-ticks; the catSim benchmark reports 100% exact body-ticks on
suite v2 (26,378 segments / 14.7 million body-ticks) but materially lower scores
from public state. These are upstream-published claims, not results reproduced
in MiMITA. References:

- [RocketGPU Full-State Suite](https://github.com/thecosmicskye/RocketGPU-fullstate-suite)
- [catSim benchmark results and method](https://github.com/adventure-gpt/catsim-public/blob/main/docs/BENCHMARKS.md)
- [catSim accuracy notes](https://github.com/adventure-gpt/catsim-public/blob/main/docs/ACCURACY.md)

MiMITA already has `rocket_landing_rear_wheels_v1` and `rl_gold_baseline_v1`.
The landing scenario proves event presence and legal rest, but a reference-matched
input/start-state capture and continuous settle metrics are not yet established.
`evidence-watch list --json` found no running MiMITA process, so no live run was
claimed. No dataset was downloaded, no external scorer was run, and no C++,
build, or runtime change was made. The suite archives total about 1.76 GB and
are AGPL-3.0; catSim is MIT. License and hash checks are required before using
or redistributing suite contents.

## Decision record

- **Problem and evidence:** MiMITA needs a replay comparison that can be reused
  without displacing its shared physics system. The RocketGPU suite provides
  per-tick reference state and full-state starts. catSim's published benchmark
  demonstrates exact body-tick agreement from a full-state adapter, while its
  public-state result is lower. This shows that exact agreement is technically
  possible and that hidden-state completeness must be reported separately.
- **Options considered:**
  1. Make bitwise equality the only cross-engine acceptance measure. Rejected
     because the creator selected a 99.99999% tolerance goal, and a single
     aggregate exact bit score does not express which fields or scenarios
     diverge.
  2. Use tolerance only and discard exact-match reporting. Rejected because
     same-build determinism should be exact, and full-state references have
     demonstrated exact body-tick replay.
  3. Keep separate exact-repeatability and full-state-reference scores, while
     accepting a five-nines within-tolerance reference target. Chosen because
     it preserves a general MiMITA physics owner and makes both exactness and
     controlled deviations visible.
- **Chosen interpretation:** same-build MiMITA replay targets 100% identical
  canonical physics state on the same supported machine/toolchain. Cross-engine
  body-state comparison targets at least 99.99999% of body-ticks within
  position ≤0.001 m, velocity ≤0.001 m/s, angular velocity ≤0.001 rad/s, and
  orientation geodesic error ≤0.001 rad. Discrete state transitions must match
  exactly; critical failures fail their scenario regardless of aggregate rate.
  Report the exact body-tick rate separately. This is the documented
  interpretation of the creator's `0.001` request.
- **Falsifiable check:** on at least 10,000,000 held-out scored body-ticks with
  pinned data/code/mesh hashes, the mapped continuous-field in-tolerance rate
  must be ≥99.99999%, every discrete outcome must match, and no critical error
  may occur. For a repeat run of identical MiMITA binary/config/assets/seed/
  initial state/inputs, every canonical physics state hash must match; otherwise
  report the first differing tick and field.
- **Next experiment:** compare the existing rear-wheel-first scenario against
  a reference-matched full-state/input route if one exists; otherwise use a
  controlled recreated start in catSim/RocketSim and MiMITA. Record first
  contact wheel mask/tick, impact velocity, support state, settle tick, rebound
  apex, pose and linear/angular velocity. A missing upstream counterpart is
  `NOT_COVERED`, not a pass.

## Validation and limits

- `python devscripts/spec-lint.py --changed`: 0 errors; existing warnings and
  pending items remain (7 warnings, 31 pending across changed specifications).
- No code tests, build, external dataset run, or runtime scenario was executed.
- A current dev-loop batch already contained shared game-source changes; this
  documentation-only update did not join or alter that build train.
