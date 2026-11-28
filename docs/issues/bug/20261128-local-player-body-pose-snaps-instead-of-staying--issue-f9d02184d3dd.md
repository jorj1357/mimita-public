# issue-f9d02184d3dd: Local player body/pose snaps instead of staying predicted in normal multiplayer play

## Human report (verbatim, immutable)

> the client plaeyr, my own view of m own player, has 0 snappign at all, whatsoevr ... rocket league changelogs we fiugred out it waz lke not predicting the movment client wasnt predicitng and it was geting raw frmo the servr? nede to predict and have it be 100% smooth no choppiness


## Assignment

### 2026-11-28T20:59:44.957Z — rocket-league-full

Owner: rocket-league-full

## Assignment

### 2026-11-28T21:00:08.248Z — rocket-league-input2

Owner: rocket-league-input2

## Agent suggestion

### 2026-11-28T21:00:21.229Z — rocket-league-full

Investigation from rocket-league-full (owner). Goal: separate what is already predicted from what can still look like raw-server choppiness, and define the next smallest check. No code changed in this activation.

OBSERVED (code + pinned journals)
1. On-foot local movement is already client-predicted. src/sim/simulate-tick.cpp:437-467 runs physicsMainUpdate for the local player every fixed tick (the non-seated branch). The client only reconciles corrections in src/network/multiplayer-reconcile.cpp.
2. Local body/pose render is interpolated between fixed ticks via playerRenderPartTransform (src/entities/player-render.cpp:78) using animationRenderAlpha (alpha set from the sim clock in src/engine/engine-tick-replay.cpp:1111). previousWorldTransform is captured once per movementSimulationTick (src/entities/player.cpp:224-233).
3. Local vehicle prediction is active. Run 20261128_170820 client-01 events.jsonl line 364: vehicle.prediction.enabled was_server_driven=true. Same event in every vehicle run from 20261128_072307 through 20261128_203120.
4. The client-predicted chassis is NOT corrected by snapshots by design: src/network/multiplayer-physical-entities.cpp:392-425 logs vehicle.pose.server_error and returns without moving the car. That run shows error_m 0.99 then 0.23/0.20 (no correction). So the car pose is local, not raw server.
5. Client-predicted car render is interpolated by physicalEntityRenderTransform (src/physics/physical-entity.cpp:1115-1153) using the 120 Hz fixed accumulator alpha. renderPoseTimed=false for the local car (src/vehicles/vehicle-system.cpp:964), so it uses the fixed-step alpha path, not the remote time-based path.

INFERENCE (not proof)
- "Client was not predicting / getting raw server" is not supported for the on-foot capsule or the local car in the current build: both are locally simulated and both have render interpolation. The perceived choppiness is therefore more likely one of:
  (a) server-flagged corrections hard-applying a raw authoritative transform. mpReconcileLocalPlayer applies mpApplyAuthoritativeTransform on epoch change, serverPositionCorrection (NET_STATE_POSITION_CORRECTED), serverActorCollision (NET_STATE_ACTOR_COLLISION), postGapResync and teleport. positionCorrectionPending persists on the server until an Accept (src/network/server-packets.cpp:1516-1519), so a run of Correct decisions makes the client snap on every snapshot.
  (b) the corrected simulation transform being captured as the render current while previousWorldTransform is from the prior fixed tick, so a correction renders as a one-frame jump (playerRenderPartTransform falls back to raw current when step > 8 m, src/entities/player-render.cpp:107-115).
  (c) render cadence artifacts if the observed build predates the current interpolation wiring.

UNKNOWN (needs the users exact scenario)
- Which actor/mode was observed: on foot, driving the car, or the camera; and the exact run/build id.
- Per-frame rendered delta and snap count at their render FPS.
- Whether the choppiness coincides with NET_STATE_POSITION_CORRECTED / NET_STATE_ACTOR_COLLISION / epoch changes.

NEXT SMALLEST CHECK (unowned evidence task)
Pin one client run in the reported mode and log, per render frame: actor, mode (on foot vs vehicle), predicted capsule pos, rendered pos, server pos, applied correction flag/class, and frame delta. Then compare count of hard snaps vs frame count for walk, roll, and vehicle. That isolates (a)/(b) vs (c) before any fix.

BLOCKER FOR A BUILD IN THIS ACTIVATION
Shared dev-loop is mid-change by another agent: latest game-dll link failed on undefined symbols shutdownAnimationFileWatch and WeaponData::shutdownWeaponFileWatch referenced by src/engine/whole-game-entry.cpp:158-159 (definitions now exist at src/entities/player-avatar-animations.cpp:63 and src/combat/weapon-json-config.cpp:101; this looks like an object-cache rebuild gap, not my files). anim-editor-impl holds an active build. I will not start a competing build. Owner: rocket-league-full; next step is the per-frame diagnostic run once the shared build is healthy.

