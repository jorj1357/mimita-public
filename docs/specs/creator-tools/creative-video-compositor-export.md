# Creative video compositor, effects and validated export (C09)

**Purpose:** define the first usable composed video export path for the in-game
video editor, the extensible effect/evaluation model, media probing, validated
encoding and portable project packages owned by C09.
**Audience:** video editor, compositor, effects, audio, replay reconstruction,
export, capability-registry and verification contributors.
**Status:** DRAFT — implementation contract for `issue-54de55cb8e5e` under the
creative-platform parent `issue-7fa82d2dcce5`.
**Does not:** replace `video-editor.md` editing UI/storage, C08 audio editors,
C06 replay reconstruction, C01/C04 operation/time models, or claim
redistribution compliance for the local development FFmpeg binary.

## First playable composed export

C09 owns one shared frame evaluator used by preview and export. It composes a
C01/C07 video project's timeline, with `replay` layers supplied by the real 3D
offscreen provider in R-C09-REAL3D-01 (diagnostic/placeholder replay painting
is removed and unavailable providers fail explicitly), mixes its audio tracks,
encodes a standard playable container in a bounded background host job, fully
decodes and validates it before reporting success, and exposes a completion
notification whose action reveals the output. It reuses C04
`Rational`/`TimeRemap`/`PropertyTrack` evaluation, C05/C06 replay scene data,
C01 project state/operations, the C03 Luau operation surface, the existing
audio decode owner, and the existing external `tools/ffmpeg.exe` process
convention.

### R-C09-COMPOSE-01 — Shared composition and offscreen evaluation

- Inputs: a C01 video project state (`queryProject`), or an explicit
  `composition` object stored in project objects as `c09_composition`.
- Composition settings: width/height (16..3840 x 16..2160), output frame rate
  as a C04 rational string (`24`, `60`, `24000/1001`, up to 1000 Hz), duration
  in microseconds, background color, ordered layers, audio layers.
- Every output frame `i` maps through C04 `frameToTimeline(i, fps)`, never an
  accumulated floating-point clock. Layer active ranges, keyframes, effect
  parameters and replay source positions use that exact rational timeline.
- Layers are sorted by explicit `z_order` then stable ID. Normal layers render
  to an offscreen layer buffer, apply their effect stack in order (same effect
  may appear multiple times), then composite over the accumulated frame.
- Adjustment layers (`kind="adjustment"`) never create source pixels. Their
  effect stack runs on the accumulated output of layers **below** them only;
  layers above remain unaffected.
- Preview and export call the same `renderCompositionFrame` function. Preview
  writes a PNG from the same RGB pixels; export streams those RGB frames to the
  encoder. Preview/export alignment is asserted by comparing the preview PNG
  pixels with the raw encoder input frame and, where Media Foundation decoding
  is available, with a decoded output frame.

### R-C09-FX-01 — Effect stack, parameters, keyframes and Lua definitions

- Built-in effects reuse `PostFXData` parameter semantics where applicable:
  `brightness`, `contrast`, `saturation`, `gamma`, `hue`, `monochrome`,
  `invert`, `vignette`, `chromatic_aberration`, `lens_distortion`/`fisheye`,
  `pixelate`, `posterize`, `motion_blur`, `blur`, `grain`.
- Effect instances carry stable `instance_id`, `effect_id`, base `params`,
  optional deterministic `randomize` (`seed`, min/max, interval frames) and may
  be keyframed. Parameter keyframes are evaluated with C04
  `PropertyTrack`/`evaluatePropertyTrack` at exact frame time; the key is
  `propertyTrackKey(instance_id, param)` in project `properties` state.
- Effect definitions are bounded data: built-in ids or project objects of type
  `effect_definition` created through the C01 operation pipeline (for example
  from `luau_eval` via `creative.submit`) and/or the effect registry.
  Declarative kinds:
  - `color_matrix`: 12 finite row-major coefficients (3x4 RGB/offset), optional
    `strength` blend, values bounded to [-8, 8]; suitable for Lua-authored
    tint/channel effects without C++ changes.
  - `pipeline`: ordered list of built-in operation ids and params, executed by
    the same generic effect engine.
- Unbounded shader source, filesystem/OS access, or unregistered ids are
  rejected with `effect-unknown`/`effect-invalid`; they never execute.
