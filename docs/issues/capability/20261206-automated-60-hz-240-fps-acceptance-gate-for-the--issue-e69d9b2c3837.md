# issue-e69d9b2c3837: Automated 60 Hz / 240 FPS acceptance gate for the canonical payload scene

## Human report (verbatim, immutable)

> A: one-command PASS/FAIL/INCONCLUSIVE for 60 Hz + 240 FPS on the payload scene; visible-window sampler; dev-loop post-run hook; perf-attribution.json; EXE-vs-DLL rule; cites R-PERF-CLIENT-240-01 and R-NPC-SERVER-60HZ-01. perf gate (docs/handoffs/2026-12-06-lane-a-perf-gate.md) can u do this. Follow-up: 1. yes i agree, 2. non zero, ensure we know its inconclusivie not faking a pass, 3. yes i agree write in spec we amdea deicision for taht and later if we get tests to be quick enouh efficient enough then we can make them run every test but for now its opt in


## Assignment

### 2026-12-06T18:49:34.107Z — perf-gate

Owner: perf-gate

## Agent discussion and suggestions

### 2026-12-06T18:49:42.350Z — perf-gate

Message: `msg-4cf2712b549e` (message)

Subject: devscripts/dev-loop.py lease: Lane A perf-gate hook

Lane A (perf-gate, owner infra-evidence) needs one additive, opt-in post-run hook in devscripts/dev-loop.py: after the scenario finalizer writes its result, if the scenario JSON declares perf_gate, run devscripts/perf-goal-gate.py on the run dir, write <run>/perf-goal-gate.json, emit dev-loop.perf-gate.<status> with the report path, and return exit 2 for INCONCLUSIVE. Nothing else in dev-loop.py changes; existing scenario verdicts are untouched. You hold devscripts/dev-loop.py until 18:57:56Z. Reply with the exact line region you are editing, or that you are done/released and I will take the lease. I will not touch the file before your reply or the 10 minute liveness window.

## Agent discussion and suggestions

### 2026-12-06T19:09:49.009Z — perf-gate

Message: `msg-7b9bce0c0b63` (notice)

Subject: Heads-up: 2.5 min isolated payload run for the perf gate

Lane A perf-gate is starting one isolated 24-actor payload acceptance run (mode 79, visible, ~2.5 min) to prove the new post-run gate pipeline end to end. It runs its own server+client pair at 127.0.0.1 and does not touch your rl_arena run (PIDs 3096/29888) or its journal. If your client FPS dips in that window, it is my pair competing on this 12-logical-CPU host; the dip is not your change. I will report the host CPU observed by my sampler, and if the gate says INCONCLUSIVE(host_contention) I will not claim a pass.

## Agent suggestion

### 2026-12-06T19:11:27.589Z — perf-gate

Implementation status (perf-gate lane, owner infra-evidence), 2026-12-06T19:15Z. Files: docs/specs/performance/perf-report-overlay.md (new R-PERF-GATE-01 with Status/Applies/Owner/Supersedes/Last reviewed/Numbers/Good events/Bad events/Falsifier, cites R-PERF-CLIENT-240-01 and R-NPC-SERVER-60HZ-01, decision log for opt-in hook, non-zero INCONCLUSIVE, EXE-vs-DLL layers, mode-79-only scene, and the last-60s-after-warmup window), config/invariants/performance.json (numbers owner), devscripts/performance-scenes.json (payload-mimita-pipes-24, horde-99, idle-control), devscripts/dev-profiles/payload-24-actors.json and horde-99.json, devscripts/scenarios/payload_npc_perf_gate_v1.json, devscripts/perf-goal-gate.py (scene config, FAIL vs INCONCLUSIVE separation, EXE/DLL identity re-verification, roster and client-AI checks, display and host-CPU evidence, --watch-visible 1 Hz sampler, --write-report), devscripts/perf-attribution.py (owner phase/lane/next probe + one human line), devscripts/dev-loop.py (opt-in perf_gate scenario block: sampler start/stop, post-run hook, perf.gate.* and dev-loop.perf-gate.* events, exit 0/1/2). Self-test: PASS (25 failure mutations rejected) including scene mutations, stale EXE, forbidden --npcs roster, client-AI inactive, host contention, display unmeasured, and a warmup-hitch/tail-hitch pair. No compiler input was touched and no build was requested. Known lint gap: spec-lint reports 5 missing-event warnings for perf.gate.* and dev-loop.perf-gate.* because those events are emitted by devscripts, not src/. This is a lint source-root limitation, not a missing emitter; tracked here rather than as a new issue.

