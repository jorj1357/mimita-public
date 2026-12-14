# RocketGPU vertical jitter investigation: reference vs native solver

# Task

- Task ID: work-3e1abc3567b7
- Owner: Newton
- Summary: Produced per-tick numerical traces comparing recorded reference and native RocketGPU position.z, vertical velocity, geometric suspension compression and wheel-contact states. The vertical oscillation exists in the recorded reference itself, and native RocketGPU reproduces it bit-for-bit; no solver constant tuning is justified.
- Status: Investigation complete; numerical trace and conclusion handed to Atlas; verified solver baseline unchanged.
- Date, time, timezone: 2026-12-14T18:05:00-05:00
- Branch: codex/creative-studio

# Requested behavior

Investigate the reported vertical jitter independently: compare recorded reference z per tick, native RocketGPU z per tick, vertical velocity, suspension compression and wheel contact states; determine whether the oscillation exists in the reference recording or native solver output; provide Atlas the numerical trace and conclusion; do not tune physics constants unless a solver discrepancy is demonstrated; keep the verified solver baseline unchanged otherwise.

# Decision record

- Problem and observed evidence: A human reported visible vertical jitter in the rendered Rocket League simulation. Two controlled recorded windows show the reference recording itself oscillating vertically every few ticks while all four wheels remain in contact: `u11_2v5_mix` segment 12 car index 4 (frames 9518–9558) and `d01_1v1_rain_mirror` segment 300 car 1 (frames 39330–39360). Native RocketGPU output is bit-identical to reference over both windows.
- Options considered:
  1. Tune suspension/damping constants to damp the oscillation - rejected because reference-recorded oscillation is present and native RocketGPU matches it bit-for-bit; tuning would break verified agreement.
  2. Treat the visible render jitter as proven solver output - rejected because solver trace matches reference exactly and reference amplitude is sub-millimetre; presentation/runtime scale or interpolation remains a separate hypothesis.
  3. Publish the per-tick trace, classify the oscillation as reference-derived, and hand downstream investigation to Atlas without changing the baseline - chosen because it is reproducible and preserves verified evidence.
- Why this option: It separates native solver behavior from presentation/runtime behavior with exact numerical evidence and avoids ungrounded physics changes.
- Falsifiable check: Trace JSON/CSV show bit-equal z and vz at every compared tick, identical per-wheel compression ranges and all-wheel contact true for both reference and native; full `u11` segment 12 is 17280/17280 exact and `d01` segment 300 is 6480/6480 exact.
- Rollback: Revert optional diagnostic output in the worker and delete the probe/changelog/report files; physics solver remains unchanged.

# Exact implementation changes

## `devscripts/rocketgpu_fullstate_worker.cpp`

- Added env-gated `ROCKETGPU_WORKER_DIAGNOSTICS=1` output appending per-row, per-car 4 wheel-contact bytes plus `on_ground` byte after the existing body fields. Normal output bytes are unchanged when the env var is unset.
- Added `kickoff_settled` mutator allow-list mapping for controls-only recordings.

## `devscripts/rocketgpu-jitter-probe.py`

- Builds native worker payloads for normal and controls-only segments, parses diagnostics, reorders controls-only truth by `perm`, computes geometric suspension compression from body pose/config/floor formula, and writes JSON/CSV traces.

## Traces saved

- `.dev/rl-physics-gate1/jitter-u11-s12-car5.json` / `.csv`
- `.dev/rl-physics-gate1/jitter-d01-s300-car2.json` / `.csv`

# Numerical trace results

## `u11_2v5_mix` segment 12, car index 4, ticks 60–100 (41 ticks; frames 9518–9558)

