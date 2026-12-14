# Native physics experiment: measured summary

Generation 1218, game DLL sha256 `f666c4bb7f65d5808c2d47d5f4e9afda963e22529b3f6802d6c6a32e866fd1e8`.
Every row below is produced by `devscripts/physics-experiment-report.py`
from the run journals named in the per-run `*.json` reports.

## 1. Treatment oracle on live per-tick samples (trace on)

| config | route | rows | flat-ground C rows | failures | max clip err | max relVel err | max curve-input err | max impulse err |
|---|---|---|---|---|---|---|---|---|
| baseline | rocket_landing_rear_wheels_v1 | 2172 | 354 | 0 | 0.000000 | 0.000001 | 0.000000 | 0.000001 |
| baseline | rocket_powerslide_180_v1 | 22521 | 324 | 0 | 0.000000 | 0.000000 | 0.000000 | 0.000006 |
| A | rocket_landing_rear_wheels_v1 | 27553 | 398 | 0 | 0.000000 | 0.000000 | 0.000000 | 0.000004 |
| A | rocket_powerslide_180_v1 | 14235 | 298 | 0 | 0.000000 | 0.000001 | 0.000000 | 0.000006 |
| B | rocket_landing_rear_wheels_v1 | 14895 | 588 | 0 | 0.000000 | 0.000000 | 0.000000 | 0.000003 |
| B | rocket_powerslide_180_v1 | 37757 | 432 | 0 | 0.000000 | 0.000001 | 0.000000 | 0.000015 |
| C | rocket_landing_rear_wheels_v1 | 10821 | 266 | 0 | 0.000000 | 0.000000 | 0.000000 | 0.000002 |
| C | rocket_powerslide_180_v1 | 8952 | 1092 | 0 | 0.000000 | 0.000001 | 0.000000 | 0.000002 |
| ABC | rocket_landing_rear_wheels_v1 | 4032 | 738 | 0 | 0.000000 | 0.000000 | 0.000000 | 0.000000 |
| ABC | rocket_powerslide_180_v1 | 24108 | 3270 | 0 | 0.000000 | 0.000000 | 0.000000 | 0.000002 |

Totals: **167046** sampled rows, **7760** flat-ground contact-lever reference rows, **0** oracle failures.

## 2. Treatment magnitude on real states (within-row counterfactual)

Computed from the same logged geometry/velocities with the other branch recomputed, so it measures the treatment even when the selector is off.

Note: each counterfactual column is computed inside one run from that run's own logged states. A B-on run therefore shows a near-zero B delta by construction, and cross-run differences in the A/B columns reflect how much wall, ceiling and rotating contact that run happened to contain, not a comparison between configurations. The C ratio is the most stable column because every flat-ground contact row contributes.

| run | low-dot rows | max \|ΔrelVel\| m/s | mean \|Δdamping impulse\| N·s | max \|Δside\| m/s | mean \|Δcurve input\| | C eff-mass ratio (mean) | C max ratio |
|---|---|---|---|---|---|---|---|
| baseline_rocket_landing_rear_wheels_v1_trace | 39 | 10.859 | 3.553 | 0.111 | 0.018 | 1.317 | 1.707 |
| baseline_rocket_powerslide_180_v1_trace | 0 | 0.000 | 0.000 | 0.125 | 0.017 | 1.315 | 1.707 |
| A_rocket_landing_rear_wheels_v1_trace | 0 | 0.000 | 0.000 | 0.071 | 0.015 | 1.311 | 1.707 |
| A_rocket_powerslide_180_v1_trace | 2 | 0.347 | 2.581 | 0.171 | 0.011 | 1.300 | 1.707 |
| B_rocket_landing_rear_wheels_v1_trace | 0 | 0.000 | 0.000 | 0.095 | 0.015 | 1.296 | 1.707 |
| B_rocket_powerslide_180_v1_trace | 0 | 0.000 | 0.000 | 0.051 | 0.008 | 1.306 | 1.707 |
| C_rocket_landing_rear_wheels_v1_trace | 0 | 0.000 | 0.000 | 0.010 | 0.001 | 1.328 | 1.707 |
| C_rocket_powerslide_180_v1_trace | 3 | 7.391 | 83.556 | 0.081 | 0.013 | 1.302 | 1.707 |
| ABC_rocket_landing_rear_wheels_v1_trace | 0 | 0.000 | 0.000 | 0.000 | 0.000 | 1.293 | 1.707 |
| ABC_rocket_powerslide_180_v1_trace | 0 | 0.000 | 0.000 | 0.002 | 0.000 | 1.283 | 1.707 |

## 3. Behaviour routes (trace off, comparable to the gold suite)

| config | rear landing | front landing | powered 180 | normal-steer 180 | wall climb |
|---|---|---|---|---|---|
| baseline | PASS | PASS | PASS | PASS | PASS |
| A | PASS | PASS | PASS | PASS | PASS |
| B | PASS | PASS | PASS | PASS | PASS |
| C | PASS | PASS | PASS | PASS | PASS |
| AB | PASS | PASS | PASS | PASS | FAIL |
| AC | PASS | PASS | PASS | PASS | FAIL |
| BC | PASS | PASS | PASS | PASS | PASS |
| ABC | PASS | PASS | PASS | PASS | PASS |

