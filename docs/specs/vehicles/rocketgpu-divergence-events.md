# RocketGPU divergence event contract

**Status:** ACTIVE — stable machine-readable contract for Chronos Physics Lab
and Atlas production integration.
**Owner:** Newton (numerical verification).
**Parent:** `docs/specs/gamemodes/rocket-league-mode.md` (`R-RL-LAB-05`,
`R-RL-LAB-06`, `R-RL-LAB-07`, `R-RL-LAB-20`).
**Issue:** `issue-4db74b9fc9cf`.

## Purpose

Verification and the in-game Physics Lab consume the same per-tick comparison
result. A divergence event identifies exactly one mismatched field at one
simulation tick, with lossless raw float bits. Events never trigger state
correction, snapping, or a second physics step; they are observational.

## Schema `mimita.rl.divergence.v1`

Each JSON object is one event. JSONL streams carry multiple events in
ascending `(tick, entity_index, field_index)` order.

| Field | Type | Meaning |
|---|---|---|
| `schema` | string | Always `mimita.rl.divergence.v1`. |
| `event` | string | `rl.physics.divergence`. |
| `status` | string | `first`, `additional`, or `summary`. |
| `simulation_instance` | string | Stable instance identifier (`isolated-worker` for verification runs, or the production instance id). |
| `recording` | object | `{name, sha256}` of the source recording; never a copied path inside distributable source. |
| `segment` | integer | Segment index in the recording metadata. |
| `tick` | integer | Segment-local tick (`0` is restored initial state, `1..N` are stepped ticks). |
| `entity` | object | `{name, index, kind}` where name is `car1..carN` or `ball`, index is body slot, kind is `car` or `ball`. |
| `field` | object | `{name, component, index}`; name is the canonical field (e.g. `vel_bt`, `pos_bt`, `basis_forward`), component is `x/y/z` or matrix component, index is the packed body-field index `0..17`. |
| `expected` | number or null | Truth value as float64 convenience copy (NaN serialized as null). |
| `actual` | number or null | Simulated value as float64 convenience copy. |
| `absolute_error` | number or null | `abs(actual - expected)` in the solver's native Bullet units. |
| `ulp_error` | integer or null | Ordered-int ULP distance between the two float32 bit patterns. |
| `expected_bits` | string | 8-digit hex raw float32 bits, authoritative. |
| `actual_bits` | string | 8-digit hex raw float32 bits, authoritative. |
| `expected_value_f32` | number or null | Lossless float32 value for consumers that prefer numeric equality. |
| `actual_value_f32` | number or null | Lossless float32 value. |
| `solver_revision` | string | RocketGPU upstream revision. |
| `arena_sha256` | string | Reference arena `.cmf` manifest hash. |
| `build_generation` | integer or null | Published build generation that produced the worker/solver. |
| `tolerances` | object | `{exact: 0.0, within_1ulp: true}`. |

`summary` events replace `entity`/`field`/values with:

| Field | Type | Meaning |
|---|---|---|
| `exact_field_checks` | integer | Number of exactly equal float fields. |
| `total_field_checks` | integer | Denominator. |
| `exact_body_ticks` | integer | Body-ticks whose 18 fields all match. |
| `total_body_ticks` | integer | Bodies × (ticks + 1). |
| `within_1ulp_checks` | integer | Checks within one ULP. |
| `first_divergence` | object or null | Copy of the first divergence event body. |
| `max_error` | object | `{pos, vel, angvel, rotation}` in Bullet units. |
| `exact_segment` | boolean | True only when every field at every tick matches. |

## Ordering and rate

- Events are emitted by tick, then body slot, then packed body-field index.
- The first mismatch of a segment has `status: "first"`; later mismatches
  have `status: "additional"`; one `status: "summary"` event closes a segment.
- Consumers may navigate to any divergence; they must not rely on wall-clock
  timing or on events being emitted only at render frames.
- Verification runs may write a JSONL stream with `--events <path>`.

## Decision log

**2026-12-14 — Publish one versioned divergence event schema.** Problem:
Chronos needs machine-readable recovery/divergence events, while Atlas needs a
single authoritative solver state; ad-hoc log lines would drift. Options
considered: (1) let the Lab parse human logs (rejected because raw bits and
ULP values would be lossy); (2) invent a second verification-only format
(rejected because it duplicates the comparison owner); (3) define
`mimita.rl.divergence.v1` emitted by the shared verifier with authoritative
raw bits (chosen because it is lossless, versioned and reusable). Falsifiable
check: `rocketgpu-fullstate-verify.py --events` emits the schema for a known
fault and the summary matches the JSON report; context
`issue-4db74b9fc9cf`.

## Non-goals

- No state write-back, trajectory snapping, or hidden field dropping.
- No independent physics calculation: the verifier compares emitted solver
  state against recorded truth only.
- Discrete full-state truth is not present for every tick in the v3
  recording; when unavailable the report records that explicitly instead of
  claiming discrete agreement.
