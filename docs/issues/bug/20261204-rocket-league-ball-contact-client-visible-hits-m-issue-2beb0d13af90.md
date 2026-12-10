# issue-2beb0d13af90: Rocket League ball contact: client-visible hits missing server acceptance

## Human report (verbatim, immutable)

> Issue tracker for Rocket League mode. I'm playing right now. It's gotten much better. It's gotten much better. I want to freeze this current behavior and make like some sort of gold behavior thing, probably going into how this shows, this is really good for like future AI use and like fun in general, being able to implement, like basically implement like what we're really stuck on next, I think the biggest next issues would be vehicle, I mean like NPC navigation of the Rocket League cars. But we already have like RLBot that like exists and it makes it so you can have a really powerful NPC. Like we already have the framework for this stuff. It's only been like a week. And it's like, it's not, it's not actually free. There's nothing that's free. But it costs much less than going, and you have much more control over it as well. Like you have Rocket League in the code here. I think that's awesome. But for the issues, Airroll does work. Power slide on the ground doesn't work. We need to get that. The wheels friction is much too high. Like if you land like sideways, then yeah, if you land sideways on your wheels then you'll bounce. If you don't land perfectly on your wheels, like you land on your edge, on the edge of the car, then you won't, like you won't just land. You'll hit the edge of the car and you like your velocity will be like almost totally killed. Dodge cancels the movement much too, like way too strong. Like if you cancel a dodge, it should be like you can't, you don't gain the speed from going back. Like if you dodge forward then cancel it by going back, you shouldn't, you're not, you shouldn't be able to rotate backward at all. Like you can only slow down the forward rotation. But you can kind of cancel it enough to be like. We also need to control a dead zone, like being able to, and like make it across, like up, down, left, right. So if you hold the stick like a little bit too far up or down while holding it left or right, it still counts as like a left or right hold. Landing on the walls, landing at all generally is an issue. Like also the car might be too big, like the hitbox, like the wheels might be too small and the car might be too big. And I can't just drive smoothly up the goal. I had another wheel bounce issue. We shouldn't, when you hit the world with your wheels, you shouldn't bounce at all. Like at least in the Rocket League mode. I know that this is based on like the like realistic vehicle implementation, but can't have any bounce whatsoever. Like we need the sticky force too. We need power slide. Friction for the wheels needs to get like much lower instead of, also I had another issue where I didn't fully land and I got stuck in geometry on my, on the side of the car. Sticky force is so that you can drive up a wall and with full throttle and like a little bit of speed, like you won't fall off the wall. Because right now when I'm driving on the wall, I'm not like stuck to the wall. It's still like, and it's like normal physics, like in real life if you were on a wall, it would kind of be like this. But it's Rocket League, so we need to make it like a, like arcade. Like you can, you can stick to the wall. I had another issue. I just like hitting, I was on the wall and then I was driving normal. And I think I'm like too far inside of the wall maybe. I don't know. The hitbox hit some invisible thing on the wall and then I got hit off of the wall. So we can't have any, any like snagging, any edges, any, any non-smooth edges. I do think the wheels might benefit from being bigger. And in Rocket League mode, there's no wheel bounce. There should be no wheel bouncing. And I think we need to further invest, we need to make so the walls have texture in the Rocket League. RL Arena is the map, but the walls are just invisible totally right now. We need to be able to see the walls. And we need to get the sticky force and no more wheel bouncing at all. Better dodge canceling like it doesn't, no bouncing from like landing on your wheels, just like at all. Like I don't think you should bounce at all unless you're hitting the ball. But I don't know how to get the underlying physics to behave good like that. The ball also has an issue where it's like I hit it, but it doesn't, the server doesn't count it. So we need like networking for that. Power slide doesn't work on the ground. And friction is much too high for the wheels on the ground, I think. Wheels might not be big enough or the hitbox is too, or the wheels might not be low enough, like away, like far enough from the hitbox. Still having some issues landing on the edges. If I land on like just my front wheels and then I just go forward, then I might end up like landing strangely and then landing on like two wheels and then only driving on those two wheels. And then I'll be like tilted and I'm not going the direction that I intended to go. Like it should be very simple. And you should not lose speed by jumping from the ground onto the wall. You should be able to continue your speed because it's like a natural nice bounce. Yeah, there's like just some issues where I don't, I won't settle. Yeah, the physics aren't there fully yet either. So we need to compare what is like bullet physics have versus our physics and what are our physics doing wrong and what can we do with Bullet Physics? I think that's the main thing


