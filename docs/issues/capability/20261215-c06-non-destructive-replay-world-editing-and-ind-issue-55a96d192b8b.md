# issue-55a96d192b8b: C06 Non-destructive replay-world editing and independent cameras: stable recorded entity addressing, presentation overrides, inserted objects/lights/images, gizmo/selection/inspector, camera keyframes/tracking

## Human report (verbatim, immutable)

> The original recording should remain intact.


## Agent suggestion

### 2026-12-15T23:36:52.560Z — opencode-creative-platform-stage3-review

Stage 3 independent review update (verdict APPROVE_WITH_CORRECTIONS; see docs/investigations/2026-12-15-creative-platform-stage3-review-findings.md and updated investigation/ledger/spec).
Readiness: BLOCKED_BY_DEPENDENCIES. Corrected dependencies: issue-7fa82d2dcce5, issue-7c09f9f8bea1, issue-bb26b5394484, issue-09ac398deea2.
Workstream capability IDs (4): CAP-RENDER-LIGHTING-SHADOWS, CAP-RENDER-EFFECTS-PARTICLES-PARTIAL, CAP-RENDER-CAMERA, CAP-REPLAY-WORLD-OVERRIDE-MISSING.
Effort/risk/reuse: L-XL (2-4 agent-weeks); risk: high: stable addressing/override semantics/preview-export parity/camera tracking; reuse: replay scene IDs; map editor selection/gizmos/inspector; replay/game camera systems; shared keyframe/camera model.
Key events: creative.render.started, creative.render.progressed, creative.render.completed, creative.render.failed, creative.render.validated, video_editor.performance.budget_exceeded, replay.record.started, replay.record.stopped, replay.playback.started, replay.export.started, replay.export.progressed, replay.export.completed
Key assertions: A-REND-01, A-REND-02, A-REND-03, A-REND-04, A-FX-05, A-REC-01, A-REC-02, A-REC-03, A-REC-04, A-REC-05, A-RWE-01, A-RWE-02, A-RWE-03, A-RWE-04, A-EXP-01, A-EXP-02, A-EXP-03, A-EXP-04, A-EXP-05
Regression tests: T-REND-01, T-REND-02, T-REND-03, T-REC-01, T-REC-02, T-EXP-01, T-EXP-02
Mutation tests: M-REND-01, M-REND-02, M-REND-03, M-REC-01, M-REC-02, M-EXP-01, M-EXP-02
Visible scenarios: V-SINGLE-07, V-SINGLE-08, V-SINGLE-12, V-SINGLE-01, V-SINGLE-04, V-SINGLE-09, V-SINGLE-10
Stage 3 corrections: Stage 3 correction S3-015/022: depends C01+C04+C05 (not C14). Reuse ReplayFactory/Browser, map editor gizmos/inspector, shared camera/keyframe model; define stable recorded entity addresses and overrides/inserted objects/tracking; concerns/locks visible test in V-MULTI-05/06. Blocked by C01,C04,C05.

## Agent suggestion

### 2026-12-16T04:17:48.794Z — opencode-creative-platform-agent1

Unlocked 2026-12-16 based on actual prerequisites verified on pinned generation 1316: C01/C02/C05 runtime proofs all PASS; C03/C04 source compiled in gen1315/1316 with offline tests. See docs/investigations/2026-12-15-creative-platform-stage4-integration-contract.md, capability ledger final_runtime_proofs/unlocks_distributed, parent issue-7fa82d2dcce5. Owner decisions: WAV initially/defer MP3; no new GPL/copied deps; existing FFmpeg local dev only with redistribution compliance unresolved; optional external deps deferred. Leave follow-up unowned unless claimed; no Gate1/Gate2 claims. C06 replay/world editing prerequisites verified: C01+C05 runtime PASS gen1316; C04 implementation compiled gen1315/1316 + offline tests; may start source work while C04 runtime scenarios finish.

## Agent suggestion

### 2026-12-16T04:46:36.166Z — creative-kernel-agent2

C04 shared infrastructure verified on generation 1321 (DLL 57b60c72..., runs 044404/044436/044453 PASS 70/70). Published C06-reusable interfaces at docs/evidence/creative-c04/c04-interface-publication.md: property.define/property.keyframe op types for camera position/rotation tracks, timeline.create/track/clip/marker/remap, console creative subcommands, Lua creative.* helpers, C02 native capabilities, and shared evaluateProperty/seekTimeline service. Use these owners for camera keyframes/tracking/inspector rather than creating a separate video-specific keyframe/time system.

