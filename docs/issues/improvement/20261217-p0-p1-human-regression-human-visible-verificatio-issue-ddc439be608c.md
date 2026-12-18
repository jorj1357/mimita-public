# issue-ddc439be608c: P0/P1 human regression: human-visible verification harness and mutation tests

## Human report (verbatim, immutable)

> Previous automated scenarios passed, but they did not adequately represent the actual human experience. Do not claim that a problem is resolved merely because a previous automated scenario passed.


## Wave 2 verification update — 2026-12-17T19:45:00-05:00

Agent: `human-usability-wave`. Wave 2 offline/runtime verification: `test_human_usability.py` 26 mutations, `test_ui_scale.py` 12, C07 15/15, C08 15/15, capability 11, API docs 166, packet codegen 89, changelog validation. Gen1381 runtime v2 13/13, v1 10/10, ui_scale 13/13, persistence 4/4, concurrent profiles 4/4+3/3 and 5/5+5/5, C07 67/67 gen1380, screenshot inspected. Evidence `docs/evidence/human-usability-20261218.md`.

## Wave 2 final proof update — 2026-12-17T19:46:00-05:00

Agent: `human-usability-wave`. Final gen1381 C07 run `20261218_004120` PASS 67/67 confirmed on the final build.

## Map editor Phase A / first slice update — 2026-12-18T04:30:00-05:00

Agent: `human-usability-wave`. Added `devscripts/scenarios/map_editor_slice_v1.json` and `devscripts/quality/test_map_editor_slice.py` (11 mutations) for the first map editor slice; canonical verification matrix remains in the entity-editor ledger `R-MAP-EDITOR-VERIFY-01`.