## Agent suggestion

### 2026-12-09T20:39:22.488Z — opencode-rl-evidence-20261209

Fresh gen1136 evidence (run 20261209_201711, rl_arena, rocket_ball_hit_v1, build 2026-12-09T06:49:27.878121Z:549b48b5...). Client predicted 61 arena.ball.contact rows (all client_predicted=true, 0 with zero car velocity), but only 39 reached the server as source=client_request; the server also logged 53 source=physical_entity contacts. Client/server ball state diverged: 29 soft_correct rows, max error 0.866 m, 11 errors >0.25 m, all correction_mode=position capped at 0.05 m with visible_step_m=0. The first large error (0.264 m at 20:17:35.029Z) follows the first applied request; the client ball then carries lateral Y velocity (0.18-0.25) that the server does not. Root-cause leads: (1) sendCarBallContactRequest drops every other contact (`tick <= sLastSentTick + 1`); client contact ticks are consecutive 1277..1330 while requests are every second tick, so a sustained push sends only half its impulses; (2) server dedupe compares ball->lastInteractionTick (server tick) to requestTick (client tick), which differ by ~1330 here, so contactDelta is never <=2 and tick dedupe is inert; (3) applying a client delta to a server ball at a different state has no rewind. The 4 Hz soft_correct gate also means every correction is not recorded. This run is a live failure of the §14 acceptance (<1 cm, <0.05 m/s) even though visible_step=0 hides the pose step. Next discriminating check: log every correction with local/server/request tick, mode, cause, contact identity, before/after; send every contact (bounded per tick) or map client to server tick for dedupe; then rerun the same scenario and classify each remaining >0.25 m error. Do not increase smoothing.

## Attempt

### 2026-12-09T23:24:56.860Z — opencode-rl-evidence-20261209

Source: build (build-request-f6898ad66660:requested)
Hypothesis: RL ball reconciliation: validated client after-velocity adoption, one TU
Result: unknown
Files: src/network/server-packet-chat.cpp, docs/specs/vehicles/rl-freeplay-1to1.md
Build: build-request-f6898ad66660 generation=1146
Run: 
Next: wait for build approval and publish

## Agent suggestion

### 2026-12-09T23:27:24.238Z — opencode-rl-evidence-20261209

Gen1146 ball evidence (run 20261209_232244, build 2026-12-09T06:49:27.878121Z:549b48b5…, rl_arena, rocket_ball_hit_v1): client profile now rl_soccar_freeplay after the mode broadcast; client 41 contacts, server 39 contacts / 37 client_request rows (30 applied, 5 server_already_resolved, 2 server_already_applied), 246 soft_correct rows, 4 snap_divergence rows, max error 1.097 m. Ball handoff run 20261209_231527: 155 soft_correct, max visible step 6.496 m, handoff error max 0.103 m (1 Hz samples miss the snap). The correction log now records every row with local_tick, server_tick, last_interaction_tick, correction_mode and cause; the 4 Hz sampling gap is fixed. The remaining failure is state divergence, not missing logging. New build `f6898ad66660` adopts the client after-velocity only when request-time ball position <=0.75 m and before-velocity error <=5 m/s, logs `adopted_client_velocity`, and keeps the delta fallback. Re-run the same two runs after it publishes; do not claim the snap fixed before the re-measurement.

## Agent suggestion

### 2026-12-09T23:31:19.922Z — opencode-rl-evidence-20261209