- Motion blur and advanced effects declare their inputs and cost budgets in
  their registry metadata; the software compositor bounds sample counts and
  per-frame work.

### R-C09-MEDIA-01 — Media probing and import inventory

- Probe by content, never extension trust: images (`png`, `jpg`/`jpeg`) decode
  through the shared stb_image owner and report dimensions; WAV decodes through
  the shared audio/PCM owner and reports sample rate/channels/duration; replay
  JSON validates the C05 header/tick rate/tick count and scene frame schema;
  portable packages validate package schema/hash/asset hashes.
- Valid probes emit `creative.media.inventory` with `path`, `sha256`,
  `format`, `media_type`, `byte_size`, and format-specific fields.
- Missing, empty, corrupt, truncated, hash-mismatched or unsupported inputs
  emit `creative.media.import_rejected` with actionable `reason_code`
  (`file-missing`, `format-unsupported`, `decode-failed`, `truncated`,
  `invalid-replay`, `hash-mismatch`). Missing media in a project used for
  preview/export emits `video_editor.media.missing` and fails the job before
  `video_editor.export.validated`.

### R-C09-EXPORT-01 — Background encoding and validated output

- Export runs in a bounded background host job (`runDetached`, one active C09
  render job at a time). The game thread only starts the job and polls atomic
  progress; rendering, audio mixing, process invocation and validation run off
  the interactive thread.
- Containers/codecs map to the existing external FFmpeg process:
  - MP4: H.264 (`libx264`) + AAC;
  - MOV: H.264 + AAC;
  - MKV/AVI: rejected with `container-unsupported` because the current
    `tools/ffmpeg.exe` build has no matroska/avi muxer and no new dependency is
    authorized;
  - WAV remains the C08 audio-only path.
- Output settings override composition width/height/fps and output path;
  `crf`, audio bitrate and optional audio enable are bounded and validated.
- Validation before success:
  1. container inspection reports requested resolution, frame rate, video and
     audio streams/codecs;
  2. full video decode via FFmpeg exits 0 with no decode error;
  3. full audio decode/decoded sample count and duration are read from the
     decoded PCM stream and match the project timeline within one output frame
     and one audio buffer quantum;
  4. video frame count equals `frameCountForDuration(duration, fps)`;
  5. output SHA-256 and byte size are computed;
  6. preview/export frame alignment tolerance is checked (mean RGB difference
     bounded; raw input hash equality for same rendered frame);
  7. only then emit `creative.render.validated`,
     `video_editor.export.validated` and `creative.render.completed`.
- Failure emits `creative.render.failed` and `video_editor.export.failed` (plus
  `.invalid` when container/decode validation fails), never `.validated`, and
  removes or leaves an explicitly labelled partial path.
- Progress events are bounded (stage transitions plus at most ~5 Hz/5% steps).
- Completion pushes an existing `NotificationSystem` notification with an
  action callback; the shared `openVideoExportOutput` helper opens the
  containing folder with the output selected (or the file) using the existing
  Windows shell convention. Command and callback share one implementation.

### R-C09-PACKAGE-01 — Portable project package

- Package is an explicit single-file JSON sidecar/bundle
  (`schema_version`, `package_type`, project state/composition, effect
  definitions, embedded base64 assets with media type/byte size/SHA-256, and a
  package content hash). It does not claim embedded editable data inside MP4.
- Import verifies schema, package hash and every asset hash before creating an
  independent new project; it restores project state/composition/effects and
  writes assets to the new project's package asset directory. Missing/corrupt
  packages are rejected without replacing an existing project.
- A round trip reopens the imported project, preserves composition/effect
  content hash and renders the same preview frame pixel hash.

### R-C09-REAL3D-01 — Real 3D replay frame provider (replaces placeholder rendering)

- Production preview and export must render every `replay` layer through a real
  3D offscreen renderer that consumes verified C05 recording data and C06
  reconstructed presentation state. Diagnostic/placeholder imagery (synthetic
  gradients, grids, actor rectangles or effect circles) is prohibited as a
  production fallback; an unavailable required frame provider is an explicit
  typed failure before `.validated`/`.completed`.
