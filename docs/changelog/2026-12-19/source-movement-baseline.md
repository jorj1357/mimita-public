# Source movement comparison baseline

- Agent `source-movement-baseline`, session `session-cdfbbce873f2`, work `work-7b3e2e083110`
- Requested establish a Source movement baseline before changing movement feel.

## Decision record

Ground and air movement preserve velocity differently, and the active file doubles air acceleration gain. The mathematical comparison isolates that multiplier. Options considered included instant direction replacement, which would remove air momentum, and immediately retuning friction, which would obscure the baseline. The chosen approach preserves gameplay and compares matched parameters first. The decision and limits are recorded in [the baseline specification](../../specs/movement/source-movement-baseline.md). The falsifiable check is a controlled per-tick comparison against the published Source equations.

## Changes

- Added `docs/specs/movement/source-movement-baseline.md` with source findings, runtime samples and remaining proof.
- Added `devscripts/source-movement-baseline.py` to reproduce the mathematical comparison.

## Validation

- `python devscripts/source-movement-baseline.py` completed successfully at 60 Hz using the current source preset.
- `python -m py_compile devscripts/source-movement-baseline.py` passed.
- Pinned runtime run `20261219_145314`, game generation 1390, recorded separate 90-tick movement and 30-tick release samples in `logs/2026-12-19/20261219_145314/client-01/events.jsonl`. The input delivery gaps prevent an immediate-turn comparison. Runtime preset identity and grounded/airborne status were not captured.
- No gameplay code or settings changed. No build requested. Stop reported a process-control credential error; the two recorded PIDs were absent when checked.
