# C08 human-facing video-editor audio controls — runtime evidence

Status: runtime-proven visible UI slice; no Gate 1/Gate 2 or human listening/feel
acceptance claim. Backend proof remains the gen1332 C08 evidence in
`c08-runtime-evidence.md`.

## Build / publication identity

- Published generation: `1342`
- DLL: `build/game/generation-1342/game-g1342.dll`
- DLL sha256: `4b9b689dbbb4669f655f1de9711685f47b26b652f18df29896273f94e8be8353`
- `build/game/current.json` changed source for gen1342: `src/luau/luau-script-host.cpp`;
  C08 kernel/service/commands objects were cached from the prior integration
  build sequence (their new strings `creative.audio.clip.split`,
  `creative.timeline.clip.trimmed`, `audio.clip split requires new_clip_id` are
  present in the published DLL). Exact `audio_waveform/audio_ui/audio_sync`,
  `video.preview seek audition=true`, `video.media pick_music` natives and the
  Lua editor controls were exercised by the visible run below.
- Runtime editor script loaded: `scripts/apps/video-editor-c07.luau`, source
  hash `31d138c4571cf61f8fdf68860589860ad64bf3a4191d11b815c8f6553f5082e6`
  (native launcher prefers this C07/C08 copy when present; both
  `video-editor.luau` and `video-editor-c07.luau` carry the C08 controls and
  `test_creative_c08_ui.py` checks both).
- Build friction observed and recorded: repeated shared-build failures were in
  cross-owner files (`src/replay/replay-world.cpp`, `src/creative/creative-video.cpp`,
  `src/luau/luau-script-host.cpp`), not C08; build notes `aca907232892` and
  `a0dad5520bfe` were queued for C08 attempts. The actual publishing attempt
  `game-dll-20261216T171556568541Z-571ebe` published gen1342 from another
  request's snapshot, which already contained the saved C08 sources. No C08
  source compile error remains.

## Visible scenario

- Scenario: `devscripts/scenarios/video_editor_audio_controls_v1.json`
- Run: `20261216_173458` (isolated visible RPG Grasslands, pinned gen1342)
- Verdict: PASS 62/62 assertions, execution_complete=true
- Result: `logs/2026-12-16/20261216_173458/scenario-results/video_editor_audio_controls_v1-scenario-video_editor_audio_controls_v1-12882eee.json`
- Client journal: `logs/2026-12-16/20261216_173458/client-01/events.jsonl`
- Server journal: `logs/2026-12-16/20261216_173458/server-01/events.jsonl`
- Proof record: `evidence-2767789af967` (`result=proven`, issue
  `issue-5bff685c4248`)
- Persisted measurement report:
  `docs/evidence/creative-c08/c08-ui-runtime-metrics-20261216_173458.md`

## Observed behavior (exact events)

- Import: first WAV via media drop -> `audio_editor.media.imported` +
  `creative.audio.clip.added` audio1 track audio + `video_editor.audio.file.imported`
  source=drop. Second WAV via visible picker overlay (`video_editor.audio.picker.opened`
  candidate_count=1 recent_count=1) -> candidate click -> `file.imported`
  source=picker, clip audio2 track audio2 (two simultaneous audio clips).
- Waveform: `video_editor.audio.waveform.rendered` asset music1 bucket_count=64
  peaks_rendered=64 generation_ms=17 display_ms=18; asset music2
  generation_ms=4 display_ms=5; both backed by `audio_editor.waveform.generated`.
- BPM/lyric: tempo.changed bpm="125" beat_count=21 lyric_count=0 elapsed_ms=17;
  lyric.added text="la" lyric_count=1 snap_kind=beat time_us=0.
- Scrub audition: clicking empty lane at x=602 (~2.0s) snapped to beat
  1,920,000us; `audio_editor.transport.started` engine_ready=true playing=true
  source_us=1920000 clip audio2; `audio_editor.sync.verified` clip audio1
  timeline_us=1920000 sample 92160 frame 115 source_sample 92160 sync_error 0;
  `video_editor.audio.audition` mode=scrub source_us=1920000 output_frame=115
  sync_error=0 playing=true audio_ok=true elapsed_ms=6.