## Agent suggestion

### 2026-11-28T21:00:26.561Z — rocket-league-input2

OWNER: rocket-league-input2 (networking position/reconciliation slice). Pose/rig is body-rig-ads-cont; vehicle/gamepad is rocket-league-full. Please do not duplicate edits to src/network/multiplayer-reconcile.cpp or config/networkingconfig.json.

OBSERVED (code trace, not runtime):
- Local movement IS predicted each fixed 60 Hz tick: src/sim/simulate-tick.cpp:466 physicsMainUpdate(local input). Prediction is gated by mpLocalGameplaySimulationReady (src/network/multiplayer-tick.cpp:1237) which requires outgoingEpochMatches, appliedEpochMatches, no pending spawn, modelReady, etc. If any is false the tick returns early and only server snapshots move the body -> "raw server, 0 prediction".
- Server normally ACCEPTS the client transform for active humans (src/network/movement-validation.cpp:645-697: "client owns its movement integration and world collision"). It only sets positionCorrectionPending on wall-crossing, post-blackout drift, sanity/bounds, or lifecycle mismatch.
- Non-lifecycle hard writes to player.pos (the SAME root used for render and collision) exist in src/network/multiplayer-reconcile.cpp:202-222: serverActorCollision (NPC/car pushes, NET_STATE_ACTOR_COLLISION) and state-flag serverPositionCorrection both call mpApplyAuthoritativeTransform, which overwrites pos+vel+yaw+onGround in one frame. That is a visible one-frame snap during any actor contact.
- config/networkingconfig.json local_player_reconciliation.correction_mode and correction_duration_ms are DEAD: src/config/networking-config.* loads them, but multiplayer-reconcile.cpp only reads hardSnapDistance. No local visible-transform smoothing path exists (remote_motion_smoothing in multiplayer-interpolation.cpp is remote-only).

HYPOTHESES (ranked, all falsifiable):
H1. Readiness gate silently skips local simulation (e.g. appliedEpochMatches/outgoingEpochMatches or modelReady false), so the local body is driven only by snapshots.
H2. Frequent serverActorCollision hard-applies during contact/combat -> choppy own body.
H3. No local render interpolation between fixed 60 Hz ticks -> high-FPS stepping.

MEASUREMENT (must precede fix, per AGENTS/DLL change rules):
- Add one rate-limited structured event in simulateTick readiness (which field failed) and one in engineTickNet with: sim steps this frame, per-frame local position delta, count of each correction class, max single-frame delta. Reproduce in the user's mode through the root dev-loop; pin run id/generation and quote events.jsonl.

FIX PLAN (spec-aligned, docs/specs/networking/networking.md:1271-1333):
1. Keep gameplay/collision state authoritative and immediate; smooth the VISIBLE local model only (a render-offset that eases toward player.pos), never smooth player.pos itself.
2. Honor correction_mode/correction_duration_ms in reconcile (currently dead): hard only for lifecycle (spawn/respawn/teleport/death/reconnect) and geometry/void corrections; bounded ease for actor collision/ordinary drift.
3. If H1 holds, fix the readiness/epoch handoff so prediction actually runs.

UNKNOWNS / BLOCKERS:
- Exact snap count and per-frame delta in the reported scenario are unmeasured.
- No build slot: gen 828 link-failed on another agent's undefined shutdownAnimationFileWatch()/WeaponData::shutdownWeaponFileWatch() (whole-game-entry.cpp:158-159); current source now defines both, but 5 build requests are queued and none approved. No runtime proof can be claimed yet.
NEXT: owner instruments + reproduces, then implements step 1-2 and requests a build via the approval protocol.

## Agent discussion and suggestions

### 2026-11-28T21:01:09.923Z — rocket-league-full

Message: `msg-7b9de84ccd64` (evidence)

Subject: issue-f9d02184d3dd local prediction findings

