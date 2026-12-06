# Lane A — one-command 60 Hz / 240 FPS acceptance gate (R-PERF-GATE-01)

## Task

- Task ID: work-e0b6847f069e
- Session ID: session-2790801099cd
- Owner: perf-gate (Lane A, under `infra-evidence`)
- Focus: issue-e69d9b2c3837, issue-067bf728d818, issue-8bfc1ca56222
- Summary: Made the acceptance gate scene-configurable, made invalid evidence a non-zero INCONCLUSIVE instead of a silent pass, added the 1 Hz visible-window sampler, the opt-in dev-loop post-run hook, `perf-attribution.json`, `R-PERF-GATE-01` citing the two existing behavior rules, and an opt-in launch-side focus guard for unattended visible runs.
- Status: implementation complete; three live payload attempts are INCONCLUSIVE for host-contention, focus, and missing-combat reasons, with measured values kept as advisory data. No PASS is claimed.
- Date, time, timezone: 2026-12-06T22:05:00+00:00
- Branch: codex/creative-studio
- Base commit: 00d731575221effe0cfd1f3b83ca7d8367f6f69f (handoff); the shared tree was advanced to 614d969bb546143483261406a1624e6a133dbe8f mid-session by another actor.
- Final commit: none authored by this activation; commit 614d969 by another actor swept the new Lane A files into the tree, and `devscripts/perf-goal-gate.py` carries a later uncommitted sampler-cadence fix.

## Pre-existing shared changes

The checkout contained concurrent agents' edits to NPC, projectile, physics, dashboard, scenario, and issue files, plus a running rl_arena pair (PIDs 3096/29888) and later an active whole-game DLL build. This activation preserved all of them, did not touch `src/**`, and did not request a build. Commit 614d969 was made by another actor during the session and includes this lane's files; that is recorded here rather than rewritten.

## User direction and durable routing

- Exact user wording is preserved as shared context `ctx-7c29abb20f74` (primary) and `ctx-cf662e722261` (decisions), both linked to `issue-e69d9b2c3837`.
- Decisions recorded in the `perf-report-overlay.md` Decision log: opt-in per-scenario gate for now (automatic later only when quick/efficient enough), INCONCLUSIVE exits non-zero and never becomes PASS, EXE owns 60 Hz while EXE+DLL owns client frame cost, launch mode 79 is the only canonical payload scene, and acceptance scores the last 60 s after warmup.
- No other lane's files were edited, and no second dev-loop, compiler, `build.py`, or build request was used.

## Evidence

- Rule trace: `R-PERF-GATE-01` in `docs/specs/performance/perf-report-overlay.md` cites `R-PERF-CLIENT-240-01` (`docs/specs/performance/performance.md:96`) and `R-NPC-SERVER-60HZ-01` (`docs/specs/npc-behavior/npc-brain.md:80`) and restates no threshold; the numbers are read from `config/invariants/performance.json`.
- Direct observation, evaluator: `python devscripts/perf-goal-gate.py --self-test` → `PASS (25 failure mutations rejected)`. The 16 original mutations are preserved; the new ones cover wrong scene mode/map/launch mode, missing scene config, unknown scene, wrong NPC roster, a forbidden `--npcs` server override, client AI inactive, stale executable SHA-256, display refresh unmeasured, host contention, and a warmup-hitch/tail-hitch pair proving the window policy.
- Direct observation, sampler cadence: against a live 70 s dummy client PID, `--watch-visible --interval 1` produced 69 observations over 68.32 s with a maximum gap of 1.038 s and 0 gaps over 1.5 s. The first live run exposed a real defect: the old loop slept a full interval after each sample, producing a 2.038 s gap and a cascaded INCONCLUSIVE; the fix keeps a steady cadence and was re-verified.
- Direct observation, live run 1 (`logs/2026-12-06/20261206_190956`, EXE `2026-12-06T19:03:00.569282Z` sha `932e6f5d…`, DLL generation 1071 sha `bef3db9e…`, scene `payload-mimita-pipes-24`): the isolated pair launched, the scenario reached active mode, the server reported 23 NPCs + 1 player and `mode=payload` in 79 of 87 tick windows, and the gate persisted `perf-goal-gate.json`, `perf-attribution.json`, and `visible-window-checks.jsonl` and emitted `perf.gate.inconclusive` and `dev-loop.perf-gate.inconclusive`. Verdict INCONCLUSIVE with `display_unmeasured, gameplay_absent, host_contention, roster_mismatch, sample_gap, short_window`; the scenario also failed its `npc.shot` assertion (no NPC combat in that run). This is invalid evidence, not a pass and not a scored dip.
- Direct observation, live run 1 measured data inspected directly from the journals (not used as a verdict because the visible window was invalid): `server.tick.rate` mean 32.16 Hz over 86 windows (min 7.04, max 61.60), 1,555 raw ticks over 16.667 ms, 2,056 dropped steps; client display 144 Hz, frame cap 0, focused in 2 of 81 `performance.fps` windows, 7,927 of 7,930 raw frames over 4.167 ms with a 4,267 ms maximum; host CPU 100.0 % at every sampler observation. The load and focus state explain the numbers; they are not accepted as a performance result.
- Direct observation, run 2 attempt: blocked before launch with exit 2 because an active whole-game DLL build held admission, and the daemon control endpoint was briefly unresponsive during build admission (`[DEV CONTROL] live dev-loop daemon(s) found without a responsive control endpoint: [28136]`). No run directory, journal, or gate report was produced, and no pass or fail was inferred from it.
- Inference, not observation: the client AI and NPC combat may not have engaged because the client window was unfocused for most of run 1; `npc.shot=0` is recorded but the cause is unproven. It is not attributed to a lane.
- Generated artifacts: `logs/2026-12-06/20261206_190956/perf-goal-gate.json`, `perf-attribution.json`, `visible-window-checks.jsonl`, `scenario-results/payload_npc_perf_gate_v1-*.json`, and `dev-loop/events.jsonl`.