- Provider input contract at exact source time (derived from C09 C04 rational
  timeline/source-time remap): verified C05 schema-v2 source path and hash,
  C01/C07 project state/revision, independent camera object id (for example
  `camera-main`) or recorded camera, fractional source tick/time computed from
  C04 rational time, output width/height, and frame identity. C06 owns the
  worker-safe stateless reconstruction contract that returns complete
  presentation state at that source time without mutating the source recording
  or the live editor session:
  - map name/path, asset/material references and recorded lighting;
  - actors with stable ids, types, model/outfit/avatar/character references,
    supported animation state, body parts, weapon names/model paths, evaluated
    transform/visibility/scale/opacity overrides;
  - effects/projectiles with full recorded fields and visibility overrides;
  - inserted C06 objects/lights/images with evaluated transforms/visibility;
  - evaluated camera position, rotation/quaternion, roll, FOV, mode, camera id
    and source, plus exact source tick/time/state hash.
- The renderer must evaluate actual map geometry and materials, recorded actors
  and supported animations, weapons/projectiles, supported gameplay effects,
  recorded lighting, C06 world overrides, C04 camera position/quaternion/roll/
  FOV, C04 source-time remapping, and requested output resolution/frame rate.
  It reuses the existing engine replay rendering path (`engineTickRender` replay
  actors/world/weapons/effects/PostFX hooks and `replay-export-target`/existing
  offscreen capture), invoked in a dedicated provider process with its own GL
  context; GL/engine state is never mutated on the editor's frame thread.
- Frame interface:
  - non-blocking preview queue/poll (C07 native host wrapper):
    `requestReplayPreviewFrame(projectId, timelineUs, width, height, requestId,
    result, error)` returns pending `{ok:true,ready:false,pending:true,
    request_id,path,width,height,provider:"replay-3d-offscreen"}`, and
    `pollReplayPreviewFrame(requestId, result, error)` returns true with
    pending `{ready:false,pending:true}` while rendering and ready
    `{ok:true,ready:true,pending:false,path,width,height,source_tick,
    source_time_us,source_hash,map_path,camera_id,camera_mode,camera_position,
    camera_quaternion,camera_rotation,camera_roll,camera_fov,non_black_pixels,
    distinct_colors,mean_luma,frame_sha256,provider_frames,reconstruct_ms,
    provider_render_ms,readback_ms,provider_ms,ipc_ms,composite_ms}` when done;
    a provider failure yields `{ready:true,ok:false,error_code,error}` with no
    PNG, unknown request ids return false with `preview-unknown`. The overload
    with explicit `outPngPath`/`outQueuedMeta*` is retained for console/test
    callers, and `stopReplayPreviewProvider()` clears pending requests on app
    close. Preview never blocks the editor's frame thread on GL or
    reconstruction.
  - `renderVideoPreview` uses the same provider synchronously for console/test
    callers and returns the same metadata.
  - Background export uses the same provider contract from the export worker
    via the process-isolated renderer; the export result/events include
    provider metadata plus split timings for reconstruction, 3D rendering,
    readback, IPC/I/O, CPU composition, audio mix, encode and validation.
- Provider errors are explicit: `frame-provider-unavailable`,
  `frame-provider-init-failed`, `frame-provider-timeout`, `source-invalid`,
  `map-load-failed`, `camera-invalid`, `asset-missing`; no placeholder frame is
  written or encoded on failure.
- Verification: known visual fixtures use real map geometry and recorded actor
  identities; independent checks (outside provider code, using external FFmpeg
  and image/depth/object evidence) must establish actual recorded scene objects
  appear, known camera movement changes the viewpoint consistently, hiding an
  actor removes its visible contribution, changing a recorded object position
  changes rendered position, actual map geometry appears, rendered source time
  matches C04 timeline remap, and export frame count/audio sync/duration remain
  correct. Mutation tests must reject placeholder rendering, ignored camera
  tracks, missing geometry, and incorrect source-time evaluation.
- Performance: instrument placeholder baseline versus real provider separately
  (reconstruction, 3D render, readback, IPC/I/O, composition, encode,
  validation) and record before/after measurements; the 2026-12-16 C07 4s/1080p
  placeholder baseline measured `worker_ms=93215.9`, `render_ms=82655.4`,
  `encode_ms=7004.2`, `validate_ms=3268.4`, `audio_mix_ms=214.3`, main-thread
  poll max `0.514ms`.

### R-C09-PREVIEW-STABILITY-01 — Bounded latest-request-wins interactive preview and clean child teardown

