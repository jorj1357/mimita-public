# C08 shared audio / DAW first-slice interface publication

Status: C08 WAV-first source implementation is complete and verified.
Offline `creative_c08`: 66 checks, 2 mutations detected, PASS. Runtime on
generation 1332 (DLL sha256
a3df3c7f2a3de7f0ae2336d1b39de55734ab5f6240cd2ca6fa083db70d4eb344):
`creative_c08_demo_v1` run 20261216_072713 PASS 56/56; separate-process
`creative_c08_reload_v1` run 20261216_072815 PASS 13/13; proof records
`evidence-d4d922244fe2` and `evidence-01619f126f7e` result `proven`.
No Gate 1/Gate 2 or human listening acceptance claim. MP3 encoding and
optional external dependencies remain deferred and are preserved in
`issue-5bff685c4248`.

## Shared native owners (reuse; do not duplicate)

- `src/creative/creative-audio-core.h/.cpp`: pure deterministic WAV
  header/PCM16 parsing/decoding, waveform buckets/hash, float volume/fade/
  automation clip mixing, PCM16 conversion/hash, WAV writer, exact rational
  A/V sample/frame sync, and versioned reusable BPM/beat/lyric annotation
  model/content hash. No audio device or playback thread.
- `src/creative/creative-audio.h/.cpp`: runtime WAV import/decode through the
  existing miniaudio owner (`decodeAudioToPCM`,
  `playReplayMusicPreview`/`seekReplayMusicPreview`/
  `setReplayMusicPreviewVolume`/`resumeReplayMusicPreview`/
  `stopReplayMusicPreview`), waveform/mix/export/sync services and
  `audio_editor.*` events.
- `src/creative/creative-kernel.h/.cpp`: durable C01 operations
  `audio.import`, `audio.clip`, `audio.annotation`; canonical
  `state.audio.{assets,clips,annotations}`; audio clips mirror C04
  `TimelineDocument` clips and auto-create a C04 track kind `audio`;
  keyframed volume reuses C04 `PropertyTrack` (`property.define`/
  `property.keyframe` on `target_id=clip_id`, `target_property=volume`,
  type `scalar`); C01 `render` auto-writes and full-decode-validates
  `renders/<job>.wav` when `state.audio.clips` is non-empty.

## C++ APIs for C07/C09

- `importAudioFile(path, assetId)` -> metadata JSON (also invoked by the C01
  `audio.import` operation).
- `generateWaveformForAsset(projectId, assetId, buckets=256, branch="main")`.
- `mixProjectAudio(projectId, timelineId="", startUs=0, endUs=0, branch="main")`.
- `audioTransportPlay/audioTransportSeek/audioTransportStop` and
  `audioTransportState`.
- `audioProjectSync(projectId, clipId, timelineUs, fps="24", branch="main")`.
- `mixPlaybackToWav(projectId, timelineId, outWavPath, startUs=0, endUs=0,
  branch="main")` and `exportProjectAudio(projectId, timelineId, wavPath,
  startUs=0, endUs=0, branch="main")` / `exportAudioFromState(...)`.
  `AudioExportResult` fields: `ok`, `error`, `path`, `sha256`, `mix_hash`,
  `frames`, `bytes`, `sample_rate=48000`, `channels=2`, `duration_us`,
  `duration_ms`, `clipped_samples`, `peak`, `rms`, `clip_count`,
  `full_decode`, `elapsed_ms`.

C09 export integration: call `mixPlaybackToWav`/`exportProjectAudio` for
audio tracks, or let C01 `render` write/validate `renders/<job>.wav` and
include the `audio_*` fields in the render record (`audio_path`,
`audio_sha256`, `audio_mix_hash`, `audio_frames`, `audio_duration_us`,
`audio_sample_rate`, `audio_channels`, `audio_full_decode`; validated event
also carries `audio_samples`). Existing audio-free render records are
unchanged.

