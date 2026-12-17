# C09/C07 preview stability and provider child teardown — 2026-12-17

Issues: `issue-54de55cb8e5e`, `issue-56cb9a62608a`  
Contract: `docs/specs/creator-tools/creative-video-compositor-export.md`
`R-C09-PREVIEW-STABILITY-01`

## 1. Failure on generation 1352

Recovery rerun `video_editor_slice_v1` / run `20261217_004646` on generation
1352 (DLL sha256 `d9540af58a07489b04ee6302ba9882f54a683a9e729fc081700073efa7b1262a`,
script sha256 `2f4f37dc28f54f19b3d18e81770c7104a733652cc4ff6fe3eb964963baf5c7f7`)
completed all 320 steps and produced a valid 4 s real-3D MP4, but failed
**65/67**:

- `A-V07-ABSENT-PROCESS-CRASH`: one `process.crash`, PID 26524, wall
  2026-12-17T00:48:53Z, `ACCESS_VIOLATION (0xc0000005)` at
  `mimita.exe+0x14cc04`, read at `0xffffffffffffffff`.
- `A-V07-ABSENT-VIDEO_EDITOR-PREVIEW-FRAME_FAILED`: 14 events,
  `error="preview-busy: too many outstanding replay preview requests"`,
  timeline 2,000,000 us.

Crash artifacts:
`logs/2026-12-17/20261217_004646/crashes/crash-2026-12-16_19-48-52-26524.{txt,dmp}`
and a second unfinalized report `crash-2026-12-16_19-48-44-1016.txt.tmp`.

## 2. Root cause of the access violation

`addr2line` against the DWARF-bearing provider executable
`.dev/builds/2026-12-15T15-49-16.422206Z/mimita.exe`:

| Frame (PID 26524) | Symbol / source |
|---|---|
| `0x14cc04` | `std::_Hashtable<std::string, pair<const string, void*>>::_M_insert_bucket_begin`, `hashtable.h:950` |
| `0x14cbc0` | `_M_insert_unique_node`, `hashtable.h:2512` |
| `0x14cac6` | `_M_emplace_unique`, `hashtable.h:2388` |
| `0xc88a` | `logQuotaMutex`, `src/debug/structured-log.cpp:135` |
| `0xc97f` | `TimedNamedMutexLock`, `structured-log.cpp:160` |
| `0xe3e2` | `StructuredLogger::writeJsonLine`, `structured-log.cpp:1947` |
| `0xffcd` | `StructuredLogger::writeEvent`, `structured-log.cpp:1727` |
| `0x12134d` | `std::string::~string` / emission path |
| `0x120dde` | `mimita::threads::ThreadNameGuard::~ThreadNameGuard`, `thread-name.h:100` |
| `0x4d53` | `captureThreadFunc`, `src/debug/log-manager.cpp:163` |

Second crash (PID 1016, 19:48:44, unfinalized tmp report) symbolized to the
same class in `eventsFileMutex` (`structured-log.cpp:147`), reached from
`TimedNamedMutexLock` and `StructuredLogger::writeJsonLine`.

**Causal chain:**

1. `LogManager::init()` starts `captureThreadFunc` (log-capture thread) which
   holds a `ThreadNameGuard("log-capture")`.
2. In `main.cpp` the `--export-replay` provider-child path called
   `HostRuntime::shutdown()` and returned without `LogManager::shutdown()`.
   Normal hot-client return also relied on static destruction.
3. At process teardown, CRT static destructors ran. `StructuredLogger`'s
   process-static mutex/handle maps (`logQuotaMutex` / `eventsFileMutex`) were
   destroyed before `LogManager`'s destructor joined the capture thread.
4. The capture thread saw the stdout pipe close, left its loop, and
   `ThreadNameGuard::~ThreadNameGuard()` emitted `runtime.thread.stopped`.
   `StructuredLogger` still existed, but its handle hash maps were destroyed
   sentinels; the unordered-map insert/find dereferenced `0xffffffffffffffff`.

**Fix (process lifetime):**

- `main.cpp`: RAII `ProcessLogTeardown` constructed immediately after
  `LogManager::instance().init()`; calls `LogManager::instance().shutdown()`
  (stops/join capture thread) then `StructuredLogger::instance().shutdown()`.
- `LogManager::shutdown()` is idempotent (`sFinished` guard).
- `logQuotaMutex` and `eventsFileMutex` use process-lifetime heap-allocated
  mutex/map (`new std::mutex`, `new unordered_map`) so no worker thread can log
  through a destroyed map during static teardown.

## 3. Root cause of preview-busy / stale preview behaviour

The previous implementation stored every async preview request in
`gAsyncPreviewRequests` and pruned completed entries only when the map reached
32, but rejected new requests at 12:

- After 12 preview renders, the map was permanently full (cleanup branch was
  unreachable because size >= 12 returned first), so every new request emitted
  `preview-busy`; 14 such events appeared in run `20261217_004646`.
- The host polled the in-flight request even after timeline changed, so the
  obsolete result could return and be published as stale; `previewFrameDirty`
  was cleared on that stale result.
- Interactive preview jobs shared `mimita::game::runDetached` with export,
  serializing behind long exports.

Replacement (`R-C09-PREVIEW-STABILITY-01`):

- Dedicated single-worker `PreviewScheduler` with one running + one latest
  pending request; latest request supersedes pending immediately and marks a
  running request obsolete; provider cancellation callback terminates its child;
  60 ms coalescing window for bursty scrubs.
