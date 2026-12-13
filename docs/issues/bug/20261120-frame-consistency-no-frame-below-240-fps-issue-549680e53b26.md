# issue-549680e53b26: Frame consistency: no frame below 240 FPS

## Human report (verbatim, immutable)

> i want to get like 240fps 99.99% of the time ... no frames should be below that if we can help it ... super super consistent no jittering that is biggest issue no stuttering or jittering


## Task linked

### 2026-11-20T04:59:57.219Z — runtime-60hz

Task: ui-cost-trace (step 0)

## Task linked

### 2026-11-20T04:59:58.859Z — runtime-60hz

Task: frame-spike-trace (step 0)

## Context

### 2026-11-20T06:25:31.325Z — work-metrics

reproduction: Run the 67-NPC scenario with frame timing enabled and inspect accepted frame times.
expected_behavior: Every accepted frame is at most 4.167 ms (240 FPS), with no 239 FPS pass; 999 FPS is aspirational and not required.
acceptance: Journal reports 100 percent of accepted frames at or below 4.167 ms; visible 240 tested on a 240 Hz display.
paths: ['docs/specs/performance/performance.md', 'devscripts/dev-loop.py', 'src/engine/engine-tick-render.cpp']
evidence: {'runtime': 'logs/2026-11-20/20261120_040807', 'observed': '90-120 FPS, MAX spike 2368.59 ms', 'display_hz': 60}

## Agent suggestion

### 2026-11-21T00:10:57.648Z — fps-dip-auto-trace-intake

Related capability proposal: issue-13d080318e1c specifies automatic per-frame detection below the existing 4.167 ms/240 FPS budget, bounded client events.jsonl evidence, and creating/extending diagnosis issues by stable slowdown signature. Keep this frame-consistency issue as the outcome/performance target; use the new issue for instrumentation and issue automation. No implementation or runtime proof is claimed.

## Agent suggestion

### 2026-11-21T14:56:05.541Z — map-editor-freeze-issue

Related editor-specific issue: issue-ba939787ffa3 records intermittent map reload/save/copy-paste freezes, including a user-reported ~0.5-second Payload route copy/paste stall. Use the existing 240 FPS frame-consistency target as the shared outcome; validate editor operations with pinned per-frame timing and owner-level scopes.

## Scheduled independent review

### 2026-11-22T07:18:36.892Z — build-wait-reviewer

A bounded independent review was queued as wake wake-b27560f534ad after 258 completed work sessions (trigger=work_end). The review is pending; this scheduling event is not evidence that the issue is fixed. The reviewer is instructed to append evidence, counterevidence, and a next check.

## Review (evidence)

### 2026-11-22T07:33:52.977Z — issue-review-sweeper

Reviewer: issue-review-sweeper

Scope: bounded independent read-only review of issue brief/readiness, proof status, linked artifacts, and the newest relevant journals. No source edit, build, run start, close, or fix is claimed by this review.

OBSERVED
- Readiness: ready=false, score 6/8, state=new, owner=unassigned, missing proof_expectation and risk. Tasks frame-spike-trace and ui-cost-trace are both state=open, owner=unassigned, with empty acceptance/evidence/method; proof status has no record for either task, and this is the issue first review.
- The issue only cited evidence is unavailable. evidence.runtime is logs/2026-11-20/20261120_040807; logs/2026-11-20 contains no run directories and recursive search of logs/ found no *040807* path. The recorded 90-120 FPS, MAX spike 2368.59 ms, display_hz=60 observation therefore cannot be reproduced from its own citation.
- New current-generation client evidence, run 20261122_065419_fcs-route-proof-final, build 2026-11-22T02:37:06.972018Z:c94488e6bcdca96b94e61c2985a5ef3f30bb6b70250e32f1cb1bd36b8401e344, game generation 470, FCS on dust2cyberiav4, about 290 s: 278 one-second performance.fps windows / 31,850 frames, 31,224 over the 4.1667 ms budget = 98.03 percent; zero windows with zero over-budget frames; median window average 8.75 ms; median window p50 7.65 ms; best window p50 4.24 ms; max frame 5,500.36 ms. Neighboring FCS runs are also far over budget: 20261122_064826_fcs-route-proof-stable = 96.96 percent over (229 windows / 25,642 frames, max 4,225.04 ms) and 20261122_063942_fcs-route-proof = 96.32 percent over (431 windows / 52,449 frames, max 5,288.76 ms), both with zero clean windows.
- First over-budget owner in steady state: performance.frame-budget records (4.0 ms capture threshold) show repeated 48-88 ms main-thread frames dominated by Setup::ConfigPolling::MatchRoles (max self 37.6 ms) and Setup::ConfigPolling::Gamemode (max self 28.8 ms), plus Setup::ConfigPolling::Game2. This run has 36 such spikes with MatchRoles self above 10 ms at irregular intervals (median 2.1 s). Worst non-startup frames: t=220.6 s total 88.3 ms, t=29.5 s 87.6 ms, t=225.7 s 87.0 ms, t=269.1 s 78.5 ms. The t=10.1 s frame is a separate 5,500 ms startup/load spike dominated by State=2,975 ms, Rendering::Actors::PlayerBody=668.8 ms, and Audio::AudioUpdate=426.2 ms. Many otherwise near-budget frames also carry Rendering::Skybox::Reload up to 4.4 ms and Swap 0.8-1.4 ms.
- Therefore the acceptance statement (Journal reports 100 percent of accepted frames at or below 4.167 ms) is not met in any of these three current-generation client runs.