| Status | Applies | Owner | Supersedes | Last reviewed |
|---|---|---|---|---|
| draft-verified | C09 interactive preview, C07 editor, provider child process lifetime | C09 provider/compositor; C07 host/Lua | old capped `gAsyncPreviewRequests`/`preview-busy` map | 2026-12-16 |

**Contract.**

- Interactive preview has its own single worker thread and bounded
  latest-request-wins mailbox: at most **one running and one newest pending**
  request (`max_queue_depth=1`, `max_outstanding=2`). Submitting a newer
  request supersedes the old pending request immediately and marks a running
  request obsolete; the running job is cancelled through the provider
  cancellation callback, and its PNG/result is discarded. A burst of requests
  coalesces for `kCoalesceMs=60ms` before starting a provider child.
- A superseded/completed older request can never publish a frame:
  `pollReplayPreviewFrame` returns `superseded=true`, `ok=false`,
  `error_code=preview-superseded`; only the still-current request may emit
  `creative.preview.ready`/`creative.render.preview` or return a publishable
  path. Host `video.preview action=frame` starts a new request when the
  requested project/timeline/size differs from the pending one and never polls
  the obsolete one into the UI. Lua pauses frame refresh while playing and
  marks preview dirty on pause/scrub.
- Preview requests must not use the shared host job executor that serializes
  export (`mimita::game::runDetached`). Export remains a single background job
  that iterates every output frame (`0..totalFrames-1`), evaluates every
  provider ordinal, and never coalesces, cancels or republishes through the
  interactive mailbox. Preview and export may execute concurrently; each
  provider child has its own work files.
- Bounded memory: preview snapshots are capped (`kMaxPreviewSnapshots=8`);
  completed request metadata is ring-bounded; obsolete PNGs are removed.
- Metrics (`video_preview_status`, `creative.preview.metrics`,
  `creative.preview.ready`, `creative.preview.discarded`):
  `requested_total`, `started_total`, `completed_total`, `failed_total`,
  `discarded_superseded_total`, `discarded_stopped_total`,
  `discarded_obsolete_total`, `queue_depth`, `max_queue_depth`, `outstanding`,
  `max_outstanding`, `last_latency_ms`, `max_latency_ms`, `last_queue_wait_ms`,
  `max_queue_wait_ms`, `last_render_ms`, `max_render_ms`,
  `main_thread_request_max_ms`, `main_thread_poll_max_ms`, `working_set_mb`,
  `peak_working_set_mb`, `preview_cache_entries`.
- Process-exit logging lifetime: every process that initialises `LogManager`
  (including `--export-replay` provider children and normal hot clients) stops
  the stdout capture thread and closes `StructuredLogger` before returning from
  `main`. `LogManager::shutdown` is idempotent; logging handle mutex/maps are
  process-lifetime storage, never function-static values destructed under live
  worker threads. This removes the access violation where log-capture's
  `ThreadNameGuard::~ThreadNameGuard` emitted `runtime.thread.stopped` after
  `eventsFileMutex`/`logQuotaMutex` hash maps were destroyed.

**Verification.** Unchanged `video_editor_slice_v1` must stay 67/67 with zero
`process.crash` and zero `video_editor.preview.frame_failed`;
`video_editor_preview_stability_v1` stresses rapid scrub, playback, camera
edits and preview requests during export and asserts the event absence,
discard/metrics fields, queue bounds (depth <=1, outstanding <=2), measured
latency/memory and responsive main-thread request/poll ceilings. Static +
mutation checks live in `devscripts/quality/test_creative_stability.py`.
Prohibited: `preview-busy` rejecting new interactive requests, stale-ready
overwriting a newer frame, preview sharing export's serial job queue, unbounded
preview map/RGB snapshots, dropping an export frame, or process exit logging
through destroyed static maps.

## Evidence contract

Good events (canonical `StructuredLogger` envelope):

