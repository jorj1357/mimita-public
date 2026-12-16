# C08 input-format investigation (WAV-first decision preserved)

Status: investigation complete for the C08 human-facing editor slice; no new
dependency or decoder added. The editor keeps WAV as the only accepted first-
slice import format and rejects other extensions/content with
`invalid-audio-import` / `audio_editor.media.import.failed`.

## Observed existing owners

- `src/audio/miniaudio-impl.cpp` defines `MINIAUDIO_IMPLEMENTATION` for
  miniaudio v0.11.23 and does not define `MA_NO_WAV`, `MA_NO_FLAC` or
  `MA_NO_MP3`; those built-in decoders are compiled into the existing audio
  owner.
- `src/audio/audio.cpp::decodeAudioToPCM` calls `ma_decoder_init_file` with
  `ma_format_s16`, 2 channels and the requested 48 kHz resampling target. It is
  therefore capable of decoding built-in WAV, FLAC and MP3 streams without a
  new library.
- `src/audio/music-manager.cpp` accepts mp3/wav/ogg/oga/opus/flac/aac/m4a/
  aif/aiff/caf/wma extensions for playlist browsing. Its direct/built-in set is
  mp3/wav/flac; other extensions use the existing FFmpeg predecode cache
  (`music-manager.cpp` predecode path) rather than a direct C08 decoder.
- C08 `src/creative/creative-audio.cpp::importAudioFile` intentionally probes
  WAV RIFF headers (`parseWavHeader`) before `decodeAudioToPCM`; this is the
  WAV-first slice contract and ensures corrupt/non-WAV input has explicit
  failure events and no asset state.
- C07/C08 runtime fixtures are WAV PCM16: `docs/evidence/creative-c08/tone_a.wav`
  (1 s stereo 48 kHz), `tone_b.wav` (0.5 s stereo 48 kHz) and
  `docs/evidence/creative-c07/c07_music.wav` (10 s mono 8 kHz decoded to 48 kHz
  stereo).

## Decision

Keep WAV-first for this implementation. No new decoder or external dependency is
added. The UI file picker/drop path accepts `.wav` and displays an
explicit unsupported-format rejection otherwise. Built-in FLAC/MP3 support is
recorded as a possible follow-up using the existing miniaudio owner only after
content-probe fixtures, error-contract tests and license/product review; OGG/
Opus/AAC/M4A remain dependent on the existing FFmpeg predecode path and are
not part of this slice.
