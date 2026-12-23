# Fractional console sensitivity

- Session ID: console-sensitivity
- Status: published and console commands exercised. Mouse feel remains for human review.

## Changed files

| Path | Change |
|---|---|
| `src/camera/camera-commands.cpp` | Lines 27–52, new command and assignments described below |
| `src/config/player-settings.cpp` | Lines 4, 77–78, preserve multiplier |
| `docs/specs/input/input-router.md` | Lines 117–135, new contract and decision |

## Changes

- `src/camera/camera-commands.cpp:27-52` — no prior command. Added `"sensitivity", "Set mouse look sensitivity multiplier", "sensitivity [number]"` and assignments `GetPlayerSettings().sensitivity = value;` and `CAMERA_SENS = value;`.
- `src/config/player-settings.cpp:4,77-78` — added `#include <cmath>`. Replaced `gSettings.sensitivity = std::clamp(gSettings.sensitivity, 0.01f, 2.0f);` with `if (!std::isfinite(gSettings.sensitivity) || gSettings.sensitivity < 0.0f)` and `gSettings.sensitivity = 0.15f;` as fallback.
- `docs/specs/input/input-router.md:117-135` — added the R-MOUSE-SENS-01 decision and multiplier contract.

# Decision record

- Problem and evidence — the console had no sensitivity registration and the settings loader capped values at 2.
- A separate multiplier was rejected because introducing another sensitivity owner would duplicate state.
- Chosen — set the existing camera and player setting directly.
- Why this option: mouse input already multiplies deltas by CAMERA_SENS.
- Falsifiable check: set 0.01, 1 and 10, compare mouse deltas and reload the saved setting.
- Design decision: [input router](../../specs/input/input-router.md), R-MOUSE-SENS-01.

## Evidence

Build request build-request-7272e69807a1 published generation 1487, SHA-256
378f56a2854ddf7aa8e40c1ae25610b0c5248ce8044ce913adc6173782f55c87.
Postmortem .dev/build-timings/game-dll-20261222T062818560257Z-8b6381.json
reports 56 seconds total, 33.812 compile, 5.391 link. The largest individual
compile was gui-main.cpp at 19.665 seconds. Keep changes in source files to
avoid header fanout.

Run 20261222_062943 pinned generation 1487. Commands sensitivity 0.01, 10,
and 1 completed successfully in client-01/events.jsonl. Restored the prior
sensitivity 0.12605223059654236 and stopped the isolated run. The saved
restored value was checked. Mouse movement ratios and human feel were not
measured in this run.