## Follow-up: unattended focus and verdict precedence

- Added an opt-in launch-side focus guard (`launch.focus_client`) because an unfocused or occluded client cannot prove the frame gate. The guard restores and foregrounds the largest visible titled window of the pinned client, retries every 0.25 s, and journals `dev-loop.perf-gate.focus` with attempts, refocuses, first-success UTC, and window title. The sampler stays read-only.
- Corrected the verdict rules after the first three runs: invalid evidence (unfocused, saturated host, truncated stream, stale build, bad roster/scene) now wins over a measured dip and returns INCONCLUSIVE with reasons, while measured values stay in `failures` as advisory data. A frame or tick count below the target rate is now a measured FAIL, not missing evidence. Host contention requires three or more one-second samples at or above 90% CPU.
- Direct observation, run `20261206_215201` (DLL 1088): focus guard held the window (`focused_once=True`, 10 refocuses), but 19 of 57 measured seconds were still unfocused and the host reached 100% in 6 of 63 observations. Re-scored under the corrected rules: INCONCLUSIVE (`gameplay_absent, host_contention, unfocused`); advisory server 50.95–61.15 Hz, 236 late ticks, 44 dropped steps, npc phase 7.07 ms; client p50 7.2 ms, 6,255 of 6,367 frames over budget. Not attributed to a code owner.
- Direct observation, run `20261206_215618`: the plain foreground attempt was refused on all 227 attempts, so every frame was unfocused; the guard found no focus. The server reported 23 NPCs but `players=2` in 39 of 60 measured windows and 1 in the other 21, so the gate also reported `roster_mismatch`; the cause is unproven and recorded on the issue. Verdict INCONCLUSIVE with advisory server 38.8–61.0 Hz, 410 late ticks, 150 dropped steps; client 5,699 of 5,748 frames over budget.
- Direct observation, run `20261206_215901`: the Alt-assisted fallback took the foreground (`focused_once=True`, 15 refocuses) and left only 4 of 59 measured seconds unfocused; the host was at or above 90% in 23 of 74 observations. The roster matched (23 NPCs, 1 player in all 60 windows) but no `npc.shot` appeared. Verdict INCONCLUSIVE (`gameplay_absent, host_contention, unfocused`) with advisory server 49.53–60.92 Hz, 268 late ticks, 23 dropped steps; client p50 8.24 ms, max 968.6 ms, and 6,232 of 6,232 frames over budget. Not a pass.
- The three payload attempts are consistent with the lanes' known state and with the umbrella handoff's expectation that payload acceptance stays INCONCLUSIVE or FAIL until B/C/D finish and the host is quiet. The gate is doing its job: it refuses to turn a contaminated or combat-free window into a performance verdict.
- Direct observation, sampler cadence after the steady-cadence fix: 69 observations over 68.32 s, maximum gap 1.038 s, zero gaps over 1.5 s.
- Self-test after the precedence change: PASS (26 failure mutations rejected), including explicit checks that an over-budget frame FAILs, that unfocused evidence overrides it to INCONCLUSIVE, that two hot host samples do not invalidate, and that three do.
- Scenario contract tests after the dev-loop edit: 9 tests OK.