| Event | Required fields |
|---|---|
| `creative.render.started` | `job_id`, `project_id`, `width`, `height`, `fps`, `duration_us`, `expected_frames`, `container`, `output_path` |
| `creative.render.progressed` | `job_id`, `project_id`, `stage`, `frames_done`, `frames_total`, `percent` |
| `creative.render.effect_applied` | `job_id` or `preview_id`, `project_id`, `layer_id`, `instance_id`, `effect_id`, `definition_source` |
| `creative.render.parameter_evaluated` | `target_id`, `property`, `time_us`, `value`, `interpolator` (`C04.evaluatePropertyTrack`) |
| `creative.render.preview` | `project_id`, `preview_id`, `timeline_us`, `frame_index`, `width`, `height`, `path`, `pixel_sha256` |
| `creative.render.validated` | `job_id`, `project_id`, `path`, `sha256`, `container`, `codec`, `width`, `height`, `fps`, `duration_ms`, `video_frames`, `audio_samples`, `audio_duration_ms`, `full_decode`, `preview_export_aligned` |
| `creative.render.completed` | `job_id`, `project_id`, `path`, `sha256`, `container`, `codec`, `duration_ms`, `video_frames`, `audio_samples`, `background` |
| `video_editor.export.validated` | Spec-required fields (`project_id`, `job_id`, `path`, `sha256`, `container`, `codec`, `duration_ms`, `video_frames`, `audio_samples`, `replay_ids`, `validation`) plus `width`, `height`, `fps` |
| `video_editor.export.notification.shown` | `job_id`, `project_id`, `action`, `path` |
| `video_editor.export.open_requested` | `job_id`, `project_id`, `mode`, `path`, `dry_run`, `launched` |
| `creative.media.inventory` | `path`, `sha256`, `format`, `media_type`, `byte_size` |
| `creative.project.package.created` / `.imported` / `.verified` | `package_path`, `project_id`, `composition_hash`, `assets_restored`/`pixel_equal` |
| `creative.effect.registered` | `effect_id`, `source`, `kind` |
| `creative.render.replay_frame` | `project_id`, `layer_id`, `provider` (`replay-3d-offscreen`), `replay_path`/`source_path`, `source_hash`, `map_path`, `record_id`, `tick_rate`, `width`, `height`, `timeline_us`, `track_time_us`, `source_time_us`, `source_tick`, `fractional_tick`, `state_hash`, `camera_id`, `camera_mode`, `camera_source`, `camera_position`, `camera_quaternion`, `camera_rotation`, `camera_roll`, `camera_fov`, `visible_actor_ids`, `hidden_actor_ids`, `visible_effect_ids`, `hidden_effect_ids`, `visible_actor_count`, `hidden_actor_count`, `actors` (ids/model/outfit/avatar/weapon/animation/body-parts/positions), `effects`, `inserted`, `reconstruct_ms`, `init_ms`, `render_ms`, `readback_ms`, `raw_write_ms`, `frame_loop_ms`; `creative.render.preview` adds compositor `non_black_pixels`, `distinct_colors`, `mean_luma`, `frame_sha256`, provider split timings and `ipc_ms`/`composite_ms`; export `creative.render.validated` adds `provider_ms`, `provider_reconstruct_ms`, `provider_render_ms`, `provider_readback_ms`, `provider_raw_write_ms`, `composite_ms`, `replay_provider_layers` (metadata/timing summary only; full sample-frame payloads are emitted on `creative.render.replay_frame`), and `creative.render.completed` adds `main_thread_poll_max_ms` |
| `creative.preview.queued` / `.ready` / `.polled` / `.discarded` | `request_id`, `project_id`, `timeline_us`, `width`, `height`, `path`, `provider`, `ready`, `ok`; ready/polled include prepared frame metadata and `frame_sha256`/metrics when successful, or `error_code`/`error` on explicit failure; queued includes `queue_depth`, `superseded_request_id`; discarded includes `superseded_by`, `reason`, `queue_wait_ms`, `render_ms`; ready adds `queue_wait_ms`, `render_ms`, `latency_ms` and the scheduler metrics |
| `creative.preview.metrics` | `outcome` (`ready`/`failed`/`discarded`), `request_id`, scheduler counters and bounds from R-C09-PREVIEW-STABILITY-01, `working_set_mb`, `peak_working_set_mb`, `preview_cache_entries` |

Bad events: `creative.render.failed`, `video_editor.export.failed`,
`video_editor.export.invalid`, `creative.media.import_rejected`,
`video_editor.media.missing`, `creative.project.package.rejected`,
`creative.preview.queue_failed`, `video_editor.preview.frame_failed`. Prohibited:
validated/completed without full decode, missing media silently substituted,
adjustment layer changing layers above it, invalid package silently replacing a
project, Lua effect escaping bounds/OS access, crash/hang.

## Reuse and explicit gaps

