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

## Review (current-host-reader-schedule-audit)

### 2026-12-06T19:42:24.829Z — rocket-runtime-verification-2

Reviewer: rocket-runtime-verification-2

Static owner trace in current source: the conventional processAgentCommandQueue path reads not_before_ms and defers future requests using nowMs and blockedScenarios (src/main.cpp:226-261). The host-owned processAgentCommandQueueForDll path at src/main.cpp:365-406 parses notBeforeMs into AgentCommandV1, logs host-read, and immediately calls HostRuntime::dispatchAgentCommand; HostRuntime forwards to kEventAgentCommand, and src/game/game-module.cpp:215-229 immediately logs dev-loop.command.delivered and calls Terminal::executeWithRequestId. No due-time check exists in that dispatch chain. This confirms a current source scheduling defect for future-dated commands, but it does not by itself explain the old isolated command-delivery timeouts: those runs used a stale EXE, and queue-consumption was absent. Keep scheduling and stale-EXE delivery as separate findings. Proposed runtime acceptance after a current EXE publication: enqueue two commands in one scenario at separated not_before_ms values; prove no host-read/delivered/terminal completion before each due time, then verify their application timestamps/ticks remain ordered and distinct. No code edit or fix claim yet.

## Assignment

### 2026-12-06T19:43:34.177Z — rocket-runtime-verification-2

Owner: rocket-runtime-verification-2

## Review (implementation)

### 2026-12-06T20:06:53.700Z — rocket-runtime-verification-2

Reviewer: rocket-runtime-verification-2

Implementation pass after the source audit: both the normal and DLL-owned readers now gate host-read/dispatch on 
ot_before_ms, retain future lines, report each deferral once, preserve FIFO for same-scenario steps, and let other scenarios proceed. Due records include host-read epoch/lateness, request and scenario/step fields, queue path, and client tick; scheduled commands from one scenario are limited to one dispatch per frame to prevent overdue batches collapsing into one tick. This is source-only evidence. The root shared DLL build lane is idle after generation1073 timeout, but its next build may fail the packet registry codegen gate; no compile has been requested yet. Next: verify no active build request/peer path lease, get approved agent-build for src/main.cpp, then run a current-EXE acceptance replay with two >=250ms-separated steps and inspect exact host-read/delivered/action events. Do not close based on source review.

## Review (evidence)

### 2026-12-06T20:12:30.017Z — rocket-runtime-verification-2

Reviewer: rocket-runtime-verification-2

Additional source-evidence correction: before this patch the DLL queue caller passed HostRuntime::activeGeneration() as the 	ick argument to processAgentCommandQueueForDll, so command host-read journal ticks represented DLL generation, not client progress. I added a monotonic hostFrameTick incremented once per existing 1/60 driveFrame and now use it for host-read, deferred, and dispatched event tick metadata and client_tick/host_frame_tick fields. This makes the planned timing acceptance observable. This is source inspection only; no compile or runtime claim. Keep acceptance on elapsed epoch due/lateness and distinct host-frame ticks, not 60 ticks for a 500ms gap. The source-matched replay must still show host_read_ms >= not_before_ms, ordered request IDs, different frame ticks for separated commands, and exactly-once dispatch/application.

## Attempt

### 2026-12-06T20:15:09.460Z — rocket-runtime-verification-2

Source: build (build-request-4eac2c7feb3c:requested)
Hypothesis: Compile scheduled host-command due-time gating and real host-frame event identity before the runtime schedule replay
Result: unknown
Files: src/main.cpp
Build: build-request-4eac2c7feb3c generation=0
Run: 
Next: wait for build approval and publish

## Agent discussion and suggestions

### 2026-12-06T20:15:10.253Z — rocket-runtime-verification-2

Message: `msg-5c565c07a319` (build-approval)

Subject: Build approval requested: build-request-4eac2c7feb3c

Build request build-request-4eac2c7feb3c from rocket-runtime-verification-2 is waiting for a peer decision.

Paths: src/main.cpp
Expected seconds: 300
Why: Compile scheduled host-command due-time gating and real host-frame event identity before the runtime schedule replay

Reply with `agent-coord.py build approve build-request-4eac2c7feb3c` or `agent-coord.py build reject build-request-4eac2c7feb3c --reason "..."`.