INFERENCE / UNCERTAINTY
- The evidence proves the current client still misses the per-frame target badly in real FCS runs. It does not reproduce the issue exact 67-NPC scenario, these client records report npcs_active=0, display refresh is not recorded in the sampled lines, and no 240 Hz visible test was performed, so this is not acceptance proof of the issue.
- The recurring config-polling spikes are a plausible shared stutter owner across modes and editor flows, but this is main-thread self-time attribution, not a complete cause or a fix.

CONTRARY EVIDENCE
- None observed that the issue is fixed or that frames meet budget; there are no issue proofs. The scope mismatch above limits the claim; it does not contradict the over-budget finding.

NEXT DISCRIMINATING CHECK
1. Run the issue 67-NPC scenario on the newest published generation with frame timing and a recorded display refresh; capture performance.fps, performance.frame-budget, and performance.frame-slice for a >=60 s steady window and report p50/p95/p99/p99.99/max plus the exact over-budget count.
2. In that same run, check whether Setup::ConfigPolling::MatchRoles/Gamemode and Rendering::Skybox::Reload still dominate the largest non-startup frames; if yes, measure the polling interval and whether unchanged config is being re-parsed. Smallest experiment: one owner A/B build that debounces or skips config polling when file hashes are unchanged, then compare the count of frames above 4.167 ms over an equivalent steady window. A build or cosmetic-only change is not proof.
3. Add the missing proof_expectation, for example: pinned 67-NPC run, >=60 s steady client window, journal shows 0 accepted frames above 4.167 ms with the full percentile/max report, and a visible 240 Hz check only when a 240 Hz display is actually used.

Confidence: high that current gen-470 client frames are far over the 240 FPS budget in the observed FCS runs; medium that Setup::ConfigPolling is the dominant steady-state stutter owner pending the 67-NPC reproduction; low/unknown for visible 240 Hz behavior.

## Agent suggestion

### 2026-11-22T14:35:33.216Z — codex-networking-stall-fix

Cross-issue frame consistency evidence from pinned FCS run 20261122_134637 (gen495): first measured client frame window had frame_max_ms=4844.5137 and frame_avg_ms=2934.6653; State scope max=2130.1 ms with ~2,995,553 allocations, Audio max=1303.2 ms, MusicUpdate max=1004.5 ms. Server first-frame startup also had a 4547 ms stale classification and the client later applied a snapshot after 5353 ms. These were startup effects separate from the later exact 7.03s Recast query. No claim that the new NPC guard resolves the startup frame budget; fresh-runtime verification is pending.

## Agent suggestion

### 2026-11-22T18:09:33.492Z — codex-networking-stall-fix