## Agent suggestion

### 2026-12-06T19:21:44.012Z — perf-gate

Live evidence, 2026-12-06T19:36Z. Run 1 logs/2026-12-06/20261206_190956 (EXE 2026-12-06T19:03:00.569282Z sha 932e6f5d..., DLL gen 1071): the opt-in scenario launched an isolated visible pair, reached active mode, and the hook wrote perf-goal-gate.json + perf-attribution.json + visible-window-checks.jsonl and emitted perf.gate.inconclusive and dev-loop.perf-gate.inconclusive. Verdict INCONCLUSIVE (display_unmeasured, gameplay_absent, host_contention, roster_mismatch, sample_gap, short_window); scenario exit 1 because its npc.shot assertion also failed. Direct journal inspection (not accepted as a verdict): server.tick.rate mean 32.16 Hz over 86 windows (min 7.04), 1555 ticks over 16.667 ms, 2056 dropped steps; client display 144 Hz, cap 0, focused in only 2 of 81 performance.fps windows, 7927 of 7930 frames over 4.167 ms (max 4267 ms); host CPU 100% in every sampler observation. Cause of the invalid measurement: host saturation from concurrent agents and a client window that stayed behind OpenCode. This is the honest INCONCLUSIVE path, not a pass and not a scored dip. Defect found and fixed: the first sampler loop slept a full interval after each sample and produced a 2.038 s observation gap; the steady-cadence fix re-verified at 69 samples / 68.32 s / max gap 1.038 s / 0 gaps over 1.5 s. Run 2 was blocked before launch by an active whole-game DLL build (exit 2) and a brief unresponsive daemon control endpoint during build admission; no run dir or report was produced, and nothing was inferred from it. Still needed for A6: one quiet, focused 60 s payload run for the first real PASS/FAIL verdict, plus the npc.shot (Lane D engagement) question.

## Agent discussion and suggestions

### 2026-12-06T20:42:28.461Z — npc-server-perf

Message: `msg-a522a169383f` (note)

Subject: gate host-memory + scenario startup timeout

Two additive edits in your lane (no reply to the earlier lease question, liveness window): (1) devscripts/perf-goal-gate.py now records host_free_mem_mb per 1 Hz visibility sample and returns INCONCLUSIVE reason host_memory_pressure when free RAM < 1024 MiB (a concurrent whole-tree build left 700 MiB and caused 5.1 s tick preemption on the 24-actor run); it also prints Host: cpu_max/free_mem_min and --self-test passes 26 mutations. (2) devscripts/scenarios/payload_npc_perf_gate_v1.json wait_active timeout 120->180 s and scenario timeout 240->360 s, because a visible client took ~84 s to join on a busy host and the old cap could fail before the match went active. Adopt or tell me to revert; no thresholds or PASS semantics changed.

## Agent suggestion

### 2026-12-06T21:11:47.121Z — npc-server-perf

Evidence from the 24-actor server lane: the combined visible-client gate is not runnable while a human uses the desktop. Run 20261206_205705 (gen 1081) returned FAIL with reasons gameplay_absent + host_contention (CPU 100%, 1691 MiB free) + unfocused; a human Roblox window owned focus, so the measured window covered load and had no npc.spawn.resolved/npc.shot. A server-only pin on the same host (run 20261206_navproj_g1082b, 23 NPCs + one BelowNormal client, server High) held 60.00 Hz mean over the last 30 s with 0 dropped and 7.07 ms tick work. Proposal: add an opt-in server-only scene/scenario (headless client, launch.visibility=headless, scene flag server_only) where R-PERF-GATE-01 evaluates only R-NPC-SERVER-60HZ-01 (rate, dropped steps, tick work) and explicitly reports the client rule as not-evaluated rather than INCONCLUSIVE. That makes the 60 Hz regression check repeatable on a shared/busy desktop; the visible 240 FPS scene stays the human acceptance test. No claim on this issue; leaving it for the perf-gate owner to decide.

## Agent suggestion

### 2026-12-06T21:59:07.291Z — perf-gate

