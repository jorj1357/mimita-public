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

C09 owns one shared frame evaluator used by preview and export. The first
usable slice composes a C01/C07 video project's timeline into an offscreen
software RGB framebuffer, mixes its audio tracks, encodes a standard playable
container in a bounded background host job, fully decodes and validates it
before reporting success, and exposes a completion notification whose action
reveals the output. It reuses C04 `Rational`/`TimeRemap`/`PropertyTrack`
evaluation, C05/C06 replay scene data, C01 project state/operations, the C03
Luau operation surface, the existing audio decode owner, and the existing
external `tools/ffmpeg.exe` process convention.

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

Bad events: `creative.render.failed`, `video_editor.export.failed`,
`video_editor.export.invalid`, `creative.media.import_rejected`,
`video_editor.media.missing`, `creative.project.package.rejected`. Prohibited:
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
- First usable video prioritizes the deterministic software compositor shared
  by preview/export. GPU/GL PostFX shader passes remain the native real-time
  preview owner; the C09 software effect engine implements matching
  brightness/contrast/saturation/gamma/hue/vignette/chromatic-aberration/
  lens-distortion/pixelate/posterize parameters per layer for background
  export. Full GL offscreen replay-world rendering, C06 reconstructed 3D replay
  frame provider, imported video-file decoding, and true temporal multi-frame
  motion blur remain explicit integration follow-ups; the replay layer draws
  C05 scene actor/camera/effect data with C04 rational sampling and C06 can
  replace/feed it through the published renderer hook.
- FFmpeg is used only as the existing local development external process
  (`tools/ffmpeg.exe`). No new dependency is linked or redistributed; C15
  licensing decisions remain authoritative.

## Decision log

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
