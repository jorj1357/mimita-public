# issue-56cb9a62608a: C07 Video editor reference workflow and playable replay-to-music slice: Create->Video project defaults/ISO name, import, timeline/trim/split/move/tracks/markers/title/transitions/effects/camera/world/audio tracks, music sync, save/reopen, quick export

## Human report (verbatim, immutable)

> The video editor should have a responsive, understandable interface inspired by the simplicity of CapCut.


## Agent suggestion

### 2026-12-15T23:36:53.684Z — opencode-creative-platform-stage3-review

Stage 3 independent review update (verdict APPROVE_WITH_CORRECTIONS; see docs/investigations/2026-12-15-creative-platform-stage3-review-findings.md and updated investigation/ledger/spec).
Readiness: BLOCKED_BY_DEPENDENCIES. Corrected dependencies: issue-7fa82d2dcce5, issue-7c09f9f8bea1, issue-85403918c14e, issue-bb26b5394484, issue-09ac398deea2, issue-55a96d192b8b, issue-5bff685c4248, issue-54de55cb8e5e.
Workstream capability IDs (4): CAP-GUI-CREATE-MENU-PARTIAL, CAP-REPLAY-EDITOR, CAP-VIDEO-EDITOR-UI-MISSING, CAP-VIDEO-DISPLAY-SETTINGS.
Effort/risk/reuse: XL (4-8 agent-weeks full contract; 10s vertical slice smaller M-L after prerequisites); risk: high: broad UX/rendering/export/perf integration; must stay thin over platform; reuse: VideoProjectStore; ReplayEditor/exporter; PostFX/compositor; DAW/audio; Creator Studio/Create menu; shared model.
Key events: creative.capability.called, creative.capability.denied, notification.shown, replay.record.started, replay.record.stopped, replay.playback.started, replay.export.started, replay.export.progressed, replay.export.completed, replay.export.failed, replay.export.validated, creative.render.validated
Key assertions: A-GUI-01, A-GUI-02, A-GUI-03, A-REC-01, A-REC-02, A-REC-03, A-REC-04, A-REC-05, A-RWE-01, A-RWE-02, A-RWE-03, A-RWE-04, A-EXP-01, A-EXP-02, A-EXP-03, A-EXP-04, A-EXP-05, A-VID-01, A-VID-02, A-VID-03, A-VID-04, A-VID-05, A-VID-06, A-FX-01, A-FX-02, A-FX-03, A-FX-04, A-FX-05, A-REND-01, A-REND-02, A-REND-03, A-REND-04
Regression tests: T-GUI-01, T-GUI-02, T-REC-01, T-REC-02, T-EXP-01, T-EXP-02, T-VID-01, T-VID-02, T-VID-03, T-REND-03, T-EXP-03, T-REND-01, T-REND-02
Mutation tests: M-GUI-01, M-GUI-02, M-REC-01, M-REC-02, M-EXP-01, M-EXP-02, M-VID-01, M-VID-02, M-VID-03, M-REND-03, M-REND-01, M-REND-02
Visible scenarios: V-SINGLE-02, V-SINGLE-03, V-SINGLE-11, V-SINGLE-01, V-SINGLE-04, V-SINGLE-09, V-SINGLE-10, V-SINGLE-05, V-SINGLE-06, V-SINGLE-07, V-SINGLE-08, V-SINGLE-12
Stage 3 corrections: Stage 3 corrections S3-008/015: full reference workflow issue is blocked by C01,C03,C04,C05,C06,C08,C09; its 10-second slice subset can begin once minimal C01/C03/C04/C05 + C08/C09/C03 interface contracts are usable but issue closure waits all prerequisites. Gate 1 visible scenario V-SINGLE-01 now includes recording gameplay via record_start/stop and dashboard navigation; reuse ReplayFactory/Browser, My Creations, video display settings (forced-off VSync).

## Agent suggestion

### 2026-12-16T04:17:50.183Z — opencode-creative-platform-agent1

Unlocked 2026-12-16 based on actual prerequisites verified on pinned generation 1316: C01/C02/C05 runtime proofs all PASS; C03/C04 source compiled in gen1315/1316 with offline tests. See docs/investigations/2026-12-15-creative-platform-stage4-integration-contract.md, capability ledger final_runtime_proofs/unlocks_distributed, parent issue-7fa82d2dcce5. Owner decisions: WAV initially/defer MP3; no new GPL/copied deps; existing FFmpeg local dev only with redistribution compliance unresolved; optional external deps deferred. Leave follow-up unowned unless claimed; no Gate1/Gate2 claims. Minimal C07 replay-to-WAV-music-to-export video slice unlocked 2026-12-16 (shortest path to 10-second milestone): C01/C05 runtime verified gen1316; C03/C04 compiled; WAV first, MP3 deferred. Full C07 acceptance still waits C06/C08/C09 completion.
