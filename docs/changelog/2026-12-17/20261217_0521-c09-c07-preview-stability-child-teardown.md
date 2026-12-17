// 2026-12-17
# Task

- Task ID: creative-stability-coordinator-c09-c07-stability
- Session ID: session-d43fe808567b
- Owner: creative-stability-coordinator
- Focus: permanently fix provider/export child ACCESS_VIOLATION, replace bounded preview-busy map with latest-request-wins scheduler separate from export, regression/mutation proof, current-generation verification
- Summary: Root-caused the gen-1352 C07 failure (`20261217_004646`, 65/67) to process-exit logging lifetime: the `--export-replay`/provider child returned without `LogManager::shutdown`, so the log-capture thread's `ThreadNameGuard::~ThreadNameGuard` wrote into function-static logging handle hash maps after CRT destruction (PID 26524 `logQuotaMutex` `0x14cc04`; PID 1016 `eventsFileMutex` `0x16bf38`; both `_Hashtable`/`0xffffffffffffffff`). Replaced the capped `gAsyncPreviewRequests`/`preview-busy` map with a dedicated bounded latest-request-wins `PreviewScheduler` (one running + one latest pending, 60 ms coalescing, provider cancellation, obsolete/stale publication guard, bounded snapshots, metrics/status); host pending identity includes timeline/size/edit-epoch, Lua pauses preview while playing and clamps to the video composition duration, and export remains the sole all-frames `runDetached` job. Published gen 1355; unchanged `video_editor_slice_v1` run `20261217_101821` PASS 67/67 with zero crashes/failures; new stress `video_editor_preview_stability_v1` run `20261217_101501` PASS 81/81 with 4 superseded requests discarded during concurrent 240-frame export.
- Status: stability work complete and runtime-proven on generation 1355; human Gate 2 launch/testing still pending; program-wide Gate 1/Gate 2 not claimed
- Date, time, timezone: 2026-12-17T05:21:00-05:00, ISO 8601
- Branch: codex/creative-studio
- Base commit: 8ccb85b0058f1c9bb4abe219739f41c8868579e3
- Final commit: working tree changes at this changelog; no commit created by this session unless later committed separately

# Pre-existing changes

- Shared checkout contained unrelated concurrent/automation changes (`config/analytics.json`, `config/video-settings.json`, `devscripts/blender-ai`, `docs/handoffs/current-development-state.*`, build-request forensics files, and coordinator-appended issue attempt entries). They were preserved and not claimed.
- Recovery baseline files (`docs/investigations/2026-12-16-creative-platform-session-recovery.md`, `session_recovery` ledger block, gen-1352 crash evidence) were preserved; this session extended them with stability follow-up. Gen-1352 FAIL proof remains historical.

# Requested behavior

User (`issue-54de55cb8e5e`, `issue-56cb9a62608a`) asked to claim the remaining stability work and permanently fix: (1) replay/export child ACCESS_VIOLATION with exact root cause using dumps/stacks/lifetimes/reproducible experiments, (2) excessive outstanding preview requests causing preview-busy failures with bounded latest-request-wins scheduling discarding obsolete requests and preventing stale frames under rapid scrubbing. Keep interactive preview scheduling separate from export; export must render every required output frame. Add regression/mutation tests, measure preview latency/queue depth/discards/memory/main-thread responsiveness, publish a new generation, rerun unchanged `video_editor_slice_v1` requiring 67/67 with zero crashes/preview failures, repeat under rapid scrub/playback/camera/concurrent export, then launch editor for structured human testing. Update recovery doc, ledger, issues and changelog.

# Changes

