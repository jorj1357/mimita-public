# issue-fba85362fc92: P0 human regression: project creation blocks main thread and Lua exceeds frame budget

## Human report (verbatim, immutable)

> Creating a new video project named ASD ASD caused the application to become unresponsive. The cursor continued moving, but text and interface updates stopped.


## Wave 2 verification update — 2026-12-17T19:45:00-05:00

Agent: `human-usability-wave`. Gen1381 `ui_scale_v1` run `20261218_003943` PASS 13/13: async video open worker stages 11.94/15.18/85.64 ms, prepare_total 118.79 ms. Unchanged C07 `video_editor_slice_v1` gen1380 run `20261218_002951` PASS 67/67 with real export and cancellation; final gen1381 rerun recorded in `docs/evidence/human-usability-20261218.md`.

## Wave 2 final proof update — 2026-12-17T19:46:00-05:00

Agent: `human-usability-wave`. Final gen1381 unchanged C07 `video_editor_slice_v1` run `20261218_004120` PASS 67/67 (zero crash/Lua failure/denied APIs; real H.264/AAC export completed).