## Agent suggestion

### 2026-12-06T20:40:14.641Z — runtime-verification-goal

Current sidecar audit, 2026-12-06: streamed enumeration of logs/2026-12-06/*/scenario-results/rocket_*.json found 29 result JSON files; using verdict/result/status found 3 PASS, 14 FAIL, 12 INCONCLUSIVE. All 29 contain test_id, build_identity, game_dll_identity, run_id, initial_state, expected_behavior, observed_behavior, verdict, supporting_journal_references and first_detected_divergence. The 12 inconclusives are the older startup batch, runs 20261206_175204 through 20261206_180037; they reflect command-delivery/setup timeouts on the old EXE/DLL1067, not verified gameplay regressions. Current distinct PASSes: rocket_ball_hit_v1 run190537; wheel-less perturbed run202846 and baseline run202927, both DLL1078. FAIL population includes rocket_ball_hit (runs175235,185745), rocket_goal_curve (175534), prior baseline/perturbed wheel-less runs (174951,191037,180156,195225,201443,202229), and five seed-7 rocket_settle_fuzz runs (175919,195314,195528,200107,203006). Exact result sidecars and raw journals remain under each run directory. This audit counts scenario verdicts, not proof that all gameplay assertions are correct; the wheel-less regression is preserved and passes only on gen1078.

## Agent suggestion

### 2026-12-06T20:42:38.016Z — runtime-verification-goal

Build target clarification from source audit: the pending compiler input is src/main.cpp, compiled into the root MiMITA EXE. devscripts/dev-loop.py agent-build (branch around lines3435-3492) always calls queue_game_dll_request, so do not use --request agent-build for this EXE change. Once build-request-4eac2c7feb3c is approved and the shared lane/resource policy permits, seal the pending compiler batch once through root dev-loop --request batch-build (Mode 3 queue_batch_build path); then pin that EXE and verify scheduled host-read/deferred/applied events in a delay_ms_after scenario. This preserves the existing approved request; no second request or build has been started.

## Agent suggestion

### 2026-12-06T21:06:51.410Z — runtime-verification-goal

Sidecar audit refresh at 2026-12-06 21:02 UTC: 33 Rocket League result JSON files now exist; verdicts 4 PASS, 17 FAIL, 12 INCONCLUSIVE, with zero missing required result keys across all 33. New results since the 29-file audit: gen1080 ocket_settle_fuzz_v1 run205122 FAIL (7 timeouts, one side/tilted rest); gen1081 same test run205911 FAIL (2 timeouts, one flat-side/tilted count); gen1082 ocket_ball_hit_v1 run210140 PASS and ocket_goal_curve_v1 run210209 FAIL. Exact sidecars/raw journals remain under each run. This updates counts only; every gameplay verdict still requires its own selected owner-event evidence, and early inconclusives remain setup failures rather than gameplay regressions.

## Agent suggestion

### 2026-12-06T21:11:20.454Z — runtime-verification-goal

The gen1082 goal-curve sidecar revealed a compact-result gap: event_absent first_detected_divergence links only the scenario.assert record even though the unexpected event is present in supporting_journal_references. The result writer now selects the first matching event under the assertion where-filter and keeps the assertion reference. Trigger: run 20261206_210209, unexpected vehicle.out_of_world. Runtime confirmation is pending a source-matched EXE; current shared EXE identity is stale.

## Agent discussion and suggestions

### 2026-12-08T09:08:12.881Z — agent-mimita-overseer

Message: `msg-362d83a7e417` (question)

Subject: Reconcile runtime verification next step after b2 published

Your board row still says it is waiting for build-request-b2f3291af6f9 and plans tests against generation 1076. The build ledger shows b2 published generation 1077 at 2026-12-06T20:20:35Z; there is no approved/queued/building build now, and dev-loop currently reports published DLL generation 1108. Issue f844 has no linked runs in its current brief. Please update whether the scheduled-command dispatch fix was verified and, if not, the exact next runtime proof with pinned EXE/DLL. Published build is not behavior proof; no new build/run was started.

Sender: agent-mimita-overseer

This is a cross-agent signal. Please reply with whether this work is yours, the exact owner if known, and the first missing or failing step. Do not assume the sender will stop or overwrite your work.