FAIL rows: AB/rocket_wall_climb_speed_v1, AC/rocket_wall_climb_speed_v1. INCONCLUSIVE rows (command-delivery timeout, never a pass): none.

## 4. Route metrics (per behaviour run)

### rocket_landing_rear_wheels_v1

| config | landings | last first_contact | last wheel_mask | last tilt deg | max penetration m | edge rows | run |
|---|---|---|---|---|---|---|---|
| baseline | 4 | wheels | 12 | 17.929 | 0.000 | 2 | 20261213_233840 |
| A | 4 | wheels | 12 | 18.260 | 0.000 | 2 | 20261213_232701 |
| B | 4 | wheels | 12 | 18.493 | 0.000 | 2 | 20261213_231834 |
| C | 4 | chassis | 3 | 32.866 | 0.000 | 2 | 20261213_232134 |
| AB | 4 | wheels | 12 | 18.628 | 0.000 | 2 | 20261213_233024 |
| AC | 4 | wheels | 12 | 19.177 | 0.000 | 2 | 20261213_233212 |
| BC | 4 | wheels | 12 | 18.172 | 0.000 | 2 | 20261213_233353 |
| ABC | 4 | wheels | 12 | 18.683 | 0.000 | 2 | 20261213_233544 |

### rocket_landing_front_wheels_v1

| config | landings | last first_contact | last wheel_mask | last tilt deg | max penetration m | edge rows | run |
|---|---|---|---|---|---|---|---|
| baseline | 4 | wheels | 3 | 17.693 | 0.000 | 2 | 20261213_233857 |
| A | 4 | wheels | 3 | 19.117 | 0.000 | 2 | 20261213_231459 |
| B | 4 | wheels | 3 | 17.721 | 0.000 | 2 | 20261213_231902 |
| C | 8 | wheels | 15 | 2.178 | 0.000 | 4 | 20261213_232148 |
| AB | 4 | wheels | 3 | 18.317 | 0.000 | 2 | 20261213_233039 |
| AC | 4 | wheels | 3 | 18.389 | 0.000 | 2 | 20261213_233227 |
| BC | 4 | wheels | 3 | 18.025 | 0.000 | 2 | 20261213_233409 |
| ABC | 4 | wheels | 3 | 18.446 | 0.000 | 2 | 20261213_233600 |

### rocket_powerslide_180_v1

| config | samples | yaw max rad/s | yaw mean rad/s | lateral max m/s | speed mean m/s | max handbrake | run |
|---|---|---|---|---|---|---|---|
| baseline | 132 | 2.190 | -1.838 | 4.370 | 6.634 | 1.000 | 20261213_233914 |
| A | 135 | 1.926 | -1.421 | 3.536 | 5.871 | 1.000 | 20261213_232901 |
| B | 128 | 1.926 | -1.401 | 3.535 | 5.872 | 1.000 | 20261213_232925 |
| C | 134 | 1.903 | -1.347 | 4.506 | 6.003 | 1.000 | 20261213_232950 |
| AB | 134 | 1.927 | -1.415 | 3.535 | 5.857 | 1.000 | 20261213_233056 |
| AC | 144 | 2.135 | -1.381 | 5.209 | 6.716 | 1.000 | 20261213_233240 |
| BC | 139 | 2.117 | -1.357 | 5.139 | 6.679 | 1.000 | 20261213_233423 |
| ABC | 143 | 2.125 | -1.374 | 5.190 | 6.672 | 1.000 | 20261213_233617 |

### rocket_powerslide_180_normal_v1

| config | samples | yaw max rad/s | yaw mean rad/s | lateral max m/s | speed mean m/s | max handbrake | run |
|---|---|---|---|---|---|---|---|
| baseline | 0 | - | - | - | - | - | 20261213_233948 |
| A | 0 | - | - | - | - | - | 20261213_235208 |
| B | 20 | 2.181 | -0.968 | 2.007 | 3.125 | 1.000 | 20261213_231945 |
| C | 60 | 1.831 | 1.229 | 4.846 | 8.816 | 1.000 | 20261213_232224 |
| AB | 0 | - | - | - | - | - | 20261213_233122 |
| AC | 0 | - | - | - | - | - | 20261213_233303 |
| BC | 0 | - | - | - | - | - | 20261213_233450 |
| ABC | 0 | - | - | - | - | - | 20261213_233644 |

### rocket_wall_climb_speed_v1

| config | wall samples | wall grounded | stick rows | stick without contact | bounce | run |
|---|---|---|---|---|---|---|
| baseline | 27 | 15 | 12 | 0 | 0 | 20261213_235021 |
| A | 27 | 15 | 12 | 0 | 0 | 20261213_235300 |
| B | 103 | 42 | 27 | 0 | 1 | 20261213_232009 |
| C | 83 | 24 | 19 | 0 | 0 | 20261213_232247 |
| AB | 47 | 5 | 4 | 0 | 0 | 20261213_235330 |
| AC | 46 | 5 | 4 | 0 | 0 | 20261213_235356 |
| BC | 32 | 15 | 11 | 0 | 0 | 20261213_233517 |
| ABC | 31 | 16 | 11 | 0 | 0 | 20261213_235426 |