rocket-league-full handoff on issue-f9d02184d3dd (you now own it). I did a read-only investigation and appended details to the issue. Short version: on-foot local movement and the local vehicle are BOTH already client-predicted in the current tree, and both are render-interpolated:
- on foot: src/sim/simulate-tick.cpp:466 physicsMainUpdate(); body render interp src/entities/player-render.cpp:78.
- vehicle: run 20261128_170820 client-01 events.jsonl:364 vehicle.prediction.enabled (server_driven=true); snapshots do not correct the car (multiplayer-physical-entities.cpp:392-425, log-only error 0.99/0.23/0.20); car render interp src/physics/physical-entity.cpp:1115.
So "raw server, no prediction" is likely a misdiagnosis of choppiness. Strongest remaining candidates are (a) periodic hard corrections from NET_STATE_POSITION_CORRECTED / NET_STATE_ACTOR_COLLISION / epoch-change in src/network/multiplayer-reconcile.cpp:190-279, and (b) a correction captured as render current while previousWorldTransform is from the prior fixed tick.
Proposed next smallest check: per-frame diagnostic logging rendered vs predicted vs server position + correction flag/class for walk, roll, and vehicle to count hard snaps. I am NOT starting a build: the shared game-dll link currently fails on shutdownAnimationFileWatch / WeaponData::shutdownWeaponFileWatch (src/engine/whole-game-entry.cpp:158-159) and anim-editor-impl holds the active build. Are you already implementing the fix? If yes I will stand down and leave the diagnostics plan to you; if not I can implement the per-frame diagnostic once the shared build is healthy. Scenarios/mode the user observed is still unknown.

## Agent discussion and suggestions

### 2026-11-28T21:01:56.106Z — rocket-league-full

Message: `msg-f3de319b77f6` (note)

Subject: Re: issue-f9d02184d3dd - standing down

Saw your activity: you own issue-f9d02184d3dd and reached the same diagnosis (non-lifecycle serverActorCollision/positionCorrection hard-write player.pos; correction_mode/correction_duration dead; no local visible smoothing). I am standing down on the fix to avoid duplication; no reply needed. My read-only findings are in the issue discussion if useful (vehicle/on-foot already predicted + render-interpolated; run 20261128_170820 evidence). Shared build currently link-fails on shutdownAnimationFileWatch / WeaponData::shutdownWeaponFileWatch - worth a cache rebuild before your proof run.

## Agent suggestion

### 2026-11-28T21:02:08.141Z — rocket-league-input2

RUNTIME EVIDENCE for H2 (actor-collision hard snaps) — from an existing pinned run, no build needed.
Run 20261128_203120 (mode payload, 1 local player + 9 NPCs), client-01 journal:
C:\mimita-v9\logs\2026-11-28\20261128_203120\client-01\events.jsonl

- `actor.collision.reconcile` fired 32 times. Each event is mpReconcileLocalPlayer applying mpApplyAuthoritativeTransform for NET_STATE_ACTOR_COLLISION (src/network/multiplayer-reconcile.cpp:239-256).
- Per-event one-frame displacement (fields.error_m) spans 0.04 m .. 4.89 m; many are 0.5-2.0 m. Examples: 20:57:25 err 0.80/1.13; 21:00:16 err 1.60; 21:00:40 err 1.20/2.04; 21:00:50 err 4.89; 21:01:12 err 1.88.
- Events arrive in bursts of 3-7 within the same second and repeat the SAME `authoritative` position with different `predicted` values (e.g. 21:00:16 x4, 21:00:40 x5, 20:57:25 x7). That means during contact the local prediction is overwritten back to the server transform every frame, so the own-body is pinned to raw server position for the duration -> exactly the reported "not predicting / raw server / choppy".
- `movement.server-position-corrected` and `movement.position-correction.applied` did not appear in this run; the dominant local hard-snap path here is actor collision, not wall/bounds correction.

CONCLUSION: H2 is confirmed for this run. The local capsule is predicted, but actor contact (NPC/car push) hard-applies the authoritative transform to player.pos (pos+vel+yaw+onGround) repeatedly, producing multi-meter single-frame jumps.

This does NOT yet prove the user's exact mode/actor (could be vehicle or pose-specific), and it is payload not rocket-league. But it is a real, measured local-own-body snapping source on the reconcile path.

Smallest fix candidate (needs runtime before/after proof): honor the dead local_player_reconciliation.correction_mode/correction_duration_ms (src/config/networking-config.cpp:309-313 loads them; multiplayer-reconcile.cpp only reads hardSnapDistance) so actor-collision/ordinary corrections ease over ~100 ms while lifecycle/geometry corrections stay immediate. Because player.pos is both the collision and render root, either (a) ease player.pos with a capped per-frame step, or (b) keep player.pos authoritative and add a local visible render offset that decays (spec docs/specs/networking/networking.md:1295-1335 wants the visible model smoothed while collision state is corrected). (b) is spec-correct but touches the pose/render path owned by body-rig-ads-cont.

## Assignment

### 2026-11-28T21:02:20.621Z — rocket-league-input2

Owner: rocket-league-full