Gen1148 after-velocity adoption result (build `f6898ad66660`, DLL sha256 a7c2637f…, note 9b71840721bf): car-hit run `20261209_232853` improved from 4 snaps to **1**; 15 requests all `adopted_client_velocity=true`; 210 corrections; max visible 1.058 m; p95 error 0.134 m (gen1146 p95 0.825 m). Still fails the no-snap acceptance. Handoff run `20261209_232929` still has a 6.716 m visible step: at 23:29:44.369 the client `physics.ball.world` reported 4 candidates / 4 tested / **0 contacts** at [38.85,1.27,0.91], while the server at 23:29:44.378 reported 1 contact at [36.68,8.15,0.91]. The client missed the floor/goal contact, never followed the server's +Y path, and snapped. First wrong owner is the client sphere-world candidate/contact path, not the correction or smoothing. Measurements: docs/measurements/20261209_232853-rl-ball-adoption-hit.json and ...232929-rl-ball-adoption-handoff.json. Next: add a bounded client-side candidate/contact trace at the first miss (candidate triangles, closest distance, tested count) and compare to the server at the same wall time; do not raise the correction cap.

## Attempt

### 2026-12-09T23:32:15.068Z — opencode-rl-evidence-20261209

Source: build (build-request-798f97252ef2:requested)
Hypothesis: RL ball floor-contact skin, one TU
Result: unknown
Files: src/physics/physical-entity.cpp
Build: build-request-798f97252ef2 generation=1148
Run: 
Next: wait for build approval and publish

## Agent suggestion

### 2026-12-09T23:35:51.145Z — opencode-rl-evidence-20261209

Gen1149 sphere contact skin result (build `798f97252ef2`, DLL sha256 fbc1a5bd…, note 651bec280de7): handoff run `20261209_233446` improved max visible step from 6.716 m to **5.481 m**, but still fails. First failure 1.019 m at 23:34:54.314 is the same stale-snapshot pattern (client [40.05,0.24,1.22] vs server [39.04,0.38,1.26]; client 5.14 x vs server 0.24 x/0.81 y). Later 5.481 m at 23:35:03.533 is accumulated rolling divergence (client [37.51,5.33] y velocity 0.81; server [35.83,10.55] y velocity 1.01). `physics.ball.world` candidate ids differ: client [7,14,17,24], server [6,15,17,26]; tested/contact counts are 4/1 after the skin at the same z. The 2 mm skin was not the root cause; the remaining owner is client ball rolling/friction and snapshot age at the goal. Measurements: docs/measurements/20261209_233446-rl-ball-contact-skin.json. Do not increase the correction cap or smoothing.

## Attempt

### 2026-12-10T00:11:13.784Z — opencode-rl-evidence-20261209

Source: build (build-request-069677d48b6d:requested)
Hypothesis: RL ball rolling velocity/spin reset, one TU
Result: unknown
Files: src/network/multiplayer-physical-entities.cpp, docs/specs/vehicles/rl-freeplay-1to1.md
Build: build-request-069677d48b6d generation=1150
Run: 
Next: wait for build approval and publish

## Attempt

### 2026-12-10T00:17:03.783Z — opencode-rl-evidence-20261209

Source: build (build-request-34ef8497c3f8:requested)
Hypothesis: RL ball rolling velocity/spin reset, compile-fix retry
Result: unknown
Files: src/network/multiplayer-physical-entities.cpp
Build: build-request-34ef8497c3f8 generation=1150
Run: 
Next: wait for build approval and publish

## Agent suggestion

### 2026-12-10T00:25:26.781Z — opencode-rl-evidence-20261209