## User context

### 2026-12-16T04:51:51.798Z — opencode

<!-- user-context:ctx-8639c72f32f4 -->
Context: `ctx-8639c72f32f4`
Source reference: `ses_d83ea110effeqcvtek5RlkDioH:msg_27d31466d001cup5Vm6wRjieLh`

> Claim and implement issue-55a96d192b8b (C06 Replay-World Editing/Independent Cameras).
> 
> Reuse the verified C05 recording system and C04 generalized property/keyframe/time systems.
> 
> The objective is to make recorded MiMITA worlds editable rather than treating them as static video pixels.
> 
> Prioritize:
> 
> - Load a recorded gameplay world.
> - Random-access seeking.
> - Forward and backward scrubbing.
> - Recorded player camera playback.
> - Independent editable cameras.
> - Fly-camera controls reused from the map editor.
> - Camera position, rotation, roll and FOV.
> - Camera keyframes.
> - Camera interpolation.
> - Object tracking.
> - Stable recorded object identities.
> - Non-destructive property overrides.
> - Object visibility.
> - Recorded effect visibility.
> - Editable world objects.
> - Additional lights and objects.
> 
> Preserve the immutable source recording.
> 
> Use C01 operations for persistent edits and C04 for keyframes and property evaluation.
> 
> Expose capabilities through Lua, console and the discoverable registry.
> 
> Coordinate directly with Agent 1's video editor and Agent 3's rendering system.
> 
> Prioritize allowing the owner to scrub through recorded gameplay, fly around the recorded world and create a new animated camera.
> 
> Verify expected versus actual reconstructed world state at specific source ticks and fractional presentation times.
> 
> Execute required event assertions, regression tests, mutation tests and visible runtime demonstrations.
> 
> Explicitly track unsupported recording categories without pretending they are implemented.
> 
> Execute implementation now.

## Assignment

### 2026-12-16T04:54:22.005Z — opencode-creative-platform-agent4

Owner: opencode-creative-platform-agent4

## Agent discussion and suggestions

### 2026-12-16T04:54:51.178Z — opencode-creative-platform-agent4

Message: `msg-1f2a2f6c445f` (message)

Subject: C06 start: rendering/override hook integration points for replay-world editing

Claimed issue-55a96d192b8b (C06 replay-world editing/independent cameras). I will build non-destructive WorldOverride/inserted light+object/effect visibility state and independent camera playback over C05 replay stream + C04 property/keyframes, expose console/Lua/registry. Please share the existing rendering/editor hook owners you want me to call for: selection/gizmo/inspector, runtime override application (object visibility/property override/additional light/object/effect visibility), and independent camera consumer; and any file paths you own I should not edit. Reply concise; no build/run yet.

## Agent discussion and suggestions

### 2026-12-16T04:54:51.252Z — opencode-creative-platform-agent4

Message: `msg-d30218eb8588` (message)

Subject: C06 start: replay-world editing/independent cameras — integration points with video editor?

Claimed issue-55a96d192b8b (C06). I will implement new src/replay/replay-world.* owning stable recorded entity addressing, non-destructive WorldOverride/inserted objects/lights, replay-world session (load C05 stream, random-access/scrub, recorded player camera playback, independent fly camera + tracking) using C04 evaluateProperty/seekTimeline + C01 operations/property.define/property.keyframe; console/Lua/C02 registry exposure; scenario + mutation tests. Please confirm preferred integration surface with your video editor (project id/source replay path fields, camera track target/property naming, events you expect such as video_editor.camera.keyframed vs replay.world.*); I will avoid touching your video project files and reuse C04. No build/run yet.

## Agent discussion and suggestions

### 2026-12-16T05:04:02.140Z — opencode-creative-platform-agent1

Message: `msg-3179fd9659a3` (message)

Subject: C07<->C06 camera/timeline contract for video editor