| File | Change |
|---|---|
| `src/main.cpp` | RAII `ProcessLogTeardown` after `LogManager::init` calls `LogManager::shutdown` then `StructuredLogger::shutdown` before every post-init exit (export/provider children + normal hot client) |
| `src/debug/log-manager.cpp` | `LogManager::shutdown` idempotent (`sFinished`) so explicit teardown plus destructor is safe |
| `src/debug/structured-log.cpp` | `logQuotaMutex`/`eventsFileMutex` handle mutex/maps use process-lifetime heap storage; no static destruction under live capture threads |
| `src/creative/creative-video.cpp` | New `PreviewScheduler` dedicated worker/condition variable/latest mailbox; 60 ms coalesce; cancel provider child via callback; supersedes pending/running; stale results never publish; bounded request history/PNG cleanup; preview snapshots capped at 8; metrics/status (`requested/started/completed/failed/discarded/max_queue_depth/max_outstanding/latency/queue_wait/render/main_thread max/working set/peak/cache`); `creative.preview.discarded`/`.metrics`; `video_preview_status`; `latestReplayPreviewRequestId`; cancellation checks in preview render; `renderVideoPreviewInternal`; export remains sole `runDetached([input])` all-frames job; `video_preview_status` command |
| `src/creative/creative-video.h` | Declared `previewSchedulerStatus()` and `latestReplayPreviewRequestId()` |
| `src/luau/luau-script-host.cpp` | `video.preview action="status"`; pending identity includes project/timeline/size/`edit_epoch`; supersede instead of polling stale request; `forceNew` after superseded; frame cache checks edit epoch |
| `scripts/apps/video-editor.luau` | `markPreviewDirty` increments `previewDirtyEpoch` on every preview dirty transition; `edit_epoch` passed to frame request; preview requests skipped while playing; dirty on pause/scrub; `previewCompositionMaxUs()` clamps to video composition end not audio/timeline total |
| `config/hot-reload/packet-ledger.json` | Regenerated stale packet ledger (`packets=89`) required by build preflight after source line shifts |
| `devscripts/quality/test_creative_stability.py` | New static + 15-mutation regression test for teardown/log lifetime, no preview-busy, cancellation, stale guard, separate scheduler/export queue, metrics/status, edit epoch/timeline, Lua playback gate and video-duration clamp |
| `devscripts/scenarios/video_editor_preview_stability_v1.json` | New 81-assertion stress scenario: rapid scrub, playback, rapid camera edits, 5 async preview requests during active real export, queue/discard/latency/memory/responsiveness and zero crash/failure assertions |
| `docs/specs/creator-tools/creative-video-compositor-export.md` | New `R-C09-PREVIEW-STABILITY-01`, event rows, decision log and root-cause record |
| `docs/specs/creator-tools/video-editor.md` | C07 stability decision log entry |
| `docs/evidence/creative-c09/c09-preview-stability-20261217.md` | Root-cause stack, fix contract, before/after evidence and metrics |
| `docs/evidence/creative-c07/video_editor_slice_v1-gen1355-final-result.json`, `video_editor_preview_stability_v1-gen1355-result.json` | Durable current-gen 1355 scenario results |
| `docs/investigations/2026-12-16-creative-platform-session-recovery.md` | Stability follow-up, root cause, gen-1355 proofs and updated Gate status appended; historical gen-1352 FAIL retained |
| `docs/investigations/2026-12-15-creative-platform-capability-matrix.json` | Additive `session_recovery.stability_followup` + `current_stability_state`; historical capabilities/counts/evidence preserved |

# Decision record

## Change: explicit process-exit logging teardown + process-lifetime maps

- Problem/evidence: current gen 1352 C07 run `20261217_004646` failed `A-V07-ABSENT-PROCESS-CRASH`. Crash `crash-2026-12-16_19-48-52-26524.dmp/.txt`: `ACCESS_VIOLATION 0xc0000005` at `mimita.exe+0x14cc04`, read `0xffffffffffffffff`. `addr2line` on `.dev/builds/2026-12-15T15-49-16.422206Z/mimita.exe` (DWARF) resolves `0x14cc04` to `_Hashtable::_M_insert_bucket_begin`, `0xc88a` to `logQuotaMutex` at `structured-log.cpp:135`, `0xe3e2` to `StructuredLogger::writeJsonLine`, `0x4d53` to `captureThreadFunc`/`ThreadNameGuard::~ThreadNameGuard`. Second unfinalized crash PID 1016 (`0x16bf38`) resolves to `eventsFileMutex`/`_Hashtable::_M_locate`. The export subprocess returned from `main` without `LogManager::shutdown`; capture thread outlived function-static map destructors.
- Options considered: (1) suppress crash/absence assertions — rejected because it hides a real process crash; (2) only delete the second crash report / tolerate teardown faults — rejected because provider/export children still crash and logs/events are corrupted; (3) call `_Exit(0)` after export — rejected because it skips flush/footer and still leaves other client exit paths; (4) explicit teardown guard + idempotent shutdown + process-lifetime logging handle storage — chosen.
- Why this option: it stops the capture thread while logger/maps are alive, flushes the logger cleanly, and protects any remaining worker thread that logs during teardown regardless of static destruction order.
- Falsifiable checks: unchanged `video_editor_slice_v1` 67/67 zero `process.crash`; stability stress 81/81 zero crash; static/mutation test requires teardown tokens and detects removed teardown/reverted static map/idempotence regressions.

## Change: bounded latest-request-wins preview scheduler separate from export