- Reused owners: C01 `CreativeKernel` project state/operations, C04
  `creative-time`/`creative-property`/`creative-timeline`, C05/C06 replay scene
  schema fields, C03 Luau `creative.submit` path, `src/audio` decode owner,
  `NotificationSystem`, `StructuredLogger`, `HostWorker/runDetached`,
  `MimitaWorldProject::sha256*`, stb_image/stb_image_write, existing external
  FFmpeg process convention.
- C09 applies composition, per-layer color effects, adjustment layers, image/
  text overlays, audio mixing and validation over frames supplied by the real
  3D replay provider (R-C09-REAL3D-01). The provider process reuses the native
  engine/replay 3D renderer, PostFX and offscreen capture and consumes C06
  reconstructed presentation state; it replaces the earlier diagnostic
  `drawReplayLayer` rectangles/gradients entirely. Imported arbitrary
  video-file decoding, true temporal multi-frame motion blur, and Gate 2/human
  visual acceptance remain explicit follow-ups.
- FFmpeg is used only as the existing local development external process
  (`tools/ffmpeg.exe`). No new dependency is linked or redistributed; C15
  licensing decisions remain authoritative.

## Decision log

- 2026-12-16 — Stability recovery after current-generation run
  `20261217_004646` (issue-54de55cb8e5e / issue-56cb9a62608a). Observed
  evidence: gen 1352 C07 run completed all 320 steps and exported a valid 4s
  1080p60 real-3D MP4, but failed 65/67 on `A-V07-ABSENT-PROCESS-CRASH`
  (`ACCESS_VIOLATION` at `mimita.exe+0x14cc04`, PID 26524; a second unfinalized
  crash PID 1016 at `0x16bf38`) and 14 `preview-busy` failures. Addr2line on
  the provider child EXE symbolized both stacks to `eventsFileMutex` /
  `logQuotaMutex` `_Hashtable` operations reached from the log-capture
  thread's `ThreadNameGuard::~ThreadNameGuard`; the export path returned
  without `LogManager::shutdown`, and the function-static handle maps were
  destroyed while the capture thread was still alive. The preview map pruned
  completed entries only at 32 but rejected new work at 12, so twelve
  completed requests permanently saturated interactive preview. Decision:
  explicit `ProcessLogTeardown` in `main`, idempotent `LogManager::shutdown`,
  process-lifetime logging handle maps; replace the capped map with the
  dedicated bounded latest-request-wins `PreviewScheduler` and keep export on
  its own all-frames `runDetached` worker. Rejected alternatives: merely raise
  the 12-request cap (bounded memory/rejection still wrong and stale frames
  still publish), delete the crash/absence assertions (hides real child crash
  and preview faults), run preview synchronously on the UI thread (blocks
  editing), or coalesce export through preview (would drop required frames).
  Rationale: fixes the proven lifetime bug and the preview request-storm
  architecture while preserving export frame completeness and real-3D
  validation. Verification: `test_creative_stability.py` static/mutations,
  unchanged `video_editor_slice_v1` 67/67, and
  `video_editor_preview_stability_v1` metrics/stress proof.
- 2026-12-16 — User requested C09 (`issue-54de55cb8e5e`) and prioritized
  rendering the first usable video from the C07 editor before expanding the
  complete effect roster. Decision: implement a deterministic offscreen
  software compositor shared by preview/export, C04-rational frame evaluation,
  per-layer stack and adjustment layers, Lua-declarative effect definitions via
  the existing C01 operation surface, background host-job encoding through the
  existing external FFmpeg convention, strict full-decode validation, event
  contract and portable package. Rationale: produces independently verifiable
  playable output now without blocking on GL thread ownership or new codecs;
  keeps C07/C04/C08/C06 boundaries intact; MP4/MOV supported, MKV/AVI rejected
  explicitly because the current FFmpeg build lacks those muxers and adding
  dependencies is unapproved. Context: user message in this activation and
  Agent replies (C08 WAV-first/mixdown, C06 reconstruction hooks) on
  `issue-54de55cb8e5e`.