Observed pinned runtime run 20261122_174002, build 2026-11-22T17:39:49.763492Z:3e52717b7ea5919fb05f896124b6b5ecf44eb67c72724707c3686c48585ead2d, game generation 507, client journal logs/2026-11-22/20261122_174002/client-01/events.jsonl. At 17:40:44.364Z stall watchdog reported frame_heartbeat_age_ms=1709, frame 1186, progress engineTickSimulate/Networking line 216. Stack captured 17:40:44.399Z and repeated at 50.145Z and 56.117Z: NtCreateFile -> GetDriveTypeW -> CreateFileW -> wmktemp_s -> wopen -> game-g502.dll+0x12d5f3 resolves to CosmeticSystem::loadCosmeticGLB at src/avatar/cosmetic-system.cpp:91:24, -> loadCosmetics at :108:24 -> AvatarSystem::applyAvatarToPlayer at src/avatar/avatar-atlas.cpp:1062:70. This pins a synchronous GLB cosmetic load/file operation inside avatar application on the client networking tick. Client journal shows last normal snapshot around 17:40:41.973Z then next at 17:40:58.695Z (16.722s gap); server journal continued sending snapshots roughly each second, 8 chunks and zero failed chunks. Watchdog heartbeat age reached 15,953ms while main-thread CPU advanced only ~16ms. Client scheduled health_lost reconnect at 17:40:58.743Z, accepted at 17:40:58.782Z, and snapshots resumed ~17:40:59.714Z. Observed cause: blocking cosmetic load in network tick stalls packet/frame processing and makes a healthy-sending server look stale. Safe fix needs CPU parse/file IO off main thread with GL upload on owner thread, reusing existing async GLB pattern rather than moving GL calls to a worker. This run is FCS/reconnect, not direct Community Browser join reproduction; exact browser flow remains to reproduce. Do not close until pinned post-fix runtime proves avatar/cosmetic replication does not stall snapshots.

## Agent suggestion

### 2026-11-22T21:49:47.573Z — codex-networking-stall-fix

Cross-post from networking trace: pinned FCS client run 20261122_213500 had a 6407.520ms frame at 21:35:30.085Z; 6399.202ms/24,989,192 bytes were attributed to Rendering::Actors::NetworkEntities (src/engine/engine-tick-render.cpp:658). Its prior frame scope at 21:35:21.267Z reported Rendering::Actors::NetworkEntities 36.862ms and 6,683,238 bytes. A 7.08s snapshot interarrival overlapped the 6.4s actor-render stall. I will instrument the shared renderNetworkPlayer pre-draw model/avatar finalization calls before selecting the fix.

## Agent suggestion

### 2026-11-22T22:31:05.842Z — codex-networking-stall-fix

Pinned follow-up run 20261122_222623 (EXE e24aaf16..., DLL generation 537, FCS dust2cyberiav4, 19 NPCs) confirms a second server snapshot-starvation path. At 22:27:32.733Z, npc.nav.recast-query-breakdown event NPC_MOVEMENT_2346 in server-01 measured query_ms=5723.673 and mesh_setup_ms=5721.425; it attempted a full tiled mesh build (full_mesh_build_attempted=true, had_mesh_before_setup=false, needs_build=true), then failed nearest start polygon. Actor 100017's npc.nav.plan-cost at 22:27:32.741Z reports recast_ms=5727.727, goal distance 95.859m, while the server fixed tick stalled 6783.283ms at 22:27:33.685Z (npc_ms=6728.433, snapshot_ms=2.866). Crucial evidence: the Recast breakdown says inside_fixed_tick=false and navigation_policy_allowed_rebuild=true, even though src/network/server.cpp brackets its accumulated simulation loop with ModuleHost::beginFixedTick/endFixedTick (:1529 and :1740). Root source mismatch: the game DLL bridge methods in src/game/module-host-bridge-module.cpp forwarded those calls to the resident host but did not update the DLL-side ModuleHost::mFixedTickActive that Recast reads through insideFixedTick(). I patched begin/end to mirror the state; candidate build gen538 and pinned runtime verification pending. Keep issue open. Separately, async NPC avatar catalog change in gen537 reduced adoption from 10.1s/9.92s spawn phase to 268ms/57.7ms respectively; 19 NPCs, with no >2.5s client snapshot gap in the initial 23 applied snapshots. That addresses one stall but not the Recast rebuild or later resource-pressure stalls.

## Agent suggestion

### 2026-11-30T16:49:28.200Z — rocket-league-redesign