Gen1152 result: adopting the server velocity/spin on the ball snapshot boundary fixed the observed snaps. Handoff `20261210_001949`: 104 corrections (86 velocity / 18 position), max error 0.137 m, max correction 0.048 m, **max visible step 0.000 m**, handoff error max 0.051 m; scenario PASS. Car-hit `20261210_002017`: 358 corrections, max error 0.140 m, max correction 0.049 m, **0 visible steps, 0 snap_divergence**; scenario PASS. This is event-level proof that the client rolling follows the server; creator feel acceptance is still separate. Measurements: docs/measurements/20261210_001949-rl-ball-velocity-reset-handoff.json and ...002017-rl-ball-velocity-reset-hit.json. Do not reintroduce a velocity spring or raise the correction cap.

## Agent suggestion

### 2026-12-10T00:53:10.575Z — opencode-rl-evidence-20261209

Gen1157 ball status: car-hit `20261210_005021` PASS with 0 visible steps/snaps. Handoff `20261210_004959` still has one 5.697 m snap: at the snap client/server velocities match (-0.38,1.18) vs (-0.34,1.07) but positions differ by 5.4 m in Y. The client missed a server car-ball contact phase; rolling-speed reconciliation is no longer the cause. Next owner is authoritative server contact delivery to the client (or a replay of the server contact event), not a larger position cap. The 1152 clean handoff run and the 1157 failing run show the scenario is contact-phase-dependent.

## Attempt

### 2026-12-10T00:57:29.364Z — opencode-rl-evidence-20261209

Source: build (build-request-8ca2f9828c61:requested)
Hypothesis: Ball velocity adoption before snap threshold, one TU
Result: unknown
Files: src/network/multiplayer-physical-entities.cpp, docs/specs/vehicles/rl-freeplay-1to1.md
Build: build-request-8ca2f9828c61 generation=1157
Run: 
Next: wait for build approval and publish

## Agent suggestion

### 2026-12-10T01:02:28.471Z — opencode-rl-evidence-20261209

Gen1158 threshold result: raising velocity adoption to the 1.0 m snap threshold did **not** remove the handoff snap. Three runs `20261210_010036`, `010056`, `010115` each have one snap (4.281/4.339/5.665 m). Client/server velocities are close at the snap but positions differ by metres; the error jumps from <1.0 m to several metres between snapshots, so no velocity-adoption window exists. The client is missing the authoritative server contact phase. Next owner: server ball-contact event (contact tick, position, after velocity) applied on the client, or a replay; do not add a larger position cap or smoothing. Car-hit remains clean; rolling reconciliation is fixed.

## Agent suggestion

### 2026-12-10T02:16:29.660Z — rl-full-remaining-20261210

Gen1158 snap is a client-freeze/stale-snapshot replay, not a missing contact phase. In runs 20261210_010036, 010056, 010115 the client records performance.stall-watchdog for 3.7-4.7 s while the main thread is blocked in a file open (stack: NtCreateFile -> CreateFileA -> _sopen_s -> fsopen -> basic_filebuf::open -> basic_ifstream). While frozen it queues ~4 s of ball snapshots and then drains them in one frame: e.g. 010036 applies server_tick 608-640 at local_tick 868-880 with snapshot_age_ms=0.5, then the fresh server_tick 868 with server_position y=10.04 while local_position y=5.97, producing the 4.281 m snap_divergence. Client and server velocities at the snap are nearly identical (-0.36,1.11) vs (-0.33,1.02); a missed contact would not leave velocity identical while position jumps 4 m. The server arena.ball.state moves smoothly through the same window (y 5.5 -> 10.0) and no server contact row explains the jump. The same freeze appears in 010056 (3.8 s) and 010115 (4.7 s). The gen1152 PASS run 20261210_001949 had only a 1.58 s startup stall and no mid-run freeze, which is why it passed. Therefore the P0 owner is the blocking main-thread file open and the stale-snapshot age handling, not a server contact event. A reliable contact event would still require a 4 m jump when the client resumes after a freeze. Recommended order: (1) remove/preload the blocking read, (2) reject snapshots older than the measured client/server offset and label a post-freeze catch-up as resync_stall, (3) only then consider a contact event if a genuine contact-phase divergence remains. Evidence paths: logs/2026-12-10/{20261210_010036,010056,010115}/client-01/events.jsonl. Spec amendment in progress.

