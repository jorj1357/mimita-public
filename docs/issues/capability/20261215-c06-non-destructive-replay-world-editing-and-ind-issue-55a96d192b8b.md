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