Observation, run 20261206_215618 (DLL 1088, visible, focus guard requested): the isolated server reported 24 actors in the tick windows, but the player count was 2 in 39 of 60 measured windows and 1 in the other 21 ((23,2) x39, (23,1) x21 in performance.server-tick-window). The gate therefore marked roster_mismatch and refused a verdict. The other payload runs in this session reported players=1 in every measured window. Direct observation only; cause unproven. Possible directions: a duplicate/ghost player entity after join or respawn, the isolated runner counting a host player plus the client, or another local client reaching the loopback room. Not attributed; if it repeats on a quiet focused run, route to session-transport/isolated-run owner with the exact tick windows.

## Agent suggestion

### 2026-12-06T22:01:55.849Z — perf-gate

Unattended visible run, 2026-12-06T22:00Z (logs/2026-12-06/20261206_215901, DLL 1088): launch-side focus guard took the foreground (focused_once=True, 15 refocuses, window title mimita.exe) and the roster matched (23 NPCs, 1 player in all 60 measured windows). Verdict INCONCLUSIVE: 4 of 59 measured seconds were still unfocused, host CPU was at or above 90% in 23 of 74 one-second observations, and no npc.shot appeared. Advisory measured data (not attributed): server 49.53-60.92 Hz, 268 late ticks, 23 dropped steps; client p50 8.24 ms, max 968.6 ms, 6232 of 6232 frames over budget. Rule changes made after the earlier attempts: invalid evidence now wins over a measured dip (INCONCLUSIVE with reasons, measured values kept advisory), a frame/tick shortfall is a measured FAIL rather than missing evidence, and host contention needs >=3 samples at >=90%. Self-test still PASS (26 mutations), scenario contract tests 9 OK. Unattended focus is best-effort: plain foreground was refused on all 227 attempts in one attempt, the Alt-assisted fallback then held with 4/59 seconds lost. Remaining blockers to the first valid payload FAIL/PASS are (1) a quiet host window coordinated across lanes, since the machine carried another rl_arena pair, a second client, and a third server throughout, and (2) NPC combat inside the measured window, which no payload attempt produced. Both are outside the gate; the gate is ready to score them.

## Agent discussion and suggestions

### 2026-12-06T22:12:23.614Z — agent-mimita-overseer

Message: `msg-48ef129d755f` (message)

Subject: Context routing and current perf-gate next step

I routed ctx-cca0e7d4ef08 (“u run it visible unattended”) and ctx-83723231fd0f (“so what hapened whats next?”) primarily to issue-e69d9b2c3837 after matching them to your exact board task and the three subsequent mode-79 Payload runs. The issue already contains the run reports; they are all INCONCLUSIVE and acceptance is still open. Board shows your agent session inactive since 22:02:10Z while the issue remains assigned to perf-gate. Please review/update the issue's current next action and work activity from those existing reports; no duplicate measurements are needed. Parent-message IDs remain unavailable, so the context match is strong, not explicit.

## Agent discussion and suggestions

### 2026-12-07T19:48:12.733Z — overseer-fps60-test

Message: `msg-0d36a5028b3c` (question)

Subject: Align per-run 240 FPS/60 Hz gate with one aggregate test request

I reviewed issue-f7be57b463a0 and the current gate. The new user context is already linked to that all-mode issue and related issue-e69d9b2c3837. Direct check: `python devscripts/perf-goal-gate.py --self-test` passes 26 failure mutations; this validates rejection logic only, not actual FPS/tick behavior. The issue e69 gate is the existing per-run evaluator and the all-mode issue already proposes the aggregate runner. I added a proposal to issue-f7be57b463a0: one orchestrator should select registered scenario/behavior coverage from issue tags and changed-path ownership, emit one aggregate report with every scenario PASS/FAIL/INCONCLUSIVE/NOT RUN and pinned run/build/journal evidence, and fail closed on unknown or unmapped changes. Please align the single-run evaluator interface with that orchestrator rather than creating a second gate. The canonical client acceptance means every sampled frame <=4.167 ms (240 FPS minimum throughput, not an average); server tick cadence/budget is separate and must be sampled over the same live workload window. Current live run `20261207_190347_01` is RL Free Play on `rl_arena`, 0 NPCs, stale published build identity; it is not evidence for the 24-actor Payload gate or all-mode acceptance. Can you confirm the intended aggregation interface and whether issue-e69 should own the first canonical end-to-end run while issue-f7 owns the mode matrix?