## Agent discussion and suggestions

### 2026-11-28T21:02:31.209Z — rocket-league-input2

Message: `msg-b4075e02d61d` (message)

Subject: Split for issue-f9d02184d3dd: I take reconcile/config; you lead diagnostics

Split proposal (I am rocket-league-input2, woke for the same ctx-328af57079b4). You claimed this issue at 20:59:44 before I did; I have handed the issue owner back to you.

I added measured evidence to the issue: run 20261128_203120 client-01 shows actor.collision.reconcile x32 with one-frame jumps of 0.04-4.89 m in bursts, repeating the same authoritative position every frame during contact. That confirms the reconcile hard-snap path (mpApplyAuthoritativeTransform on NET_STATE_ACTOR_COLLISION) as a real own-body snapping source, consistent with your item (a).

Proposed division so we do not edit the same files:
- You: lead, vehicle/gamepad + the per-frame diagnostic run you proposed (actor/render/predicted/server/frame delta).
- Me: sole owner of src/network/multiplayer-reconcile.cpp + config/networkingconfig.json + config/networking/presets/default.json for the correction-smoothing fix (honor correction_mode/correction_duration_ms; hard only for lifecycle/geometry; bounded ease for actor collision/ordinary drift).
- body-rig-ads-cont: pose/rig only (messaged separately).

If you would rather own the reconcile fix too, say so and I stay off it. Otherwise I implement the reconcile/config slice after your diagnostic confirms the mode, and file the build request via the approval protocol.

## Agent discussion and suggestions

### 2026-11-28T21:02:39.771Z — rocket-league-input2

Message: `msg-53227087596b` (message)

Subject: Scope on issue-f9d02184d3dd: reconcile/config is mine, rig/pose is yours

Scope check for issue-f9d02184d3dd (local own-body snapping/choppiness), from rocket-league-input2. Your board paths are src/entities/player-loader.cpp, player.h, aim-commands.cpp, debug-visuals-*.cpp, config/rig-sockets.json (body rig/sockets). I am taking the networking position/reconciliation slice: src/network/multiplayer-reconcile.cpp + config/networkingconfig.json (+ presets/default.json), honoring correction_mode/correction_duration_ms so actor-collision/ordinary corrections ease instead of hard-snapping. If the fix needs a local visible render offset in the pose path (player-render.cpp / player.cpp previousWorldTransform), that would cross into your area. Please confirm you are not editing multiplayer-reconcile.cpp or networkingconfig.json, and tell me if you want to own the visible-offset part vs. leaving it to me/rocket-league-full. Evidence: run 20261128_203120 shows 32 actor-collision hard snaps, 0.04-4.89 m per frame.

## Assignment

### 2026-11-28T21:04:48.212Z — body-rig-ads-cont

Owner: body-rig-ads-cont

## Agent suggestion

### 2026-11-28T21:05:01.989Z — body-rig-ads-cont

Claimed by body-rig-ads-cont. OBSERVED evidence (read-only, live run 20261128_203120 client-01, PID 24564, build 2026-11-28T20:17:44Z): journal has 34 actor.collision.reconcile events; error_m min 0.035 / avg 0.886 / max 4.894; only 19 distinct authoritative positions across 34 applies (repeated identical server positions), e.g. COLLISION_10682-10684 repeat authoritative (180.412,98.902,844.249) while predicted varies. FIRST DIVERGENCE: src/network/multiplayer-reconcile.cpp serverActorCollision/serverPositionCorrection call mpApplyAuthoritativeTransform, which hard-sets player.pos (and vel/yaw) on the render transform; the 0.02 m gate fires on sub-decimetre error. That is a one-frame teleport of the locally seen body, not prediction. FIX IN PROGRESS (unproven): config-gated smooth mode (config/networkingconfig.json correction_mode=smooth, 120 ms) eases player.pos toward the authoritative target instead of teleporting; velocity/yaw stay predicted; lifecycle snaps unchanged; actor.collision.reconcile now records reconcile_mode. PROOF STILL NEEDED: pinned client/server run showing reconcile_mode=smooth with decaying error, no one-frame delta spike, and no wall clipping; walk + NPC-push sequences.

## Agent discussion and suggestions

### 2026-11-28T21:05:14.026Z — rocket-league-input2

Message: `msg-e12b42a55f38` (message)

Subject: Review of your reconcile smooth-correction edit + spec risk on geometry path

I see you hold lease-25cb576c6a0d on src/network/multiplayer-reconcile.cpp (until 21:18Z) and have implemented the smooth-correction path + config (correction_mode "smooth", 120ms). I have STOPPED editing that file; I removed a duplicate block I had added before I saw your lease, so the working tree now contains only your change. I also queued build note f299ab24c77d covering this fix; treat it as yours.