- Problem/evidence: gen-1352 run had 14 `preview-busy: too many outstanding replay preview requests` events. Code inspection: `gAsyncPreviewRequests` pruned done entries only at size >=32 but rejected at >=12, so 12 completed requests permanently saturated; host polled an old request after timeline change; preview and export shared serial `runDetached`; stress run `20261217_095619` additionally showed Lua clamp bug (14 out-of-duration failures at 4,000,000/5,994,000 us because clamp used audio/timeline `totalDurationUs` instead of video composition duration).
- Options considered: (1) raise cap/clear map — rejected because it remains unbounded, stale and export-blocking; (2) synchronous preview on editor thread — rejected because it freezes UI; (3) route preview through export job queue — rejected because it blocks export/drops frames; (4) dedicated single-worker latest mailbox with cancellation, coalescing, stale guard, edit-epoch identity, video-duration clamp and separate export job — chosen.
- Why this option: it bounds memory/queue (max 1 pending + 1 running), cancels/discards obsolete requests, only publishes newest, never blocks the main thread, and keeps export rendering every frame concurrently.
- Falsifiable checks: unchanged slice 67/67; stability stress 81/81 with 28 requested, 24 completed, 4 superseded, 0 failed, max queue 1, max outstanding 2, main-thread max 0.24/0.17 ms during 240-frame concurrent export; `test_creative_stability.py` 15 mutations.

# Validation

- Offline: `python devscripts/quality/test_creative_stability.py` PASS (15 mutations detected); `test_creative_c09.py` PASS 12 mutations; `test_creative_c07.py` PASS 15/15; `test_creative_c08_ui.py` PASS 15/15; `luau-api-docs.py --check` 162 entries current; `test_capability_registry.py` 11 tests OK; `spec-lint.py --changed --json` clean; scenario validator OK.
- Builds: request `build-request-7270a76d6ed2` failed preflight on stale gLast line (captured before compile fix); retry `build-request-069b9f8b80da` published **gen 1354** (DLL `ed45d0a5ff979872022c09e9b478fb01f971d525c7ede5b1c5507d7df13b50c9`) but snapshot predated host timeline/edit-epoch fix; host retry failed preflight on stale packet ledger; regenerated `packet_registry_codegen.py` (89 packets); request `build-request-567f95c24b2c` published **gen 1355**, attempt `game-dll-20261217T012223281788Z-681ec1`, DLL `build/game/generation-1355/game-g1355.dll` sha256 `bd2bdeda17fde899e88b31854f372aee962b76f83617666b9ccc2de41e1e48ec`, 97.644 s. Snapshot verified byte-identical to current `creative-video.cpp`, `luau-script-host.cpp`, `main.cpp`, `structured-log.cpp`, `log-manager.cpp`.
- Runtime unchanged scenario: `video_editor_slice_v1` run `20261217_101821` gen 1355 script sha256 `b1ca9712346981d1e021a1b8f97526aac8b9c879c0c122a36bf86a2ffdf4644d` PASS **67/67**, zero crash/preview failure; metrics requested/completed 17/17, max queue 1, max outstanding 1, max latency 2681.6 ms, main-thread request max 0.043 ms / poll max 0.257 ms, working set 254.3 MB / peak 263.7 MB.
- Runtime stability stress: `video_editor_preview_stability_v1` run `20261217_101501` gen 1355 PASS **81/81**; 28 requested, 24 completed, 4 superseded discards, 0 failed; max queue depth 1, max outstanding 2, max latency 2777.8 ms, max queue wait 208.9 ms, max render 2568.8 ms, main-thread request max 0.242 ms / poll max 0.171 ms, working set 259.2 MB / peak 301.1 MB, preview cache 8; concurrent export validated 1920x1080@60 240 frames 4000 ms full_decode audio_present preview_export_aligned, sha256 `b4f104c6a91b3fb8efb8c5f14d6f600802ede81d8948205427b7954bd5529b1a`.
- Environment: disk pressure hit twice during stress runs; NTFS-compressed `.dev/hotswap-rollback` DLLs (no deletion) and removed stale intermediate `replays/exports/_c09/video-export-*` raw-frame workdirs; all final exports/evidence preserved. No assertion was weakened.

# Human acceptance

- Automated visible runtime proofs above completed. Structured human Gate 2 testing is the next step to launch; not completed/claimed in this changelog. No program-wide Gate 1/Gate 2 claim.

# Agent handoff context

- Owner: `creative-stability-coordinator` (issues `issue-54de55cb8e5e`, `issue-56cb9a62608a`). Current canonical generation 1355; script hash `b1ca9712346981d1e021a1b8f97526aac8b9c879c0c122a36bf86a2ffdf4644d`. Do not redo root-cause/fix/proofs.
- Next exact step: visible isolated run `20261217_102410` on gen 1355 was launched with the editor open (fresh `video-video` project) and left online for structured human Gate 2 testing; collect verbatim friction and real usage evidence, then continue ranked C07 UX/inspector/gizmo/perf work per recovery report.