C07 video-editor integration: use C01 operations `audio.import` (args
`asset_id`/`song_id`, `path`), `audio.clip` (args `action` add/update/trim/
move/delete, `timeline_id`, `clip_id`, `asset_id` on add, starts/ends,
`volume`, fades, `new_timeline_start_us` on move), `audio.annotation`
(`project_id`, `operation_id`, `annotation_id`, `asset_id`, `bpm`,
`offset_us`, `beats_per_bar`, `range_end_us`, `beats`, `lyrics`,
`reused_from`). Timeline clips are visible in both `state.audio.clips` and
`state.timelines[timeline_id]`; annotation content hash is independent of
project id/version/reused_from so reuse compares equal.

## Console `creative` subcommands

`creative audio import <project> <op-id> <author> <asset-id> <path>`,
`clip-add <project> <op-id> <author> <timeline> <clip> <asset> [key=value...]`,
`clip-update`, `clip-trim`, `clip-move`, `clip-split`, `clip-delete`, `annotation`,
`annotation-delete`, `waveform <project> <asset> [buckets]`,
`mix <project> [timeline] [start_us] [end_us]`,
`seek <project> <clip> <timeline_us> [fps]`,
`play`, `transport-seek`, `stop`, `export <project> <timeline> <wav-path>`.
All persistent mutations route through `CreativeKernel::submit`.

## Lua global `creative.*` bindings

`creative.audio_import`, `creative.audio_clip`, `creative.audio_annotation`
(submit convenience tables matching C01 args), `creative.audio_waveform`,
`creative.audio_mix`, `creative.audio_seek`, `creative.audio_play`,
`creative.audio_transport_seek`, `creative.audio_stop`,
`creative.audio_export`. Read/transport functions return result tables with
`ok`/`error` and their stats/fields; all mutations use validated C01
operations/history.

## C02 native capabilities

Registered by `creative-service.cpp`: `creative.audio_import`,
`creative.audio_clip`, `creative.audio_annotation`, `creative.audio_waveform`,
`creative.audio_mix`, `creative.audio_seek`, `creative.audio_play`,
`creative.audio_transport_seek`, `creative.audio_stop`,
`creative.audio_export`. Existing config-owned names are preserved (skip if
already registered).

## Events and verification contract

Exact `events.jsonl` event names, fields, numeric semantics, negative
contracts, deferred scope and runtime scenario assertion matrix are in
`docs/evidence/creative-c08/c08-contract.md`; fixtures are
`docs/evidence/creative-c08/{tone_a.wav,tone_b.wav,corrupt.wav}` and scenarios
are `devscripts/scenarios/creative_c08_demo_v1.json` (main visible demo) and
`creative_c08_reload_v1.json` (separate-process reload: reopened persisted
projects, exact mix/export hashes, reusable annotation version increment).


## Human-facing Lua editor controls (C08 UI slice)

The C07/C08 Lua editor (`scripts/apps/video-editor.luau`) now exposes audio
editing visibly: waveform bars on timeline audio clips (`audio_waveform`),
picker overlay + native Browse + drop import, BPM/beat/lyric markers, volume
and fade sliders, volume keyframe insert/drag/delete, snap toggle, split at the
snapped playhead, shared body-drag/8px-edge-trim on audio and video clips,
scrub audition through `video.preview seek audition=true` with `audio_sync`
reporting, and shared C01 undo/redo. UI events are emitted through
`video.editor action="audio_ui"` and listed in the C08 contract. Regression
vectors: `devscripts/quality/test_creative_c08_ui.py` (static + 14 mutations)
and `devscripts/scenarios/video_editor_audio_controls_v1.json`.


Runtime proof for the human-facing Lua controls: `video_editor_audio_controls_v1`
run `20261216_173458` on generation 1342 PASS 62/62; evidence record
`evidence-2767789af967` is proven; see
`docs/evidence/creative-c08/c08-ui-runtime-evidence.md` and persisted metrics
`docs/evidence/creative-c08/c08-ui-runtime-metrics-20261216_173458.md`.