# Decision record

- Problem and observed evidence: the existing gate was Horde-only, manual, print-only, and never called by the dev-loop; journals are pruned, so a payload run's evidence disappeared within hours. A first live payload run also exposed a sampler cadence defect (2.038 s gap) that made valid measurements impossible.
- Options considered: (a) lower or drop thresholds so the payload scene could pass now — rejected because changing them would weaken `R-PERF-CLIENT-240-01` / `R-NPC-SERVER-60HZ-01` and hide a real miss; (b) silently fall back to launch mode 33/21 when mode 79 is slow — rejected because substituting a smaller or different scene is not payload proof and would make the verdict untraceable; (c) run the gate automatically on every scenario — rejected because paying the full visible run on unrelated scenarios is too expensive until the test is measured cheap (user decision), so the hook is opt-in via `perf_gate`; (d) treat a missing measurement, unfocused window, or host saturation as PASS or as a scored failure — rejected because conflating "not measured" with "measured and slow" hides which owner must act, so invalid evidence now returns non-zero INCONCLUSIVE with named reasons and the measured values stay advisory; (e) score the whole run including startup — rejected because startup shader/asset work is not steady-state gameplay, so the last 60 s after the scenario's 10 s warmup is scored while a tail hitch still fails; (f) require a human to hold focus for every acceptance run — rejected because the user asked for an unattended visible run, so the launcher gets an opt-in focus guard with a plain foreground attempt, a thread-input retry, and a single Alt reset only when Windows refuses.
- Chosen option: keep the numbers owned by the two behavior rules, add `R-PERF-GATE-01` for the report shape only, make scenes data, separate dips (FAIL) from invalid evidence (INCONCLUSIVE, exit 2, invalid-first precedence), reclassify frame/tick shortfalls as measured FAILs, add the 1 Hz read-only sampler, opt-in hook, attribution report, EXE-vs-DLL evidence layers, and an opt-in launch-side focus guard.
- Why this option: it makes the same command usable for every future run without restating thresholds, it cannot produce a pass from missing or contaminated evidence, and it names the owner phase and next probe instead of asking a human to read journals. Discovered defects (cadence, focus refusal, roster drift) stay visible instead of being tuned away, and the unattended run the user asked for is possible without a human holding the window.
- Falsifiable check: on a quiet host with the client window focused for the measured 60 s, the same command writes `perf-goal-gate.json` with `status=PASS`, `visible_240` recorded honestly for the display, `server.tick.rate` every second in 59.9–60.1 Hz, every raw tick ≤ 16.667 ms, every raw frame ≤ 4.167 ms, at least 14,400 frames, 23 NPCs + 1 player in every tick window, and emits `perf.gate.pass` / `dev-loop.perf-gate.pass`. A deliberately over-budget frame, late tick, low rate, dropped step, wrong roster, stale EXE hash, unfocused window, or host CPU ≥ 90 % must change the verdict accordingly; the 25-mutation self-test already demonstrates each path.
- Rollback: remove `R-PERF-GATE-01` and the Decision log entries, delete `performance-scenes.json`, `perf-attribution.py`, the payload scenario and two profiles, remove the `perf_gate` block usage, and revert the additive dev-loop hook/sampler calls; no gameplay source, threshold, or existing scenario behavior was changed, so no runtime behavior reverts.

## Changed records