- Volume keyframes: insert at 1,920,000us (vkf1, elapsed_ms=15), dragged to
  beat 2,880,000us (elapsed_ms=23), deleted (elapsed_ms=15), with canonical
  `creative.keyframe.created/updated/deleted` events.
- Volume/fades: volume=0.8010753393173218 (elapsed_ms=16); fade_in_us=1,989,247
  (elapsed_ms=19); fade_out_us=1,505,374 (elapsed_ms=18); canonical
  `creative.audio.clip.updated` events; no duplicate no-op submissions.
- Snap: `video_editor.audio.snap.changed` enabled=false then enabled=true.
- Split: at snapped 1,920,000us beat -> `video_editor.audio.split.committed`
  elapsed_ms=22 snap_kind=beat + `creative.audio.clip.split` creating audio1s1
  (left 0..1.92s, right 1.92..10s, fade_in/out clamped, volume preserved).
- Mouse drag/trim: audio2 drag body from 0 to snapped beat 480,000us
  (`video_editor.audio.drag.committed` elapsed_ms=607, snap_kind=beat) +
  `creative.audio.clip.moved`; edge trim in to 960,000us
  (`video_editor.audio.trim.committed` elapsed_ms=642 snap_kind=beat) +
  `creative.audio.clip.trimmed`. elapsed_ms is pointer-down-to-release including
  the scenario's scripted pointer hold pacing (~180ms down + 220ms move + release
  wait); pure submit/update costs are captured by the non-drag controls above.
- Undo/redo: shared undo button -> `creative.operation.undone`, redo ->
  `creative.operation.redone` (restored/removed trim revision).
- Negative: unsupported non-WAV drop (README.md) rejected via
  `video_editor.edit.rejected` reason_code=unsupported-audio-format with no
  `audio_editor.media.import.failed` (WAV-first precheck; 0 failed imports) and
  no `creative.operation.rejected`; no `luau.script.failed`, no
  `luau.api.denied`, no `video_editor.export.failed`, no `process.crash`.
- Save/close: `video_editor.project.saved` revision 23 then
  `video_editor.app.close_requested`.

## Measured timings (gen1342, run 20261216_173458)

- Waveform generation/display: 4-17ms generation, 5-18ms display (64 buckets,
  10s 48kHz stereo WAV).
- UI edit commit round-trip (`video_editor.audio.*` elapsed_ms including submit
  + C01 persistence): tempo 17ms; lyric 0ms (unmeasured); keyframe 15/23/15ms;
  volume 16ms; fades 19/18ms; split 22ms; scrub audition 6ms with sync_error 0.
- Drag/trim pointer gesture totals: 607/642ms as defined from pointer-down to
  accepted release under scripted input pacing; the underlying C01 updates are
  in the same ~15-23ms range.
- Playback sync mapping: source_us 1,920,000 -> sample 92,160 / output frame 115
  at 60fps, exact rational sync_error 0.

## Offline regression / mutation

- `python devscripts/quality/test_creative_c08_ui.py` -> PASS static contract,
  15/15 mutations detected (including runtime `video-editor-c07.luau` drag hook).
- `python devscripts/quality/test_creative_c07.py` -> PASS static contract,
  15/15 mutations detected; C07 widget IDs/coordinates preserved.
- `spec-lint --changed`: 0 errors; `check-json-contracts.py --changed`: PASS;
  `check-reference-coverage.py`: 31/31 consumed; `check-control-coverage.py`: PASS.
- Initial visible attempts (runs 20261216_171936, 172158, 172400, 172524) were
  blocked/inconclusive for environment/script issues now fixed: first client
  handshake timeout under concurrent runs; picker forward-reference nil;
  tempo empty-lyrics serialized as object; duplicate slider no-op submits. The
  final clean run 20261216_173458 passed with no debug events and stable script
  source hash.