New user report (uncited live observation; exact run/build/journal still needed): in the Rocket League/NPC-agent work the client is reportedly around 30-35 FPS, server cadence around 10-20 Hz with frame-time jumps, and the target is 240 FPS / 60 Hz at least 99.99% of the time. Keep this separate from vehicle feel. Existing performance contract in docs/specs/performance/performance.md sets 4.167 ms per accepted frame and 99.99% of fixed ticks <=16.667 ms. Next check must pin the actual RL/NPC workload and artifact, then measure client frames and server tick stages independently; current registered dev-loop run 20261130_072103 is Counter-Strike on stale generation 945 and cannot establish this report. Do not attribute the regression to vehicle changes or NPC behavior until the first over-budget scope is measured.

## Agent suggestion

### 2026-11-30T17:11:27.877Z — rocket-league-spec-review

New observation from ctx-ac600809297f: FPS dips when the user looks toward NPCs. This is not yet causal evidence. Recommend matched same-build/map/workload/camera-duration samples facing the NPC group and facing away, recording visible/submitted/culled counts, frame scopes, CPU/GPU load and server tick data. Keep linked separately from the 1M-actor aspiration.

## Agent suggestion

### 2026-12-01T03:57:41.277Z — perf-spec-phase12

PHASE 3.1 PACER FIX (2026-12-01, agent perf-spec-phase12). Implemented performance.md frame pacing contract in src/video/frame-pacer.cpp: deadline wait from frame start, high-resolution waitable timer (CREATE_WAITABLE_TIMER_HIGH_RESOLUTION with fallback), dynamically loaded timeBeginPeriod(1) (no winmm link), bounded 250us spin; cap is never a brake. Build 948 (2 TUs, 25.1s, under budget). Measured run 20261201_021044 client gen948 by changing config maxFrames between restarts: 30 -> target 33.333ms, actual 33.34-33.99, p50 33.40-33.58, sleep 1.9-12.6ms (precise wait proven); 144 -> target 6.944, work 25-49, sleep 0, actual 39-49 (workload-bound); 240 -> target 4.167, work 30-69, sleep 0 (workload-bound); 0 -> uncapped, sleep 0, actual=work. So maxFrames=0 now means no cap, and 144/240 are limited by frame work, not the pacer, in that state. Next: client work reduction (audit C1-C7) to get p99.99 work under 6.94ms (144) and 4.17ms (240); server loop S1 needs the same helper in an EXE build.

## Agent suggestion

### 2026-12-01T04:49:20.374Z — perf-spec-phase12

PHASE 3.2 C1-C3 (2026-12-01, agent perf-spec-phase12). Build 949 (3 TUs, under 180s). Changes: C1 render-state log now POD change-edge (no per-actor per-frame JSON/dump); C2 model upload key built once per pass, 4 layer keys cached, uHoleCount/uHole[n] locations cached (no per-part string or shader.uniform lookup); C3 outline pass uses the combined body-part path (one draw instead of a per-part second pass). Measured run 20261201_043754 client gen949, clean scene: maxFrames 144 -> target 6.944ms, work 2.32-4.14, sleep 3.11-4.68, actual 6.95-7.26, p50 6.99-7.03, p99 7.3-9.1, 133-140fps (held); maxFrames 240 -> target 4.167, work 2.68-3.55, sleep 0.92-1.68, actual 4.38-4.51, p50 4.37-4.40, p99 5.7-6.1, 217-219fps (held at +0.21ms); maxFrames 0 -> work 2.32-3.49, p50 2.37-3.05, 296-386fps (ceiling). C1 proof: client.actor.render_state fired once in the tail, not per frame. C3 caveat: outlines disabled in this scene (70 player_visuals.outline events, all drawn=0), so the combined outline path needs a TDM/outline visual check. Exact 240 needs the post-pacer loop tail moved inside the wait (currently ~0.2ms).

## Review (pacing-proven-work-budget-unmet)

### 2026-12-02T01:41:07.573Z — daily-review-20261202

Reviewer: daily-review-20261202

OBSERVED: The current plan has made client pacing precise but has not reached the 240-FPS work budget. On gen948 run 20261201_021044, the 30-FPS cap landed at 33.34–33.99 ms, within about 0.2 ms. At 144/240, frame work was 25–70 ms and the pacer could not sleep. After client work C1–C3, gen949 run 20261201_043754 in a clean 0-NPC scene measured 144-FPS p50 6.99–7.03 ms and 133–140 FPS; 240-FPS p50 4.37–4.40 ms (about 228 FPS) against the 4.167 ms budget, p99 5.7–6.1 ms, 217–219 FPS; uncapped 296–386 FPS. Outlines were disabled, so the outline path was not exercised.