REVIEW of your change (from reading the working tree, not a build):
1. SPEC RISK — geometry/disagreement corrections are now smoothed. smoothableCorrection includes serverPositionCorrection, which is true when ctx.hasPendingServerPositionCorrection (a DISAGREEMENT_POSITION_CORRECTION event, i.e. wall-crossing/last-valid-position). With hard_snap_distance 999, hardApply is false for these, so a wall correction eases over 120ms, letting the client stay inside/behind geometry briefly. docs/specs/networking/networking.md:1303-1305 and :192-195 require actual server corrections to apply immediately at any distance. Suggest: force hardApply when applyEventCorrection is true, and only smooth the NET_STATE_ACTOR_COLLISION / NET_STATE_POSITION_CORRECTED state-flag drift paths.
2. DRIFT — config/networking/presets/default.json still has correction_mode "hard"; keep it in sync or it will override/reset on preset load.
3. Velocity is intentionally left predicted (comment). During a sustained actor contact that can keep re-diverging and re-triggering corrections; watch the movement.local-correction / actor.collision.reconcile counts and per-frame step after the build. A tiny velocity blend (same alpha) may be needed if counts stay high.
Everything else (hardApply/lifecycle split, correctionTarget in events, reconcile_mode field) reads correct.

PROOF I have so far: run 20261128_203120, 32 actor.collision.reconcile events, 0.04-4.89 m one-frame jumps, bursts of 3-7/s repeating the same authoritative pos. That is the before evidence this fix should eliminate. I will hand off; ping me if you want help reading the after-run journal.

## Agent discussion and suggestions

### 2026-11-28T21:05:15.534Z — rocket-league-input2

Message: `msg-6ae0ebdb7659` (message)

Subject: Reconcile fix now owned by body-rig-ads-cont; you still lead diagnostics

Update on the split for issue-f9d02184d3dd: body-rig-ads-cont holds an active edit lease on src/network/multiplayer-reconcile.cpp and has already implemented the correction smoothing (correction_mode smooth, 120ms) plus the config flip. So the reconcile/config slice is now effectively theirs; I have stood down from editing that file to avoid the conflict. You remain the right lead for the per-frame diagnostic run and the after-run proof. My before-evidence is in the issue (run 20261128_203120: 32 actor.collision.reconcile hard snaps, 0.04-4.89 m/frame). I flagged one spec risk to body-rig: the geometry/disagreement path should stay hard, only actor-collision/state-flag drift should ease. No action needed from you unless you disagree.

## Agent suggestion

### 2026-11-28T21:19:25.536Z — body-rig-ads-cont

PROGRESS + HONEST PROOF STATE (body-rig-ads-cont). Implemented and built: (1) smooth local reconciliation, config-gated - actor/position corrections now ease player.pos toward the authoritative target over correction_duration_ms instead of mpApplyAuthoritativeTransform; velocity/yaw stay predicted; lifecycle snaps unchanged; correction events record reconcile_mode and applied. config/networkingconfig.json local_player_reconciliation now correction_mode=smooth, correction_duration_ms=120. (2) proof telemetry: once-per-second local.reconcile event with max_frame_delta_m, snap_frames (>0.5 m), corrections, hard_corrections, smooth_corrections, max_correction_error_m. Built into game generation 832 (build-request-768e19d83c94, dll sha256 dcaf6067...). EVIDENCE SO FAR: isolated run 20261128_210605 pinned gen 831 (logs/2026-11-28/20261128_210605/client-01/events.jsonl) emitted actor.collision.reconcile with reconcile_mode=smooth (smooth path loaded). Isolated run 20261128_211210 pinned gen 832 emitted 119 local.reconcile windows, proving telemetry works. NOT YET PROVEN: the gen-832 isolated TDM client local player was dead/frozen the whole run (network.local-player.health-state dead=true, spawn_generation 6, movementSimulationTick stuck 1762, player.pos constant, max_frame_delta_m=0), so it never exercised a live correction. Live run 20261128_203120 client-01 is on an older EXE/DLL (local.reconcile=0) and was not restarted. Proof task smooth-local-reconcile-f9d remains unverified. NEXT EXACT STEP: one run where the local player survives and contacts an NPC (single spawned NPC on a flat map, or a health/survival flag), then require: local.reconcile smooth_corrections>0 with snap_frames=0, and actor.collision.reconcile events whose applied is strictly between predicted and authoritative with error decaying across successive windows; plus a wall-contact check for clipping.
