# issue-f8446e81cf00: Host-owned agent command queue dispatches not_before_ms commands immediately instead of at their scheduled time

## Human report (verbatim, immutable)

> Observed while scripting an RL dodge sequence (not a user report): 19 vehicle_input/vehicle_teleport commands with not_before_ms offsets from 0 to 11.5 s were all read and dispatched in one host frame at 2026-12-04T04:59:46.06Z; the car received jump, dodge, three teleports, and an upside-down teleport in the same tick.


## Agent suggestion

### 2026-12-06T18:07:04.651Z — runtime-verification

New runtime evidence from the Rocket League scenario audit: run 20261206_173050 (client PID 8996, EXE build 2026-12-06T14:16:35.666221Z:904e74fb391e11b342242e6b6c1e4ab201a005945b599ca9eb2e2359b31ce6b4, DLL generation 1065 / SHA 964a6c1b738d22cf7e45092d2c823707d5fdc22e02406f468d4038d8d7b07f79) appended one `vehicle_input local 1 0 0 1 0` command to `.dev/agent-command-20261206_173050-client-01.jsonl` at 2026-12-06T17:31:08.190Z. The run manifest records `--agent-command-file` with that exact path. In all three run journals, the matching request appears only as `dev-loop.command.request` in `logs/2026-12-06/20261206_173050/dev-loop/events.jsonl` (event id DEV_RUNTIME_887b42aa144d453bb9b7962c9af80297); the client journal has no matching host-read, host-dispatched, dev-loop.command.delivered, or terminal command event. The scenario timed out waiting for delivery and is INCONCLUSIVE; this does not prove the vehicle input or physics assertion failed. This is a missing queue-consumption step despite a populated queue and configured path. Hypothesis only: the DLL/host queue ownership paths may not be consuming this test-client file consistently; inspect the pinned client runtime and both readers before editing. Raw evidence: `logs/2026-12-06/20261206_173050/{run.json,client-01/events.jsonl,dev-loop/events.jsonl,server-01/events.jsonl}`.

## Agent suggestion

### 2026-12-06T18:13:36.056Z — runtime-verification

Static audit update (2026-12-06, repo `devscripts/scenarios/`): current inventory is 17 files matching `rocket_*_v1.json`. Fourteen have one or more `command` steps and therefore depend on the same runtime command-delivery path; three are command-free settling probes: `rocket_settle_fuzz_v1`, `rocket_rigidbody_settle_v1`, and `rocket_rigidbody_settle_perturbed_v1`. This is structural evidence only: it does not classify any scenario as runtime-pass or runtime-fail. The third probe is a concurrent contributor's file and was left untouched. Once the active build and queued command-reader change are both terminal, run the command-free settling cases first to measure physics independently, then verify delivery with `command_proof_smoke_v1` and audit all 14 command-driven RL scenarios. The prior runtime result is still one startup BLOCKED, one command-delivery INCONCLUSIVE, and zero verified gameplay fixes.

## Agent suggestion

### 2026-12-06T19:04:00.102Z — runtime-verification

Follow-up runtime evidence, all on EXE build 2026-12-06T14:16:35.666221Z / SHA 904e74fb391e11b342242e6b6c1e4ab201a005945b599ca9eb2e2359b31ce6b4 and DLL generation 1067: all 12 command-driven Rocket League scenarios returned `INCONCLUSIVE`, each with `scenario.finished.failure_kind=step`, `execution_complete=false`, and a first failed command step reported as `isolated command delivery timeout`. Test/run pairs: `rocket_airroll_dir_v1`/20261206_175204; `rocket_ballcam_v1`/175313; `rocket_boost_smooth_v1`/175347; `rocket_dodge_360_v1`/175422; `rocket_dodge_cancel_v1`/175458; `rocket_ground_tilt_v1`/175609; `rocket_input_rotation_v1`/175641; `rocket_jump_airroll_v1`/175714; `rocket_landing_flat_v1`/175746; `rocket_landing_tilted_v1`/175814; `rocket_no_underground_v1`/175849; `rocket_wall_ceiling_v1`/180037. Each compact result is at `logs/2026-12-06/<run>/scenario-results/rocket_*.json`; all 17 sidecars have the required result keys, artifact/DLL identity, run ID, state/seed, expected/observed behavior, verdict, support references, and first-divergence record. These are dispatch failures, not failed gameplay assertions; do not convert them to PASS or treat absent vehicle events as physics failure. The 5 genuine behavior failures are documented separately in `issue-a4958b2df5e5` and the task changelog.