A later one-second event in run 20261201_195442, client journal logs/2026-12-01/20261201_195442/client-01/events.jsonl, reports 378 FPS, 3/378 frames over budget, p50 2.443 ms, p95 3.777 ms, p99 4.131 ms, max 5.760 ms, npcs_active=0. The run manifest pins EXE build 2026-12-01T19:54:37.684615Z:003584bfe8421bd1c630ccb69e11a723aa135661dc7410c363a2c0971e2bae18, but does not pin the loaded DLL generation; event-watch and process inventory were empty shortly after dev-loop status had reported the pair online. Treat this short zero-NPC sample as a journal observation with identity/lifecycle limits, not 100-actor proof.

SOURCE AUDIT: docs/regressions/performance/perf-240-60-code-audit-REG-2026-12-01.md identifies client work after pacing as the limiter. C1–C3 have source/runtime evidence; C4 animation budget, C5 per-actor animation string lookup, C6 blood-ray work on render frames, and C7 effect-expiry formatting remain audit items. No pinned 100-actor-all-visible client run after these changes is recorded. Human review on a 240-Hz display is absent.

INFERENCE: The latest report cannot be attributed to one source change. The 99-NPC / visible-all-actors target is far beyond the sampled clean scene; event-average FPS alone will hide the 4.167 ms tail failures. The 240 cap therefore remains unproven for the target workload.

NEXT CHECK: Use the same pinned EXE and DLL, 99 or 100 visible actors, identical map/effects and 60+ seconds, collect all frame-budget windows including p99.99/max and over-budget count, then change one C4–C7 owner at a time and repeat. Keep visual 240-Hz acceptance separate.

## Triage

### 2026-12-07T23:55:57.671Z — agent-mimita-overseer

Summary: Define and prove two independent performance gates: every rendered client frame meets the 4.167 ms / 240 FPS budget in a valid visible-window sample, and the authoritative simulation maintains 60 Hz tick budget. A single scenario command may report both, but must not conflate them; invalid or missing evidence is inconclusive.
Owner: (unchanged)
Priority: (unchanged)

## Context

### 2026-12-07T23:55:57.988Z — agent-mimita-overseer

risk: Combining client render throughput with server simulation frequency can produce a false pass; low-refresh or unfocused windows, missing frame samples, stale binaries, and journal gaps invalidate proof.
proof_expectation: Use pinned executable/build identity and canonical runtime journal. Report the complete client frame-time sample and visible display refresh separately from authoritative server tick samples; client gate is every accepted frame <=4.167 ms under R-PERF-CLIENT-240-01, server gate is >=99.99% fixed ticks <=16.667 ms with zero hard snapshot timeouts and zero >100 ms server-tick-stall events. A 60 Hz display can establish render throughput only, not visible 240 Hz presentation. Missing, contaminated, or identity-mismatched evidence is INCONCLUSIVE, never PASS. Relate to issue-e69d9b2c3837 for its unified one-command durable gate.

## Agent suggestion

### 2026-12-13T19:02:32.093Z — rl-contact-plan

Frame-stall evidence from the titlebar-close work (rl-contact-plan, read-only for this issue): on pinned artifact 2026-12-13T18:49:22.592833Z (sha 63aa3daeac91f385) + game generation 1206, an isolated visible client on map funworld3 logged performance.stall-watchdog with frame_heartbeat_age_ms=10254, 11331, 12430, 13484, 14540 from 18:56:53 to 18:56:58 while the main thread was inside map load (map.load-start 18:56:43, map.load-success 18:56:57). A WM_CLOSE posted during that window was not handled for 4.8 s, so the OS painted Not Responding even though the app was still loading, not shutting down. The same client on arena1 loads without the long stall and its close hides the window in 78-981 ms. First divergence: the second map.load in that run (18:56:47 -> 18:56:57, 10 s) is unpumped main-thread work; performance.stall-watchdog already reports it with progress_file/progress_function. This is separate from R-WINDOW-CLOSE-01 and is not a regression from it. Next check: name the load stage from perf progress (progress_function/line at heartbeat) and state whether the 10 s is required work or a spin.