- 2026-12-16 — Real 3D integration replacing placeholder replay imagery
  (context `ctx-d29db2f5bcf0`, `issue-54de55cb8e5e`). Observed evidence: the
  C07 human-workflow run `20261216_080340` exported a valid 4s/1080p/60fps MP4
  in 93.2s, but `drawReplayLayer` emitted synthetic sky/ground/grid/rectangles
  and the imported legacy replay had zero actors and a zero camera on every
  tick; the real C05 recording stream had full actors/camera/effects. Decision:
  remove placeholder replay painting from production paths; C06 (Agent4) owns
  a worker-safe stateless reconstruction API returning complete presentation
  state at arbitrary fractional source time; C09 owns a generalized provider
  that renders it through the existing engine/replay renderer in a dedicated
  child process with its own GL context/offscreen target, serving both C07
  preview (async request/poll PNG) and C09 background export; C09 retains
  composition/effects/audio/encode/validation. Rejected alternatives: keeping
  diagnostic rendering behind a flag (rejected because production exports must
  never silently contain placeholder footage); rendering GL on the editor frame
  thread or export worker (rejected because GL context/global engine state is
  main-thread owned and would block/freeze the editor); duplicating a second
  3D renderer in C06 (rejected because engine replay rendering already owns
  map/actors/animations/weapons/effects/lighting/PostFX). Verification requires
  fixture-based image/object/depth evidence for map geometry, actor visibility,
  object position changes, camera movement, source-time mapping, mutation tests
  rejecting placeholder/camera/geometry/time defects, and split performance
  measurements against the 93s placeholder baseline. Chosen provider contract
  and verification details are in R-C09-REAL3D-01; `why this option`:
  preserves one renderer owner, satisfies non-blocking editor preview and
  background export, and makes placeholder fallback explicit failure.
- 2026-12-16 — Validation command compatibility with the bundled development
  FFmpeg (`tools/ffmpeg.exe`). Observed evidence: run `20261216_071701`
  failed validation with `Protocol not found` for `-progress pipe:1`, and the
  binary's configuration enables only the `file` protocol, `libx264`/`aac`/
  `pcm_s16le` encoders, and mov/mp4/wav/null muxers (no `wrapped_avframe`
  encoder for a plain null-muxer decode). Decision: keep the bundled FFmpeg as
  the only external process; full-decode validation invokes
  `-progress <temp file> -i <output> -an -c:v libx264 -preset ultrafast -f null -`
  so every input video frame is decoded and re-encoded to the null muxer, archive
  metadata/stream inspection comes from the same stderr, and validation fails
  closed unless a parsed `frame=` count matches the expected frame count. Audio
  validation remains a separate `pcm_s16le` WAV decode with duration/sync
  tolerance. Rationale: preserves exact frame-count and full-decode evidence
  without adding a dependency or weakening validation; the independent verifier
  uses the same compatible command shape. Falsifiable check: MP4/MOV validation
  events report exact decoded frame counts (60 and 48) and the independent
  verifier passes with full decode and audio checks.
- 2026-12-16 — Provider event payload bounds, split timing exposure, and
  dedicated performance fixture (context `ctx-d29db2f5bcf0`,
  `issue-54de55cb8e5e`). Observed evidence: gen1348 run `20261216_183813`
  emitted `creative.render.validated` at `original_bytes=17259` and the host
  truncated it (`truncated=true`), hiding `full_decode`/provider timing fields;
  replay-frame samples carried `reconstruct_ms` but not `init_ms`; the 4s
  half-speed perf run `20261216_185525` on gen1350 failed explicitly with
  `source-time-invalid` because the last frame remapped to tick `119.500020`
  while the shared 120-tick fixture range ended at `119.0`. Decision: keep
  `replay_provider_layers` as metadata/timing only (full sample frames remain
  on `creative.render.replay_frame`), merge provider-level timing splits into
  each replay-frame event, and generate a separate 180-tick performance
  fixture while leaving the main 120-tick fixture unchanged. Rejected
  alternatives: raising the journal truncation limit (unbounded logs and
  duplicated frame payloads), clamping out-of-range remap time (would hide
  source-time errors), or lengthening the main fixture (would change the main
  media-inventory contract). Falsifiable check: gen1352 (DLL SHA-256
  `d9540af58a07489b04ee6302ba9882f54a683a9e729fc081700073efa7b1262a`) main
  scenario run `20261216_192435` PASS 67/67 with `verify_creative_c09.py`
  `ok=true`; perf scenario run `20261216_192157` PASS 11/11 with
  `verify_creative_c09_perf.py` `ok=true`, `worker_ms=53001.25` versus the
  93.216s placeholder baseline.
