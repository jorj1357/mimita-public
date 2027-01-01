# Audio voice lifetime

## R-AUDIO-VOICE-THREAD-01 — Serialize voice lifetime operations

The audio service owns the active voice collection and miniaudio handles.
Playback, owner stop, stop all, queries, listener updates, frame cleanup and
device shutdown must observe a consistent service state. Operations arriving
from the client and listen-server threads must never mutate or traverse the
collection concurrently. Device shutdown must finish after in-flight service
operations, and later playback must respect the disabled device state.

Existing owner and reuse map
- `src/audio/audio.cpp` owns the voice collection and device.
- `AudioManager` and `audioUpdate` are the service entry points.

Ordering and failure
- Serialize service operations across their complete voice lifetime access.
- Preserve stop-before-release and existing owner retrigger behavior.
- A failed initialization must release any resources already initialized.

Proof
- Good `audio.voice_started` followed by `audio.voice_finished` or
  `audio.voice_stopped` for exercised voices, with client and listen-server
  activity overlapping.
- Bad access violations, invalid voice access, or a voice used after shutdown
  must be zero during the measured run. Missing lifecycle evidence leaves
  runtime verification open.
- Baseline issue-cf822be7f4c9 has two access violations at the same vector
  erase instruction in generation 1760, with cleanup and owner-stop callers.

## Decision log
- 2026-12-31, issue-cf822be7f4c9, ctx-3d726017d33d — Serialize the existing
  service boundary. A lock around erase alone would leave insertion and
  traversal racing. Moving all calls to a command queue would change timing
  and synchronous query semantics. Verify overlapping playback and cleanup
  with pinned runtime journals and zero access violations.