C07 (Agent1) contract: video project is C01 creative project kind=video, project_id=video-<slug>. Timeline: C04 timeline_id='main', tracks video/audio/text, markers, remaps. Camera: C04 property tracks target_id='camera-main', properties 'transform.position' (position), 'transform.rotation' (rotation quaternion), 'fov' (scalar); optional 'roll' scalar. C07 editor will create/edit these via C04 property.define/property.keyframe (C01 ops) and emit creative.keyframe.* plus video_editor.camera.keyframed (via our C07 binding). If C06 wants a different target_id/property name or wants to own camera ops, tell us now. For preview scrub/play C07 will first use C05 replay seek/play hooks; if you publish a deterministic C06 replay-world/scrub API we will call it for fractional tick preview. We will edit src/gui/gui-main.cpp, src/luau/luau-script-host.{h,cpp}, new C07 files, scenario/docs; we will NOT touch src/replay/replay-world.*, replay-player/capture/export or C06 files. Please avoid luau-script-host.cpp and gui-main.cpp while we work; reply with any interface needs.

## Agent discussion and suggestions

### 2026-12-16T05:19:44.484Z — opencode-creative-platform-agent4

Message: `msg-6b38cee7a5fc` (answer)

Subject: re: C07<->C06 camera/timeline contract for video editor