- `docs/specs/performance/perf-report-overlay.md`: added `R-PERF-GATE-01` (header, evidence layers, canonical scene, window policy, numbers, good/bad events, falsifier) and the 2026-12-06 Decision log entries.
- `config/invariants/performance.json` (new): the single numeric owner read by the gate.
- `devscripts/performance-scenes.json` (new): `payload-mimita-pipes-24`, `horde-99`, `idle-control`.
- `devscripts/dev-profiles/payload-24-actors.json`, `devscripts/dev-profiles/horde-99.json` (new): reproducible launch parameters (mode 79 with zero startup NPCs so the objective roster fills 23; horde at 99).
- `devscripts/scenarios/payload_npc_perf_gate_v1.json` (new): the one command; isolated visible mode 79, 240 target, uncapped, client AI, 10 s warmup, 60 s measured window, sanity assertions.
- `devscripts/perf-goal-gate.py`: scene registry and per-scene checks, FAIL/INCONCLUSIVE separation with reasons, EXE/DLL identity re-verification, roster and client-AI checks, display and host-CPU evidence, last-60 s window policy, `--scene`, `--write-report`, `--watch-visible`, `--interval`, and the expanded self-test.
- `devscripts/perf-attribution.py` (new): reads the persisted gate report, maps the dominant server phase or the client frame shape to owner lane, source path, and next probe, writes `perf-attribution.json`, prints one line.
- `devscripts/dev-loop.py`: additive opt-in hook (`_perf_gate_config`, `start_visible_sampler`, `stop_visible_sampler`, `run_perf_gate_hook`) that starts the sampler with the client, runs the gate and attribution at finalize, appends `perf.gate.*` and `dev-loop.perf-gate.*`, attaches `perf_gate` to the scenario result, and returns 0/1/2.
- `issue-e69d9b2c3837` (coordination): created with full fields, both user contexts linked, implementation status and the run-1 evidence appended.

| File | Change |
|---|---|
| `docs/specs/performance/perf-report-overlay.md` | added R-PERF-GATE-01 and Decision log |
| `config/invariants/performance.json` | new numeric owner |
| `devscripts/performance-scenes.json` | new scene registry |
| `devscripts/perf-goal-gate.py` | scene gate, verdict reasons, sampler, report |
| `devscripts/perf-attribution.py` | new owner attribution |
| `devscripts/scenarios/payload_npc_perf_gate_v1.json` | new one-command scenario |
| `devscripts/dev-profiles/payload-24-actors.json` | new payload launch profile |
| `devscripts/dev-profiles/horde-99.json` | new horde launch profile |
| `devscripts/dev-loop.py` | additive opt-in post-run hook, sampler lifecycle, and opt-in launch-side focus guard |

## Validation

- `python devscripts/perf-goal-gate.py --self-test` → PASS (25 mutations).
- `python devscripts/quality/test_dev_loop_scenario_contract.py` → 9 tests OK (run after the dev-loop hook edit).
- `python devscripts/spec-lint.py`: `R-PERF-GATE-01` has no errors; 5 warnings are `missing-event` for `perf.gate.*` / `dev-loop.perf-gate.*` because the lint searches only `src/` and these are devscripts-owned tool events. The 3 pre-existing errors belong to `R-PERF-CLIENT-240-01` (missing Numbers/Bad events/Falsifier) and were not introduced here.
- `python devscripts/check-reference-coverage.py` → 28 items, 28 consumed, 0 missing.
- JSON parse and `python -m py_compile` on the gate, attribution, and dev-loop files.
- Live: run 1 exercised the full pipeline and returned INCONCLUSIVE; run 2 was correctly blocked by active build admission.
- No gameplay or compiler input changed, so no DLL build evidence applies to this record.

## Risks and open items

- Unattended focus is best-effort. Windows refused a plain foreground change on every attempt in one run; the Alt-assisted fallback then held the window with 4 of 59 measured seconds still unfocused. The gate correctly refuses those runs. A launch-side focus that is guaranteed instead of best-effort would need either a client-owned focus command (a C++ change and a DLL build) or a desktop that is left alone during the run.
- The host is rarely quiet: the same period carried another agent's rl_arena pair, a second client, and a third server on the machine. Three payload attempts saw 6–23 one-second samples at or above 90% CPU. A valid measurement needs a coordinated quiet window, which is a program-level scheduling problem, not a gate setting.
- `npc.shot=0` in every payload attempt: the scene requires NPC combat, and no combat happened inside the measured window even when the roster and focus were correct. Keep the requirement; the gap belongs to Lane D's client AI engagement or to payload NPC engagement, not to the gate.
- One attempt reported `players=2` in 39 of 60 measured windows (roster mismatch, cause unproven); recorded on the issue for the session-transport/isolated-run owner.
- The sampler cadence fix, the precedence change, and the focus guard are uncommitted on top of 614d969 as of this record.