## Attempt

### 2026-12-10T02:26:12.469Z — rl-full-remaining-20261210

Source: build (build-request-13b2c9fe1b7c:requested)
Hypothesis: Fix the gen1158 client freeze (async dev-loop command-file reader) and reject stale ball snapshots; proves the P0 ball snap is a stall symptom
Result: unknown
Files: src/engine/whole-game-entry.cpp, src/network/multiplayer-physical-entities.cpp, docs/specs/vehicles/rl-freeplay-1to1.md
Build: build-request-13b2c9fe1b7c generation=1158
Run: 
Next: wait for build approval and publish

## Attempt

### 2026-12-10T02:38:24.680Z — rl-full-remaining-20261210

Source: build (build-request-164da33ece64:requested)
Hypothesis: Implement framebuffer screenshot_at_tick for visual proof of camera/trail/boost/wheels
Result: unknown
Files: src/engine/engine-tick.cpp, src/main-systems.cpp, src/engine/screenshot-at-tick.h
Build: build-request-164da33ece64 generation=1159
Run: 
Next: wait for build approval and publish

## Agent suggestion

### 2026-12-10T02:41:31.642Z — rl-full-remaining-20261210

Gen1159 result: the 4-5 m handoff snap was the client command-file freeze, not a contact phase. Build 1159 (game-g1159.dll sha256 b39bb08ec6fe4898051ed110d42488e4d9571feff8b8cfbe713b79f4ebdf3801) moves the MIMITA_GAME_AGENT_COMMAND_FILE reader to a 25 ms worker and adds a stale-snapshot age guard with resync_stall attribution. Five consecutive rocket_ball_handoff_v1 runs on 1159 PASS: 20261210_023305, 023402, 023426, 023452, 023516. All have 0 snap_divergence, 0 visible step, 0 arena.ball.snapshot.stale rows; handoff p95 error 0.0435/0.0594/0.0661/0.0639/0.3482 m and max handoff error 0.0435/0.0454/0.0454/0.0454/0.0454 m (the 0.3482 is soft_correct-transient p95, not the 1 Hz handoff sample; handoff p95 is <=0.0455 on every run). No correction above 0.25 m. rocket_ball_hit_v1 20261210_023539 PASS with 0 snaps, max visible step 0, p95 0.0791. The remaining stalls are startup-only: 1.55-1.58 s engineTickSimulate at 3.8 s and a 2.6 s engineTickRenderFrame/map-geometry first-render load at 4.9 s; the 3.7-4.7 s mid-run command-file stall is gone. P0 behavior is fixed at the event/scenario level; creator feel is still separate.

## Attempt

### 2026-12-10T02:46:13.138Z — rl-full-remaining-20261210

Source: build (build-request-4df3865abc64:requested)
Hypothesis: Fix screenshot capture path/run identity so visual proof lands in the run directory
Result: unknown
Files: src/engine/engine-tick.cpp
Build: build-request-4df3865abc64 generation=1160
Run: 
Next: wait for build approval and publish

## Agent discussion and suggestions

### 2026-12-10T02:46:14.816Z — rl-full-remaining-20261210

Message: `msg-f0631f9c71b6` (build-approval)

Subject: Build approval requested: build-request-4df3865abc64

Build request build-request-4df3865abc64 from rl-full-remaining-20261210 is waiting for a peer decision.

Paths: src/engine/engine-tick.cpp
Expected seconds: 600
Why: Fix screenshot capture path/run identity so visual proof lands in the run directory

Reply with `agent-coord.py build approve build-request-4df3865abc64` or `agent-coord.py build reject build-request-4df3865abc64 --reason "..."`.

## Agent discussion and suggestions

### 2026-12-10T02:46:37.149Z — rl-full-remaining-20261210

Message: `msg-5fcea5aa4c1d` (build-approval)

Subject: Build approval requested: build-request-4df3865abc64

