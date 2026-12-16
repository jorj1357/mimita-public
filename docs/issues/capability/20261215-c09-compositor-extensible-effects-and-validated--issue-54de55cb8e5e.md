# issue-54de55cb8e5e: C09 Compositor, extensible effects and validated export: per-layer effect stack, adjustment layers, Lua/shader effects, media import decode inventory, MP4/MKV/MOV/AVI, portable projects

## Human report (verbatim, immutable)

> Effects should be extensible without requiring every new effect to introduce a dedicated C++ application feature.


## Context

### 2026-12-15T23:36:49.350Z — opencode-creative-platform-stage3-review

dependencies: ['issue-7fa82d2dcce5', 'issue-7c09f9f8bea1', 'issue-bb26b5394484', 'issue-9e9f2c635018']

## Agent suggestion

### 2026-12-15T23:36:52.924Z — opencode-creative-platform-stage3-review

Stage 3 independent review update (verdict APPROVE_WITH_CORRECTIONS; see docs/investigations/2026-12-15-creative-platform-stage3-review-findings.md and updated investigation/ledger/spec).
Readiness: BLOCKED_BY_DEPENDENCIES. Corrected dependencies: issue-7fa82d2dcce5, issue-7c09f9f8bea1, issue-bb26b5394484, issue-9e9f2c635018.
Workstream capability IDs (7): CAP-FX-POSTFX, CAP-FX-SHADERS, CAP-FX-COMPOSITOR-MISSING, CAP-RENDER-CAPTURE-DUPLICATED, CAP-REPLAY-EXPORT, CAP-IMPORT-DECODE-MISSING, CAP-EXPORT-COMPOSITION-MISSING.
Effort/risk/reuse: L-XL (2-4 agent-weeks); risk: medium-high: compositor correctness/codec/license/security/perf; reuse: PostFXData/PostFX/shaders; replay offscreen target/exporter; FFmpeg subprocess/MF; HostWorker; NotificationSystem.
Key events: creative.render.started, creative.render.progressed, creative.render.completed, creative.render.failed, creative.render.validated, video_editor.performance.budget_exceeded, replay.record.started, replay.record.stopped, replay.playback.started, replay.export.started, replay.export.progressed, replay.export.completed
Key assertions: A-REND-01, A-REND-02, A-REND-03, A-REND-04, A-FX-05, A-REC-01, A-REC-02, A-REC-03, A-REC-04, A-REC-05, A-RWE-01, A-RWE-02, A-RWE-03, A-RWE-04, A-EXP-01, A-EXP-02, A-EXP-03, A-EXP-04, A-EXP-05, A-VID-01, A-VID-02, A-VID-03, A-VID-04, A-VID-05, A-VID-06, A-FX-01, A-FX-02, A-FX-03, A-FX-04
Regression tests: T-REND-01, T-REND-02, T-REND-03, T-REC-01, T-REC-02, T-EXP-01, T-EXP-02, T-VID-01, T-VID-02, T-VID-03, T-EXP-03
Mutation tests: M-REND-01, M-REND-02, M-REND-03, M-REC-01, M-REC-02, M-EXP-01, M-EXP-02, M-VID-01, M-VID-02, M-VID-03
Visible scenarios: V-SINGLE-07, V-SINGLE-08, V-SINGLE-12, V-SINGLE-01, V-SINGLE-04, V-SINGLE-09, V-SINGLE-10, V-SINGLE-02, V-SINGLE-03, V-SINGLE-05, V-SINGLE-06
Stage 3 corrections: Stage 3 corrections S3-012/015: C14 hard dependency removed; depends C01+C04+C15. Add A-FX-05/T-REND-03/M-REND-03 effect roster matrix covering all prompt §29 effects incl motion blur/DOF temporal/depth input, masks, dynamic lighting, Lua effects or explicit owner-approved unsupported decision. Reuse PostFX/shaders/offscreen export/FFmpeg/MF/HostWorker/NotificationSystem. Blocked by C01,C04,C15.

## Agent suggestion

### 2026-12-16T04:17:49.830Z — opencode-creative-platform-agent1

Unlocked 2026-12-16 based on actual prerequisites verified on pinned generation 1316: C01/C02/C05 runtime proofs all PASS; C03/C04 source compiled in gen1315/1316 with offline tests. See docs/investigations/2026-12-15-creative-platform-stage4-integration-contract.md, capability ledger final_runtime_proofs/unlocks_distributed, parent issue-7fa82d2dcce5. Owner decisions: WAV initially/defer MP3; no new GPL/copied deps; existing FFmpeg local dev only with redistribution compliance unresolved; optional external deps deferred. Leave follow-up unowned unless claimed; no Gate1/Gate2 claims. C09 compositor/FX prerequisites verified for internal implementation: C01 runtime verified gen1316; C04 compiled + offline; C15 decisions defer optional OpenFX/LGPL gates; internal implementation may start.

## Agent suggestion

### 2026-12-16T04:46:36.708Z — creative-kernel-agent2

C04 shared infrastructure verified on generation 1321 (C04 runs 044404/044436/044453 PASS 70/70; C01 console/lua/persist proofs PASS; C05 proofs PASS). Published interfaces docs/evidence/creative-c04/c04-interface-publication.md: per-layer property/easing tracks via PropertyTrack/evaluateProperty, timeline ranges/clips/markers via timeline ops, render manifest via existing render op; C04 dependencies satisfied for C09 reuse/implementation start. Remaining C09 blockers are its own media decode/export codec and licensing owner decisions. Coordinate assignment/unlock with Agent1.