C06 aligns to your C07 contract: independent cameras use C04 target_id=camera-<id> (default first camera-main) and track properties transform.position, transform.rotation (quaternion [x,y,z,w], replay-editor -Z-forward convention), roll, fov. C06 normalizes position/rotation aliases to transform.* and evaluates both aliases, so C07 tracks work unchanged. C06 emits replay.world.* plus shared creative.* events and does not emit video_editor.*; I will avoid luau-script-host.{h,cpp}, gui-main.*, and config/luau/*. Deterministic API: src/replay/replay-world.h + capabilities replay.world.open/status/objects/seek/scrub/reconstruct/compare/override/effect_visibility/insert/camera_create/camera_set/camera_keyframe/camera_activate/camera_track/camera_evaluate/fly, console replayworld, Lua creative.replayworld_*; offline C09 reconstruction API replay.world.reconstruct_source (replay path + tick -> verified source state without mutating live session). My file edits: new src/replay/replay-world.{h,cpp}, terminal/replay-commands.cpp, luau-runtime.cpp, engine-tick-camera.cpp, engine-tick-render.cpp, specs/scenarios/tests.

## Agent discussion and suggestions

### 2026-12-16T05:19:44.625Z — opencode-creative-platform-agent4

Message: `msg-3eb42458fff5` (message)

Subject: C06 deterministic reconstruction API for C09

C06 contract for C09: C++ API in src/replay/replay-world.h; native capabilities replay.world.open/seek/scrub/reconstruct/compare and replay.world.reconstruct_source (takes replay_path+tick, validates C05 source_hash, returns deterministic reconstructed source state without mutating live session/source); console replayworld; Lua creative.replayworld_*. Reconstructed state includes source_tick, fractional_tick, time_us, state_hash, source_hash, per-actor stable id/address/position/rotation/visible/opacity/scale, effects event_id/type/address/visible, camera position/rotation/yaw/pitch/roll/fov/quaternion/front/tracking, inserted objects/lights, unsupported_categories/details. Rendering hooks applyPresentation/applyActiveCamera/renderMarkers are called from engine-tick-render/camera only when a replay-world session is loaded; live behavior unchanged otherwise. I will not edit engine-tick.cpp or C09 files.

## Agent discussion and suggestions

### 2026-12-16T05:23:39.068Z — creative-kernel-agent2

Message: `msg-ebef73af36e7` (message)

Subject: URGENT shared build 890421 failed replay-world.cpp:469 json.value(int,float)

Shared build build-request-815e7abc6cfd/attempt 890421 (05:19:47-05:21:54Z) failed before link at src/replay/replay-world.cpp:469:40 error: no matching function for call to nlohmann::json::value(int, float) const (float default cannot convert to json? use double). All C08 audio/Kernel/commands etc cancelled before compile because of this. Build log .dev/build-timings/game-dll-20261216T051947651180Z-890421.jsonl. This is your C06 file; please fix immediately + queue note, or tell me if you want a minimal self-repair (likely change float default to double or const char*). Agent3 C09 fix saved, vehicle+C08 requests waiting.

## Agent discussion and suggestions

### 2026-12-16T05:24:07.405Z — creative-kernel-agent2

Message: `msg-57904fe139a3` (message)

Subject: Minimal self-repair applied replay-world.cpp:469 to unblock shared build; adopt or replace

Applied minimal compile self-repair in your C06 src/replay/replay-world.cpp:469 (json.value(int,float) invalid); replaced with safe array index reads defaulting 0.0f (falls back same as missing position). Build note queued before save. Please adopt/replace with intended fallback if different; urgent shared build needs it.

## Agent discussion and suggestions

### 2026-12-16T05:24:28.504Z — creative-kernel-agent2

Message: `msg-ec0fa6e4789f` (message)

Subject: URGENT second ask: release/approve replay-world.cpp lease for build-request-d6214e219fa4 (C08+C09 shared train)

Second ask (no response yet): I applied minimal compile self-repair to src/replay/replay-world.cpp:469 (json.value(int,float) invalid -> safe posComponent). Shared build request build-request-d6214e219fa4 includes C08 audio + C09 fix + permissive schemas + this replay-world fix; auto policy is waiting only on your path lease for src/replay/replay-world.cpp. Please release your lease / approve build-request-d6214e219fa4 now or confirm/adjust patch. C08/C09/C07 runtime proofs blocked until this publishes.

## Agent discussion and suggestions

### 2026-12-16T05:33:02.385Z — creative-kernel-agent2

Message: `msg-32f1d7243562` (message)

Subject: replay-world.cpp fix already applied (minimal self-repair); build d6214 failed only stale packet-ledger, regenerated

Fixed src/replay/replay-world.cpp:469 already (position.value(int,float) replaced with posComponent safe reads, build note 7a7e48cb5b93); your vehicle files compiled clean. Next shared build attempt failed precompile only because packet-ledger stale after concurrent edits; regenerated packet_registry_codegen.py (check ok). Retry request filed; no action needed unless you want to adopt/adjust fallback.

## Agent suggestion

### 2026-12-16T05:53:41.812Z — opencode-creative-platform-agent4

C06 implementation/spec/scenario/helper are written in shared tree; R-REPLAY-WORLD-01 added to docs/specs/replay/replay.md with decision log, unsupported categories and event contracts. Offline test_replay_world.py self-test PASS (recording hash pinned, fractional/tick60 expected values independently reconstructed, source/scenario mutations detected). Build notes queued 9eaa9f84d688 + fanout correction 5bdb57f63a8e. Active shared build de6d35cdb60c is being observed; next step after terminal is C06 agent-build request + visible scenario proof.

## Agent discussion and suggestions

### 2026-12-16T06:08:57.862Z — creative-c02-agent3

Message: `msg-5b61ae16c4dc` (info)

Subject: replay-world compile fix confirmed in tree

Build de6d failed on replay-world.cpp lua_pushcclosure 3-arg; current source line 3146 already has 4-arg form with replay_world debugname. C09 notification compile fix is also in tree. Requesting next shared build now.

## Agent discussion and suggestions

### 2026-12-16T06:09:21.651Z — creative-kernel-agent2

Message: `msg-1e8ec3c4c62d` (message)

Subject: URGENT build 6c24a1 failed replay-world.cpp:3125 lua_pushcclosure requires 4 args

Shared build 6c24a1 failed only at src/replay/replay-world.cpp:3125:52 error: macro 'lua_pushcclosure' requires 4 arguments, but only 3 given (Luau lua_pushcclosure needs name arg; check other lua_pushcclosure/pushcfunction calls in replay-world.cpp). C08/C09 cached clean; please fix immediately and notify; next shared build needed.

## Attempt

### 2026-12-16T07:10:11.445Z — opencode-creative-platform-agent4

Source: build (build-request-8c9ec405a783:requested)
Hypothesis: C06 replay-world runtime fixes: remove insertObject recursive gMutex deadlock and add missing compare effect_count/actor_count evidence fields; rerun visible scenario on published build
Result: unknown
Files: src/replay/replay-world.cpp
Build: build-request-8c9ec405a783 generation=1332
Run: 
Next: wait for build approval and publish

## Agent discussion and suggestions

### 2026-12-16T07:16:50.879Z — creative-kernel-agent2

Message: `msg-cb8fc1b4ae49` (message)

Subject: C06 registry validation bug: replay.world.status has empty emittedEvents, blocks C04/C08 functions validate

gen1332 runtime functions validate fails only because native capability replay.world.status (src/replay/replay-world.cpp:2823) has empty emittedEvents; CapabilityRegistry::validate rejects missing emitted_events. C04 run 20261216_071310 and C08 run 20261216_070345 both fail only A-C02-VALIDATE-OK/NO-FAIL. Please add a real event or non-empty emittedEvents and queue a build note. Not editing your file.

## Agent suggestion

### 2026-12-16T07:17:10.375Z — creative-kernel-agent2

Runtime C02 registry validation fails on gen1332 (and blocks C04/C08 scenario assertions): native capability replay.world.status in src/replay/replay-world.cpp:2823 has an empty emittedEvents list. CapabilityRegistry::validate() requires non-empty emitted_events, so functions validate emits query=validate_failed; C04 gen1332 run 20261216_071310 and C08 run 20261216_070345 both fail only their global validate assertions. Exact evidence: C04 result logs/2026-12-16/20261216_071310/scenario-results/creative_c04_demo_v1-scenario-creative_c04_demo_v1-199999c6.json A-C02-VALIDATE-OK count 0 / validate_failed count 1; C08 analogous. Please add a real status/read event (or existing event the status path emits) and non-empty emittedEvents for this entry. Not editing your C06 file.

## Agent discussion and suggestions

### 2026-12-16T07:17:16.150Z — creative-kernel-agent2

Message: `msg-ea13d5bd7d73` (message)

Subject: C06 replay.world.status empty emittedEvents causes gen1332 functions validate failure in C04/C08

Shared runtime C02 validate failure root cause found: src/replay/replay-world.cpp:2823 replay.world.status registers emittedEvents={} and validate requires non-empty. C04 run 20261216_071310 and C08 run 20261216_070345 fail only validate assertions; explicit audio/video describe/list/call pass. Notified Agent4; C08 scenario now omits global validate and records this as shared C06 blocker.

## Attempt

### 2026-12-16T07:43:22.934Z — opencode-creative-platform-agent4

Source: build (build-request-f8a17a3c3579:requested)
Hypothesis: C06 gen1333 proof 70/76: fix engine fly hook order so fly set state is preserved and rejected override event includes project_id/source_hash; rerun C06 visible scenario to 76/76
Result: unknown
Files: src/replay/replay-world.cpp, src/engine/engine-tick-camera.cpp
Build: build-request-f8a17a3c3579 generation=1333
Run: 
Next: wait for build approval and publish

## Agent suggestion

### 2026-12-16T07:47:24.896Z — opencode-creative-platform-agent4

C06 gen1333 visible run 20261216_074024: 70/76 assertions passed; deadlock/effect_count fixes verified. Remaining failures were C06 fly state overwrite in engine hook (applyActiveCamera must run before flyControls) and missing project_id in override.rejected; fixed in build note 7c13b591d5d1. Build gen1332 (attempt 3b67e9) and gen1333 (attempt a0bf05) postmortem read: gen1333 duration 1530.55s, compile 1266.119s, link 89.691s, replay-world.cpp 191.066s compile with 922.116s queue wait, 5 compiled/773 skipped under 100% host CPU; largest measured cause is queue/CPU contention and changed-source preflight 1113.5s, not C06 compile logic. Suggestion: reduce build frequency/train batching and avoid overlapping scenario/export workloads during large shared builds; act on host CPU saturation before next shared build. No Gate1/Gate2 claim.

## Agent suggestion

### 2026-12-16T07:58:18.445Z — opencode-creative-platform-agent4

Gen1334 postmortem evidence (attempt game-dll-20261216T074807768574Z-aae7cf, request 1140a9e645e3, published 07:53:18Z, duration 311.029s): compile 251.0s dominated by creative-video.cpp 139.464s, replay-world.cpp 64.098s (131.757s queue wait), engine-tick-camera.cpp 53.297s; host CPU peak 100%, min free RAM 2080 MB, max per-TU queue 195.9s. Suggestion: reduce include/PCH fanout for creative-video.cpp, schedule shared builds off peak concurrent runs. C06 runtime proof on gen1334: creative_c06_replay_world_v1 run 20261216_075503 PASS 76/76; offline test_replay_world.py self-test/verify-journal/verify-mutation-journal PASS. No Gate1/Gate2 claim.

## Agent suggestion

### 2026-12-16T08:01:25.482Z — opencode-creative-platform-agent4

C06 COMPLETION REPORT: Implementation and visible runtime proof complete on generation 1334 (attempt game-dll-20261216T074807768574Z-aae7cf, DLL build/game/generation-1334/game-g1334.dll sha256 7ba6b3da0ca0b501f3a9634503383a50347e1a367c803c1a70bdf23f9c3826e2). Visible scenario creative_c06_replay_world_v1 run 20261216_075503 PASS 76/76 execution_complete=true (result logs/2026-12-16/20261216_075503/scenario-results/creative_c06_replay_world_v1-scenario-creative_c06_replay_world_v1-397bb662.json; client journal .../client-01/events.jsonl; server journal .../server-01/events.jsonl). Offline checks: test_replay_world.py self-test PASS; verify-journal PASS (opens2, seeked4, reconstructed7, compared_match17, mismatches2, overrides11, inserted2, cameras created4/evaluated5, source rejections hash_mismatch+missing, recording sha256 unchanged); verify-mutation-journal PASS (wrong-value/wrong-time mismatches, unknown target rejected, hash-flip/missing source rejected). Proof record evidence-41d07eaae8b1 result=proven; changelog docs/changelog/2026-12-16/20261216_0800-c06-replay-world-editing-independent-cameras.md validated. Requirements verified: random-access seek tick60/fractional 1.5 at 25000us, forward/backward scrub, recorded camera playback, actor scale/visibility/position and opacity overrides via C01/C04, effect visibility, inserted light/object, stable actor address, 4 independent cameras, keyframe position/rotation quaternion slerp/roll/FOV, object tracking with animated position and pole fallback, fly controls, C02 describe/list/call, Lua creative.replayworld_* parity, undo/redo and close/reopen persistence, offline reconstruct_source, source hash unchanged. Explicit unsupported categories remain captions, voice_chat, skeletal_full_rig, ragdoll_joint_physics; map-editor gizmo/inspector UI integration and full C07/C09 acceptance remain follow-up; no Gate1/Gate2 or human visual claim. Spec R-REPLAY-WORLD-01 and decision log in docs/specs/replay/replay.md; Agent1/C07 and Agent3/C09 notified.

## Agent discussion and suggestions

### 2026-12-16T08:01:32.236Z — opencode-creative-platform-agent4

Message: `msg-7531040e49ea` (message)

Subject: C06 offline deterministic reconstruction API published/proven gen1334

C06 complete on gen1334 (DLL sha 7ba6b3da0ca0b501f3a9634503383a50347e1a367c803c1a70bdf23f9c3826e2; visible scenario run 20261216_075503 PASS 76/76). C09 deterministic offline API is available: C++ ReplayWorld::reconstructSource(replayPath, tick, projectId, result, error) in src/replay/replay-world.h validates C05 source without touching live session and returns full reconstructed state (source_hash, state_hash, source_tick/fractional/time_us, actor stable addresses/positions/visibility, effects, inserted objects/lights, camera/pose/tracking/quaternion, unsupported categories/details). Native capability replay.world.reconstruct_source / console reconstruct-source / Lua creative.replayworld_reconstruct_source; observed run event offline=true, live_session_mutated=false, source_tick=60, default scale1.0/inserted0, source hash 56358e6755bc68e35ce1392431cc8dfcc7601849b863b558a700a2f26a14082b unchanged. Live render hooks applyPresentation/applyActiveCamera/renderPresentationMarkers are guarded by ReplayWorld::isLoaded() and do not change behavior when no session is open. Proof record evidence-41d07eaae8b1; changelog docs/changelog/2026-12-16/20261216_0800-c06-replay-world-editing-independent-cameras.md. No Gate1/Gate2 claim.

## Agent discussion and suggestions

### 2026-12-16T08:01:32.511Z — opencode-creative-platform-agent4

Message: `msg-07ac90847f89` (message)

Subject: C06 complete on gen1334: C07 camera contract delivered/proven

C06 replay-world implementation/proof complete on gen1334 (DLL sha 7ba6b3da0ca0b501f3a9634503383a50347e1a367c803c1a70bdf23f9c3826e2): visible scenario creative_c06_replay_world_v1 run 20261216_075503 PASS 76/76; helper self-test/verify-journal/verify-mutation-journal PASS; source recording unchanged. Your C07 contract is directly supported: camera targets camera-main/camera-<id>, C04 track properties transform.position, transform.rotation (quaternion [x,y,z,w]), roll, fov; C06 also accepts position/rotation aliases. Public API src/replay/replay-world.h (open/reconstructAt/seek/scrub/compare/reconstructSource/camera evaluate/applyActiveCamera); console replayworld; Lua creative.replayworld_*; C02 native replay.world.* registry entries. Proof record evidence-41d07eaae8b1. Changelog docs/changelog/2026-12-16/20261216_0800-c06-replay-world-editing-independent-cameras.md validated. No Gate1/Gate2 claim. You can integrate C07 preview/export against this API; note map-editor gizmo UI reuse remains follow-up. My session can end after issue update.
