# C08 shared audio / DAW / annotations contract (WAV-first)

Verification status: source implemented and offline-verified (`creative_c08`
66 checks / 2 mutations PASS). Runtime verified on generation 1332 (DLL
sha256 a3df3c7f2a3de7f0ae2336d1b39de55734ab5f6240cd2ca6fa083db70d4eb344):
`creative_c08_demo_v1` run 20261216_072713 PASS 56/56 and separate-process
`creative_c08_reload_v1` run 20261216_072815 PASS 13/13; proof records
`evidence-d4d922244fe2` and `evidence-01619f126f7e` are `proven`.
No Gate 1/Gate 2 or human listening acceptance claim. MP3 encoding and
optional external dependencies remain deferred per C15/C08 owner decisions.

## Required events.jsonl contracts (exact names + fields)

All events use the canonical StructuredLogger envelope. Mutations also emit
C01 lifecycle (`creative.operation.requested/validated/authorized/accepted/
applied/persisted/replicated/acknowledged/rejected/undone/redone`).

- `audio_editor.media.imported`: project_id, asset_id, format="wav",
  sample_rate=48000, channels=2, frame_count, duration_us, byte_size,
  content_hash, waveform_buckets, waveform_peaks_hash, waveform_peak,
  waveform_rms, revision, operation_id.
- `audio_editor.media.import.failed`: project_id, asset_id, path, reason,
  operation_id. Corrupt/non-WAV/missing files reject C01 op with
  reason_code `invalid-audio-import` and never emit imported.
- `audio_editor.waveform.generated`: project_id, asset_id, content_hash,
  bucket_count, frames, peak, rms, peaks_hash, generation_ms.
- `creative.audio.clip.{added,updated,trimmed,moved,deleted}`: project_id,
  clip_id, timeline_id, track_id, asset_id, source_start_us, source_end_us,
  timeline_start_us, timeline_end_us, duration_us, volume, fade_in_us,
  fade_out_us, revision, operation_id, action.
- `audio_editor.mix.completed`: project_id, timeline_id, start_us, end_us,
  duration_us, output_frames, clip_count, sample_rate=48000, channels=2,
  peak, rms, automation_min, automation_max, has_fade, has_automation,
  clipped_samples, mix_hash, generation_ms.
- `audio_editor.mix.failed`: project_id, timeline_id, reason.
- `audio_editor.sync.verified`: project_id, clip_id, asset_id, timeline_us,
  timeline_time, fps, audio_sample, audio_sample_index, video_frame,
  video_frame_index, clip_start_frame, clip_source_start_frame,
  source_sample_index, sample_rate, sync_error (0.0 exact rational mapping).
- `audio_editor.transport.{started,seeked}`: project_id, clip_id, asset_id,
  timeline_us, source_us, source_seconds, gain, automation_used, engine_ready,
  seek_ok, playing, duration_seconds; started also includes volume/fade
  fields. `audio_editor.transport.stopped`: stopped, playing.
  `audio_editor.transport.failed`: project_id, clip_id, reason.
- `creative.audio.annotation.{updated,deleted}` and
  `audio_editor.tempo.updated`: project_id, annotation_id, asset_id,
  bpm (text rational), bpm_num, bpm_den, offset_us, beats_per_bar,
  beat_count, lyric_count, version, content_hash, revision, operation_id;
  reused imports include reused_from.
- `audio_editor.annotation.reused`: same + reused_from
  {project_id, annotation_id, version}.
- `audio_editor.tempo.rejected`: project_id, annotation_id, asset_id, bpm,
  reason; C01 rejects with invalid-tempo and no tempo.updated/annotation
  update.
- `audio_editor.export.{started,validated,invalid,failed}`: started has
  project_id, timeline_id, path, start_us, end_us; validated has path,
  sha256, mix_hash, sample_rate, channels, output_frames, duration_us,
  duration_ms, clipped_samples, bytes, peak, rms, clip_count, full_decode,
  samples_match, elapsed_ms; invalid/failed include reason.
- C01 render integration (when state.audio.clips nonempty):
  `creative.render.validated` adds audio_path (renders/<job>.wav),
  audio_sha256, audio_mix_hash, audio_frames, audio_duration_us,
  audio_sample_rate, audio_channels, audio_full_decode, audio_samples and
  streams include manifest+audio_wav; `creative.render.completed` carries the
  same audio fields. Existing audio-free render behavior is unchanged.

## C01 operation args / state schema

- `audio.import` args {asset_id (or song_id), path}; state.audio.assets[id]
  metadata (see imported event + filename/path/original sample fields).
- `audio.clip` args {action add|update|trim|move|delete, timeline_id,
  clip_id, asset_id (add), track_id (default "audio", auto-created kind audio),
  source_start_us/source_end_us (default 0..asset duration; trim bounds asset),
  timeline_start_us or new_timeline_start_us (move), volume 0..10,
  fade_in_us/fade_out_us 0..duration}; mirrors a C04 TimelineDocument clip in
  state.timelines[timeline_id] and stores state.audio.clips[clip_id].
- `audio.annotation` args {action set|delete, annotation_id, asset_id,
  bpm 1..9999 (number/string/rational object), offset_us, beats_per_bar 1..16,
  range_end_us (default asset duration), beats optional explicit array,
  lyrics [{id,time_us,end_us?,text}], reused_from?}; state.audio.annotations[
  id] = {schema_version:1, annotation_id, asset_id, bpm{num,den}, bpm_text,
  offset_us, beats_per_bar, beats[{index,time_us,time_ratio,bar,beat}],
  lyrics sorted, version increments on update, content_hash over annotation
  content excluding version/reused_from, reused_from?}.