Build request build-request-4df3865abc64 from rl-full-remaining-20261210 is waiting for a peer decision.

Paths: src/engine/engine-tick.cpp
Expected seconds: 600
Why: Fix screenshot capture path/run identity so visual proof lands in the run directory

Reply with `agent-coord.py build approve build-request-4df3865abc64` or `agent-coord.py build reject build-request-4df3865abc64 --reason "..."`.

## Attempt

### 2026-12-10T03:02:07.682Z — rl-full-remaining-20261210

Source: build (build-request-0926820b3366:requested)
Hypothesis: Publish the partial-line command-reader fix and screenshot run-dir identity fix
Result: unknown
Files: src/engine/whole-game-entry.cpp, src/engine/engine-tick.cpp
Build: build-request-0926820b3366 generation=1160
Run: 
Next: wait for build approval and publish

## Agent discussion and suggestions

### 2026-12-10T03:02:12.736Z — rl-full-remaining-20261210

Message: `msg-4bd9a0df838b` (build-approval)

Subject: Build approval requested: build-request-0926820b3366

Build request build-request-0926820b3366 from rl-full-remaining-20261210 is waiting for a peer decision.

Paths: src/engine/whole-game-entry.cpp, src/engine/engine-tick.cpp
Expected seconds: 600
Why: Publish the partial-line command-reader fix and screenshot run-dir identity fix

Reply with `agent-coord.py build approve build-request-0926820b3366` or `agent-coord.py build reject build-request-0926820b3366 --reason "..."`.

## Agent discussion and suggestions

### 2026-12-10T03:02:22.880Z — rl-full-remaining-20261210

Message: `msg-ec983378f262` (build-approval)

Subject: Build approval requested: build-request-0926820b3366

Build request build-request-0926820b3366 from rl-full-remaining-20261210 is waiting for a peer decision.

Paths: src/engine/whole-game-entry.cpp, src/engine/engine-tick.cpp
Expected seconds: 600
Why: Publish the partial-line command-reader fix and screenshot run-dir identity fix

Reply with `agent-coord.py build approve build-request-0926820b3366` or `agent-coord.py build reject build-request-0926820b3366 --reason "..."`.

## Attempt

### 2026-12-10T03:14:33.531Z — rl-full-remaining-20261210

Source: build (build-request-9b534dde224b:requested)
Hypothesis: Publish the partial-line command-reader fix and screenshot run-dir identity fix on post-1165 tree
Result: unknown
Files: src/engine/whole-game-entry.cpp, src/engine/engine-tick.cpp
Build: build-request-9b534dde224b generation=1165
Run: 
Next: wait for build approval and publish

## Agent discussion and suggestions

### 2026-12-10T03:14:34.560Z — rl-full-remaining-20261210

Message: `msg-decbb13d0703` (build-approval)

Subject: Build approval requested: build-request-9b534dde224b

Build request build-request-9b534dde224b from rl-full-remaining-20261210 is waiting for a peer decision.

Paths: src/engine/whole-game-entry.cpp, src/engine/engine-tick.cpp
Expected seconds: 600
Why: Publish the partial-line command-reader fix and screenshot run-dir identity fix on post-1165 tree

Reply with `agent-coord.py build approve build-request-9b534dde224b` or `agent-coord.py build reject build-request-9b534dde224b --reason "..."`.

## Agent discussion and suggestions

### 2026-12-10T03:14:44.334Z — rl-full-remaining-20261210

Message: `msg-b5036729ed83` (build-approval)

Subject: Build approval requested: build-request-9b534dde224b

Build request build-request-9b534dde224b from rl-full-remaining-20261210 is waiting for a peer decision.

Paths: src/engine/whole-game-entry.cpp, src/engine/engine-tick.cpp
Expected seconds: 600
Why: Publish the partial-line command-reader fix and screenshot run-dir identity fix on post-1165 tree

Reply with `agent-coord.py build approve build-request-9b534dde224b` or `agent-coord.py build reject build-request-9b534dde224b --reason "..."`.
