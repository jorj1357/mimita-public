# issue-2d5ecc26fffc: Player cannot move with WASD: trace keyboard capture and movement

## Human report (verbatim, immutable)

> can u make issue abt how i cant move in the game  adn then like utest it  and go into the game and wasd and stuff and see liek if events show why i cant move


## User context

### 2026-12-21T03:59:26.619Z — movement-live-diagnosis

<!-- user-context:ctx-c5b86afbef53 -->
Context: `ctx-c5b86afbef53`
Source reference: `codex-movement-live-20261220-02`

> lke im stuck at 40.00m/s exact

## Agent suggestion

### 2026-12-21T04:00:43.589Z — movement-live-diagnosis

Observed in live client logs/2026-12-21/20261221_035823/client-01/events.jsonl: player.control.mode mode=ai at 03:58:30.111Z. input.focus.changed true at 03:59:05.005Z; input.host-key key=87 (W) at 03:59:06.537Z and key=65 (A) at 03:59:06.809Z. Focus changed false at 03:59:10.234Z. Subsequent input.state records ai_active=true, keyboard_enabled=true. src/input/input-poll.cpp:588 replaces the gameplay frame with PlayerAiController::buildFrame when active; src/engine/engine-tick-net.cpp:378 also replaces network movement axes. This is the leading explanation for ignored WASD while AI control is active. User added "lke im stuck at 40.00m/s exact" (ctx-c5b86afbef53). HUD src/engine/engine-tick-ui-game-hud.cpp:465-469 displays length(player.vel) to two decimals. The exact 40.00 value and cause were not independently captured. Suggested discriminating check: enter player_control human in the user's console, then hold WASD and inspect input.state and position. Avoid changing shared physics until checked. The separate scheduled-input test passed all four directions; physical key events above come from the live client.

## User context

### 2026-12-21T04:01:47.810Z — movement-followup

<!-- user-context:ctx-cf464cfc983c -->
Context: `ctx-cf464cfc983c`
Source reference: `codex-movement-followup-20261220-01`

> still cant move  even when i did that

## Attempt

### 2026-12-21T04:10:07.685Z — movement-followup

Source: build (build-request-0ebe4c0e6adc:requested)
Hypothesis: R-MOVE-SIM-REPLAY-01 restore movement when replay capture is off
Result: unknown
Files: src/engine/engine-tick-replay.cpp
Build: build-request-0ebe4c0e6adc generation=0
Run: 
Next: wait for build approval and publish

## Agent suggestion

### 2026-12-21T04:10:48.392Z — movement-followup

Correction to prior AI hypothesis. Live run 20261221_035823 recorded human mode, focused W/A and enabled keyboard at 04:00:56-59Z, with input_client_tick=0 and unchanged position. Launch mode 79 executes replay_record 0. In src/engine/engine-tick-replay.cpp the replay-disabled early return skipped the shared fixed gameplay tick. Isolated Payload run 20261221_040806 showed agent.move completing at tick 0 before replay_record 1, then agent.move.applied at ticks 384-473 with position change. Fix R-MOVE-SIM-REPLAY-01 keeps gameplay ticking with capture off and preserves capture setting across playback. Build request build-request-0ebe4c0e6adc queued; runtime verification pending. Immediate workaround in affected client is replay_record 1.

## Attempt

### 2026-12-21T04:10:48.994Z — movement-followup

Hypothesis: Replay capture off skips the shared fixed gameplay tick
Result: fail
Files: src/engine/engine-tick-replay.cpp
Build: 2026-12-20T23:22:33.198663Z:375cfa21e5e65165ef5958f99b274793cde7c6de99260b74a886335cfb644802 generation=1440
Run: 20261221_040806
First error: agent.move completed at tick 0 with replay_record 0
Evidence: logs/2026-12-21/20261221_040806/client-01/events.jsonl
Next: Verify new build with replay_record 0 and 1
Lesson: Replay capture must not gate gameplay simulation

## Attempt

### 2026-12-21T04:13:44.692Z — movement-followup

Source: build (build-request-62af82af2323:requested)
Hypothesis: Publish fixed movement simulation with replay recording disabled after packet ledger refresh
Result: unknown
Files: src/engine/engine-tick-replay.cpp, config/hot-reload/packet-ledger.json
Build: build-request-62af82af2323 generation=0
Run: 
Next: wait for build approval and publish

## Agent suggestion

### 2026-12-21T04:14:06.464Z — movement-followup

Build evidence: game-dll-20261221T041015113920Z-194a58 failed before compilation because packet_registry_codegen.py --check found config/hot-reload/packet-ledger.json stale (packet 87 source line 4625 -> 4676 in luau-script-host.cpp). Postmortem .dev/build-timings/game-dll-20261221T041015113920Z-194a58.json. Regenerated deterministic ledger, check passed (89 packets); requested retry build-request-62af82af2323. Movement fix remains unproven until live run.

## User context

### 2026-12-21T04:23:14.582Z — movement-followup

<!-- user-context:ctx-3b5354b52bb3 -->
Context: `ctx-3b5354b52bb3`
Source reference: `codex-movement-followup-20261220-02`

> what did u  change? it wokred i can move  2026 12 20 231621  what did u do  so we can regssion test so it doenst happen again

## Agent suggestion

### 2026-12-21T04:23:29.959Z — movement-followup

R-MOVE-SIM-REPLAY-01: removed the replay-inactive early return so fixed gameplay ticks run with capture off; preserve capture setting across playback. User confirms movement works. Published generation 1441, build game-dll-20261221T041351820343Z-7c787f. Live isolated run 20261221_042057: capture off forward ticks 773-862, 31.30 units and left 1221-1310, 30.22 units; capture on right 1973-2062, 29.31 units. Canonical scenario assertions 9/9 pass against the live journal; zero-tick/zero-position negative control fails. Scenario devscripts/scenarios/movement_replay_capture_v1.json; evidence .dev/scenario-results/movement-replay-evidence-20261221_042057.json. Normal scenario CLI could not reach the existing daemon from this sandbox, so commands were run in an isolated run and the canonical evaluator applied separately. Hardware WASD was not injected. Build postmortem .dev/build-timings/game-dll-20261221T041351820343Z-7c787f.json: 124.08 s total, slowest compile 34.07 s; keep this fix in the existing source TU to limit future rebuild fanout. Stop control reported sandbox taskkill credential failure; verified owned PIDs no longer present after session exit.