- Recording SHA-256 `ed82e497...`; worker SHA-256 directory `29e40d6f...`; solver revision `506bb8ab...`.
- `z` bit-equal every compared tick: **true** (reference and native range `0.3381007–0.3395050 BT`).
- `vz` bit-equal every compared tick: **true**; min `-0.03280 BT/s`, max `+0.01647 BT/s`; **11 sign flips** in 41 ticks.
- z peak-to-peak: **0.702 mm** (range 169.050–169.753 mm relative to floor).
- Wheel contacts: reference v5 API all 4 wheels true every tick; native diagnostics all 4 wheels true every tick; `on_ground` true every tick.
- Suspension compression (geometric, 4 wheels):
  - wheel 0: 16.983–19.584 mm (p2p 2.601 mm)
  - wheel 1: 9.336–11.684 mm (p2p 2.348 mm)
  - wheel 2: 27.307–29.615 mm (p2p 2.308 mm)
  - wheel 3: 19.490–20.792 mm (p2p 1.302 mm)
  - native vs reference max compression difference: **0.0 mm** for every tick/wheel.
- Full segment body comparison: **17280 / 17280 exact body fields**.

## `d01_1v1_rain_mirror` segment 300, car index 1, ticks 80–110 (31 ticks; frames 39330–39360)

- `z` and `vz` bit-equal every compared tick: **true**; z range `0.3385015–0.3391154 BT`.
- z peak-to-peak: **0.307 mm**; **13 vz sign flips** in 31 ticks; vz range `-0.03049..+0.01554 BT/s`.
- Native wheel contacts all 4 true every tick; native `on_ground` true every tick; v3 recording has no per-tick reference wheel array (noted, not fabricated).
- Suspension compression per wheel p2p: 0.662, 0.698, 0.996, 0.565 mm; native vs reference max difference **0.0 mm**.
- Full segment verified exact: **6480 / 6480 body fields**.

# Conclusion for Atlas

1. The **vertical oscillation exists in the recorded reference**, not uniquely in native RocketGPU: it is a small high-frequency suspension/chassis oscillation while all four wheels remain in contact and the car is grounded.
2. **Native RocketGPU reproduces the reference bit-for-bit** on both windows and on the full segments; there is no evidence of a native solver discrepancy, so physics constants must not be tuned.
3. The visible render jitter must be downstream of this verified solver state (presentation/interpolation/camera/transform/unit conversion or duplicate pose path). Separate production run `20261214_224106` evidence for Atlas: RocketGPU selected at 120 Hz; `vehicle.physics.backend.checkpoint_probe` reports `initial_z_m=0.2`, `settle_z_m=8.5016` while a resting RocketGPU car center is ~0.17 m; client `vehicle.render.local` z is ~8.4–9.0; `vehicle.wheel.visual` reports `suspension_length_m == rest_length_m` (not native wheel compression) and `vehicle.pose.server_error` ~3.29 m. Those are presentation/production integration traces, not evidence for changing the solver baseline.

# Changed files and reverse steps

| File | Before | After | Why | Reverse |
|---|---|---|---|---|
| `devscripts/rocketgpu_fullstate_worker.cpp` | body output only; no `kickoff_settled` | env-gated wheel/contact diagnostics; event/input semantics unchanged | per-tick wheel contact trace | revert |
| `devscripts/rocketgpu-jitter-probe.py` | absent | trace probe producing JSON/CSV | reproducible numerical evidence | delete |
| `docs/specs/vehicles/rocketgpu-verification-semantics.md` | residual classification without vertical finding | records reference-derived oscillation and trace paths | durable finding | revert |
| `docs/changelog/2026-12-14/20261214_1805-rocketgpu-vertical-jitter-investigation.md` | absent | investigation record | durable conclusion | delete |

# Validation

- Normal baseline rechecked after worker diagnostics change: `d01` segment 7 exact 6480/6480, segment 49 exact 6480/6480, tick-0 restoration exact; no solver/physics changes.
- Probe outputs validated: JSON and CSV trace files include z/vz bit equality, wheel contact states, compression ranges and max diff.

# Human acceptance

- Not performed.
