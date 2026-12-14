# RocketGPU full-state recording semantics

**Status:** ACTIVE — verified against the upstream full-state suite README and
`score.py`/`score_batch.py` scoring behavior.
**Owner:** Newton (numerical verification).
**Parent:** `docs/specs/gamemodes/rocket-league-mode.md` (`R-RL-VER-*`).
**Issue:** `issue-4db74b9fc9cf`.
**Divergence events:** `docs/specs/vehicles/rocketgpu-divergence-events.md`.

## Purpose

Record the exact recording/playback semantics the isolated RocketGPU worker
must implement so verification compares the production solver against the
suite without hidden field omissions or snapshot-dependent scoring. This is a
contract description, not copied suite data; recordings stay external under
`.dev/references`.

## Rules

### R-RL-SEM-RESTORE-01 — restore order

For each segment: create a fresh 120 Hz SOCCAR arena, add cars in recording
order, apply recording calls in order (`set_car_visit_order`,
`set_boost_pad_states`, spawn overrides), apply the full
`MutatorConfig` including `frame_start_dt` and `boost_pad_frame_frac`, then
call `SetFullState` with every `s.*` field. A missing/unknown field is a loud
error, never silently dropped.

### R-RL-SEM-INPUT-01 — controls and driving

Every tick sets the recorded controls verbatim for every car. `drv` is not a
control-zeroing mask: when the segment is not `timer_hold`, `drv=0` sets the
car's `car_states.driving_disabled` to 1 (and 0 when `drv=1`), and sets
`ball_states.constrained_2d` to 1 only when every car has `drv=0`. When
`timer_hold` is set, the driving fields restored by the full state are kept.

### R-RL-SEM-FRAME-01 — frame fraction and countdown time

Before each step, set `mutator.boost_pad_frame_frac` from the recorded `frac`
(skip when NaN, keeping the previous value) and set `frame_start_dt` from
`start_dt` for ticks after the segment's first tick; the first tick uses
`-1.0`.

### R-RL-SEM-CREDIT-01 — boost credits

After the step, apply the frame's `(credit_slot, credit_gain)` pickups to
`car_states.boost` in the full-state bytes: live cars are the non-demoed
slots, credit slots index live cars when some slots are demoed, small pads
add `12 * round(gain / 0.12)` capped at 100, and values that are not
1–4 small-pad multiples fill to 100.

### R-RL-SEM-HELD-01 — held and spawn scoring

Every recorded tick is simulated; the worker never skips a step for `held`.
`held` means all cars are held/not scored, and a `spawn` segment's first
tick is also not scored. Those ticks are excluded from accuracy denominators
and counted separately as skipped held/spawn ticks. Tick-0 full-state
restoration is verified separately against the recording's `s.*` fields.

### R-RL-SEM-CALLS-01 — calls and mutator

The worker applies all known calls and rejects unknown calls. `mutator` is
applied field by field with an explicit allow-list; unknown fields are
errors. The last boost-pad state call wins exactly as in the recording's call
order.

## Residual classification (observed, not assumed)

- **State initialization:** tick-0 restoration matches every supplied
  `s.*` field on the d01 suite candidates; it is verified separately from
  scored-tick exactness.
- **Input interpretation:** matching official `drv`/`timer_hold`/
  `frac`/`start_dt`/credit semantics changed previously failing grounded
  segments to bit-exact, including a credit-bearing grounded segment that
  became exact only after credits were looked up by recording row index.
- **Geometry vs solver arithmetic:** airborne segments and plane-only
  grounded driving are bit-exact. Residual first divergences appear at
  curved/goal-mesh contacts; a planes-only ablation moved the first divergent
  field/error but kept the same tick and a continuous run from an earlier
  segment reached the same tick. This supports a derived-mesh contact
  difference, not an input or tick-index error. It does not prove official
  mesh equivalence; no constants were tuned.
- **Vertical oscillation is reference-derived:** in grounded windows where
  all four wheels remain in contact, recorded reference `z` and vertical
  velocity oscillate every few ticks (e.g. `u11_2v5_mix` s12 car index 4,
  frames 9518–9558: 0.702 mm z peak-to-peak, 11 vz sign flips/41 ticks; and
  `d01` s300 car index 1: 0.307 mm, 13 flips/31 ticks). Native RocketGPU
  output is bit-identical for `z`, `vz`, geometric suspension compression and
  wheel contacts on those ticks (compression max diff 0.0 mm; all four wheel
  contacts true). Visible render jitter is therefore downstream
  presentation/runtime behavior, not a solver-discrepancy requiring constant
  tuning. Trace: `.dev/rl-physics-gate1/jitter-u11-s12-car5.json` and
  `jitter-d01-s300-car2.json`.

## Decision log

**2026-12-14 — Adopt upstream full-state scorer semantics in the isolated
worker.** Problem/evidence: the earlier worker ignored `drv`, mutator, calls,
`frac`/`start_dt`, credits and scored held/spawn ticks, while the upstream
scull-state suite defines exact restore/input/frame/credit/scoring rules and
reports exact CPU agreement on official meshes. Options considered: (1) infer
semantics from local diff patterns (rejected because it risks silent field and
input omissions); (2) keep held-skip/stale-control shortcuts (rejected because
it inflated held-segment agreement and contradicted the suite scorer); (3)
implement the documented upstream semantics and report residuals honestly
(chosen because it makes agreement reproducible and isolates the remaining
geometry delta). Falsifiable check: exact scored segments after the change and
documented residual first divergence; context `issue-4db74b9fc9cf`.

## Evidence requirements

Each verification report records: scored tick count, skipped held/spawn tick
counts, tick-0 restoration result, exact fields, exact body-ticks, exact
segments, within-1-ULP, absolute-error tiers, mean/p50/p95/p99/max errors,
first divergence with raw bits, solver revision, reference arena hash and
build generation.
