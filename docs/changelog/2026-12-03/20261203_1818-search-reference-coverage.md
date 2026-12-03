# Search and reference coverage guard

**Date:** 2026-12-03
**Agent:** `rl-search-coverage`
**Issues:** `issue-4b39c4193cd7`, `issue-e5a086b0a441`
**Regressions:** `docs/regressions/vehicles/vehicle-trigger-calibration-REG-2026-12-03.md`

## Why

An agent searched for the R3 look-behind control with
`Select-String -Path src` without `-Recurse`, got no output, and reported the
feature as missing. The implementation already existed in
`src/engine/engine-tick-camera.cpp` (`pad.lookBehind()` and `pad.swivelX/Y`).
The same session also found that the DS4 trigger conversion reports 0.0 while
R2/L2 raw axes reach 1.0.

## What changed

- Added `docs/specs/dev-loop/search-and-reference-coverage.md`: search record,
  negative-claim proof, generic reference-domain contract, statuses, known
  gaps, acceptance, and domain extension rules.
- Added `AGENTS.md` gate 0f: recursive search only, positive control, enumerate
  all input consumers, and run the coverage check.
- Added `config/coverage/reference-domains.json` with the `vehicle-controls`
  domain and the `passBall` known gap.
- Added `devscripts/check-reference-coverage.py` (generic engine) and
  `devscripts/check-control-coverage.py` (vehicle-controls wrapper).
- Added `devscripts/quality/test_reference_coverage.py` (consumed, missing, and
  known-gap cases).
- Added GLFW-standard versus raw-DS4 trigger conventions, control ownership,
  and focus/capture rules to `docs/specs/gamemodes/vehicle-arena.md`
  §11.2-11.4.
- Added the trigger calibration regression record and the vehicles regression
  index; linked vehicles from `docs/regressions/README.md`.
- Added the named-contract ownership rule to
  `docs/architecture/code-ownership/code-ownership.md`.
- Added the router row for search/reference coverage.
- Added `docs/handoffs/2026-12-03-rl-controls-freeze-handoff.md` for the
  controls implementation agent.

## Evidence

`python devscripts/check-control-coverage.py`:

```text
Reference coverage: 28 items, 27 consumed, 1 known gap, 0 missing, 0 no proof
known-gap  passBall  Freeplay D-pad left predictive pass is specified but has
                     no binding or consumer yet.
consumed   lookBehind src/engine/engine-tick-camera.cpp, src/input/gamepad-input.cpp
```

`python -m unittest devscripts.quality.test_reference_coverage -v`:
3 tests passed.

The trigger regression evidence remains run `20261203_173022`: raw axis 5
reaches 1.0 while normalized throttle stays 0.0; sticks and buttons work; R3
look-behind works. Run `20261203_170530_01` logs the inverse 0.578/0.578 phantom
pair on the old runtime build.

## Build/runtime

No DLL or EXE build. This is documentation and Python tooling only. The
vehicle-controls fix still needs one approved game-DLL build and a visible
freeplay control sweep.

## Next

1. Controls agent: fix trigger conversion, backend stickiness, source merge,
   focus policy, and D-pad pass; build and run the sweep.
2. `rl-input-physics`: physics only after controls are frozen - landing/edge
   rest, wheel bounce, sticky force, dodge-cancel momentum, ball reset, and
   effects.
