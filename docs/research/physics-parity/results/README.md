# Native vehicle physics experiment results

Durable evidence for the three profile-selectable treatments from
`docs/research/physics-parity/native-physics-experiment-handoff.md`, parent
issue `issue-9fcd3d35c0bc`. Journals are pruned, so the JSON/Markdown reports
here are the record.

## Surface under test

| Selector (vehicle profile) | Operation |
|---|---|
| `alignSuspensionRelativeVelocityThreshold` | `relVel = 0` when `dot(contactNormal, carUp) <= 0.1` (`vehicle-system.cpp` suspension solve) |
| `sampleFrictionCurveAtWheelHardpoint` | friction curve input from the wheel-hardpoint point velocity |
| `calculateFrictionEffectiveMassAtContact` | bilateral denominator from the contact lever, impulse still applied at the projected COM-height point |

All three default to `false` in `config/vehicle-profiles/rl_soccar.json` and
`rl_soccar_freeplay.json`; with all three false the physics path is the
baseline. The normative contract is `docs/specs/vehicles/rl-freeplay-1to1.md`
§8a.

## How a trial is produced

```powershell
# one configuration at a time; behaviour routes with the trace off, oracle
# routes with the trace on
python devscripts/physics-experiment-trial.py `
  --configs baseline,A,B,C,AB,AC,BC,ABC `
  --oracle-configs baseline,A,B,C,ABC `
  --manifest docs/research/physics-parity/results/_trial-phase1.json

# validate one run's per-tick samples against the treatment oracle
python devscripts/physics-experiment-report.py --run <run_id> --config A

# table across every stored report
python devscripts/physics-experiment-report.py --matrix docs/research/physics-parity/results

# oracle + the 15 named fault mutations
python devscripts/physics-experiment-report.py --self-test
```

The trial driver writes only the profile JSON (the hot-reloaded experiment
surface) and the `vehicle_physics` trace level. It restores baseline selectors
and trace `important` on exit. No compiler is involved.

## Files

| File | Meaning |
|---|---|
| `<config>.json` / `<config>.md` | one report per run: oracle result, row counts, max errors, landing/stick/wall/powerslide evidence |
| `<config>_<route>.json` | report for a specific route in a matrix run |
| `_matrix.md` | comparison table built from every report in this directory |
| `_trial-*.json` | trial manifest: generation identity, selectors, run ids and per-run scenario verdicts |

## Evidence rules

- Accuracy evidence needs the trace on (`vehicle.physics.*` is gated by
  `categories.vehicle_physics.level`), so those runs are never used for
  scenario verdicts: the extra journal volume changes frame pacing.
- Behaviour evidence uses the trace-off runs, which are the same routes with
  the same selectors and are comparable to the gold suite.
- A trial is invalid when the server and client `vehicle.physics.experiment.config`
  rows disagree on `profile_revision` or on any selector. The revision is a
  content hash of the profile file, so it is identical across processes only
  when they loaded the same bytes.
- The friction effective-mass oracle rebuilds the denominator from the logged
  contact lever, axle and the documented Octane inertia on flat, level contact
  rows (`denom > 0.99`). That is what makes the lever-choice and inertia-frame
  faults fail on live rows.