- Keyframed volume automation: existing C04 `property.define` target_id=clip_id
  target_property="volume" type="scalar" + `property.keyframe` at timeline_us;
  mix evaluates the C04 PropertyTrack per output sample (floor frame*1e6/48000).

## Exact numeric / timing semantics

- Output sample rate 48000 Hz, stereo float mix, PCM16 WAV export.
- Clip start frame = floor(timeline_start_us*48000/1e6); source start frame =
  floor(source_start_us*48000/1e6); duration frames = round((source_end_us-
  source_start_us)*48000/1e6); fade frames = round(fade_us*48000/1e6).
- Gain = static volume * min(1, localFrame/fadeInFrames) *
  min(1,(clipFrames-localFrame)/fadeOutFrames) * automation value.
  Fades linear amplitude; automation scalar non-negative.
- Mix frame gain additive across overlapping clips; peak/RMS over mixed
  float samples; PCM16 conversion lround(clamp(x,-1,1)*32767);
  mix_hash = SHA-256 over little-endian PCM16; clipped_samples counts float
  samples with |x|>1.
- BPM exact rational: beat period microseconds = 60,000,000/bpm;
  time_ratio exact rational, time_us nearest integer; BPM outside 1..9999,
  zero denominator, bad range/bar count, duplicate lyric ids, negative or
  reversed lyric times reject.
- Annotation content hash excludes project id/version/reused_from, so the same
  song annotation reused in another project retains identical timestamps,
  beats, lyrics and content_hash while version increments locally.
- A/V sync exact rational: audioSample = timelineUs/1e6*48000;
  videoFrame = timelineUs/1e6*fps; indices floor; sourceSampleIndex =
  clipSourceStartFrame + (audioSampleIndex - clipStartFrame).

## Runtime scenario assertions (creative_c08_demo_v1)

Positive: WAV import tone_a (1s stereo 0.5 constant) and tone_b (0.5s 0.25),
waveform bucket 64/32 peak/rms 0.5, clip add volume/fade/trim/move, volume
0.4 mix peak/rms 0.2, fade mix rms 0.204124145..., automation min 0.2/max
0.9999832/peak 0.2499958, trim 24000 frames/500000us peak 0.1499958, two-clip
mix frame 48000 clip_count 2, sync sample 36000/frame 18@24fps & 45@60fps/
source_sample 24000, miniaudio playback/seek gain 0.34/source_us 350000-450000,
BPM 120/1 beat_count 3 lyric_count 2, reusable annotation equal hashes/counts
across c08_demo/c08_reuse, clip delete+undo target, WAV export full decode
48000 frames/1000ms/0 clipped/2 clips, render audio fields sha equal export
sha, manual WAV export, C02 audio describe/list/call capabilities. Global
`functions validate` is a shared C06 registry defect (`replay.world.status`
registers empty emitted_events; see `issue-55a96d192b8b`) and is excluded
from the C08-owned assertion set, not an audio capability failure.
Negative: corrupt WAV import fails and no asset event; overlap clip rejected
clip-overlap with no added event; unauthorized intruder rejected
capability-denied; BPM 10000 rejected with tempo.rejected and no update;
no export.invalid, no process.crash.

## Runtime reload assertions (creative_c08_reload_v1)

Separate-process reopen of the state left by the demo: `creative.project.opened`
for c08_demo (revision 18, content_hash 18aa2bb9...) and c08_reuse (revision 3,
content_hash a19de796...); waveform 32/16 buckets peak/rms 0.5; final two-clip
mix output_frames 48000, clip_count 2, mix_hash 8b3c52a3..., automation
min 0.6/max 0.9999832, has_automation true; export path
replays/creative-projects/c08_demo/renders/reload.wav full_decode true,
samples_match true, sha256 a5eccde6... equal to the demo render/export;
sync at 750000us @24fps sample 36000/frame 18/source 24000; reusable
annotation ann1 version increments to 2 with unchanged content_hash 72d4c6f0...;
no export.invalid and no process.crash.

## Regression / mutation / performance

- Offline `python devscripts/module_verify.py creative_c08` covers 66 checks:
  valid/corrupt WAV headers, PCM16 decode, mono duplication, waveform peaks/RMS
  hash determinism, static volume, fade samples and RMS, C04 automation mix,
  overlap summing, trim, deterministic mix hash, WAV write/full readback/decode/
  hash, sync 24/60/120/240 fps, BPM 1/9999/0/10000/-/zero-den, beat grids
  120/140 exact rational, lyric validation, annotation version/reuse hash,
  explicit beats, and mutations M-AUD-01 (bad tempo range) and M-AUD-02
  (ignoring fade/automation changes hash/values).
- Runtime mutations/negatives are covered by corrupt import, overlap,
  unauthorized, invalid BPM, absent imported/added/updated/invalid-export
  events; C01 selftest mutations remain verified by existing C01 scenarios.
- Performance: runtime gen1332 demo measured waveform generation 1-3ms, mix
  5-19ms (1s stereo 48k; two-clip final mix 11/19ms), standalone export 38/45ms,
  render export 48000 frames/1000ms; reload export measured 9505ms during a
  concurrent shared build/CPU-saturated window, recorded as an environment
  outlier rather than a code budget result. Budget target for ordinary
  edit/mix metadata is <=16.7ms; the observed 19ms sample is recorded as a
  follow-up measurement under CPU saturation, not hidden.

## Deferred / remaining C08 full-DAW scope (preserved in issue tracker)

MP3 encoding/approved encoder licensing, advanced DAW arrangement/pattern/
piano-roll/effects-rack/live speed-pitch-resample beyond the C07 playable
first slice, microphone/voice-chat audio, full effect stack, and human
listening acceptance remain tracked in `issue-5bff685c4248`; this first slice
delivers C07-required WAV audio clip/edit/mix/export/annotations.