- Only the still-current request can publish; obsolete poll returns
  `superseded=true`/`preview-superseded`; PNG is removed if it was never
  published.
- Host `video.preview action=frame` includes timeline, size and Lua
  `edit_epoch` in pending identity; a new timeline or same-time camera/
  composition edit starts a new request instead of polling/publishing stale.
- Lua pauses preview requests while playing and bumps edit epoch on dirty
  previews (pause, scrub, camera/composition edits).
- Export remains the sole `runDetached` C09 job and still iterates every output
  frame/ordinal; it is not routed through preview coalescing.
- Preview snapshots capped at 8; scheduler metadata history bounded; obsolete
  PNGs cleaned.
- Metrics: queue depth/outstanding bounds, discarded superseded/stopped,
  request/poll main-thread maxima, latency/queue-wait/render times, process
  working set/peak, preview cache entries; exposed through
  `video_preview_status`, `video.preview action=status`,
  `creative.preview.metrics`, `.ready`, `.discarded`.

## 4. Verification

- Build: generated **1355** from request `build-request-567f95c24b2c`, attempt
  `game-dll-20261217T012223281788Z-681ec1`, DLL
  `build/game/generation-1355/game-g1355.dll`, sha256
  `bd2bdeda17fde899e88b31854f372aee962b76f83617666b9ccc2de41e1e48ec`,
  total 97.644s.
- Unchanged `video_editor_slice_v1` (final Lua script hash
  `b1ca9712346981d1e021a1b8f97526aac8b9c879c0c122a36bf86a2ffdf4644d`):
  run **`20261217_101821`**, generation 1355, **PASS 67/67**, zero
  `process.crash`, zero `video_editor.preview.frame_failed`, zero
  `creative.preview.queue_failed`. Result copied to
  `docs/evidence/creative-c07/video_editor_slice_v1-gen1355-final-result.json`.
  Preview scheduler metrics: 17 requested/completed, 0 failed, 0 discarded,
  queue depth max 1, outstanding max 1, max latency 2682 ms (queue wait 75 ms,
  render 2611 ms), main-thread request max 0.043 ms, poll max 0.257 ms,
  working set 254 MB / peak 264 MB, preview cache 7 entries.
  (An earlier slice run `20261217_012433` also passed 67/67 before the final
  preview-duration clamp edit; final proof is `20261217_101821`.)
- Stability stress scenario `video_editor_preview_stability_v1`: first
  attempt run `20261217_095619` on gen 1355 proved scheduler metrics/discard/
  export (79/81) but exposed a real Lua clamp bug: 14
  `video_editor.preview.frame_failed` with
  `preview timeline_us outside composition duration` at 4,000,000/5,994,000 us
  because the editor used `totalDurationUs` (longest audio/timeline span)
  instead of the video composition duration. Added `previewCompositionMaxUs()`
  (max non-audio clip end minus one frame) and a static mutation check.
- Final stability stress run **`20261217_101501`**, generation 1355: **PASS
  81/81** on the final Lua script `previewCompositionMaxUs` fix. Zero
  `process.crash`, zero `video_editor.preview.frame_failed`, zero
  `creative.preview.queue_failed`. Metrics across rapid scrub, playback, rapid
  camera edits and 5 async preview requests issued during active 4s 1080p60
  export (export took 10:17:09.7–10:17:51.1Z; requests 24–28 queued
  10:17:10.4–11.0Z):
  - requested 28, started 27, completed 24, failed 0, discarded 4 (all
    `superseded`; pending 24/25/26/27 never published, latest 28 completed).
  - max queue depth 1, max outstanding 2 (1 running + 1 latest pending).
  - max end-to-end latency 2777.8 ms; max queue wait 208.9 ms; max render
    2568.8 ms; final ready latency 2777.8 ms.
  - main-thread request max 0.242 ms; main-thread poll max 0.171 ms.
  - working set 259 MB (last) / peak 301 MB; preview cache entries max 8.
  - real-3D export validated: 1920x1080@60, 240 frames, 4000 ms,
    `full_decode=true`, `audio_present=true`, `preview_export_aligned=true`,
    MP4 sha256 `b4f104c6a91b3fb8efb8c5f14d6f600802ede81d8948205427b7954bd5529b1a`.
  - Result copied to
    `docs/evidence/creative-c07/video_editor_preview_stability_v1-gen1355-result.json`.
- Static/mutation: `python devscripts/quality/test_creative_stability.py`
  PASS, **15 mutations detected** (teardown, logging lifetime, preview-busy
  regression, provider cancellation, stale publication, shared export queue,
  metrics, unbounded cache, Lua playback storm, host status/timeline/edit-epoch,
  preview composition clamp).

## 5. Tests

- `python devscripts/quality/test_creative_stability.py` — static + mutation
  contract checks for child teardown, idempotent shutdown, process-lifetime
  logging maps, bounded latest-request-wins scheduler, cancellation, stale guard,
  edit-epoch/timeline supersede, no `preview-busy`, single export job queue,
  Lua playback gating, metrics/status and stress scenario assertions.
- `devscripts/scenarios/video_editor_preview_stability_v1.json` — runtime stress
  scenario (rapid scrub, playback, rapid camera edits, preview requests during
  active export) with queue/latency/memory/responsiveness assertions.
- Unchanged `video_editor_slice_v1` rerun — required 67/67 with zero crash and
  zero preview failure.
