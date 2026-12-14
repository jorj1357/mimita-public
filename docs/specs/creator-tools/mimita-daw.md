# MiMITA Music Editor and DAW

**Purpose:** specify an in-app multitrack audio editor for composing, arranging,
editing, and exporting music inside MiMITA.
**Audience:** audio, creator-tool, collaboration, and accessibility
contributors.
**Status:** DRAFT — target contract; implementation and performance proof
pending.
**Does not:** replace game music playback, claim parity with every commercial
DAW, or make sharing/collaboration a prerequisite for local creation.

## Vision

People can create a complete song inside the same MiMITA application they use
to play, edit video, and create worlds. A beat-grid-first workflow makes the
first loop quick to build; track lanes, piano-roll editing, automation, and
non-destructive clips support detailed work. The project is usable offline and
does not require an account or upload.

Live co-creation is a desired future capability: participants should be able
to work in one shared project rather than repeatedly sending whole files back
and forth. This depends on a reliable local project format, audio timing,
conflict handling, permissions, and network recovery.

## Product contract

- Import user-selected audio, show codec/metadata/errors, preserve the original,
  and create a project-owned reference or managed copy with an explicit relink
  path. The current music chooser extension inventory in
  `src/audio/music-manager.cpp` is a candidate input matrix: `mp3`, `wav`,
  `ogg`, `oga`, `opus`, `flac`, `aac`, `m4a`, `aif`, `aiff`, `caf`, `wma`,
  `mp2`, `ac3`, `eac3`, `mka`, `mp4`, and `ape`. Extension filtering is not
  proof the decoder accepts a file; probe and decode content, and identify an
  unsupported codec clearly.
- Provide a beat-grid arrangement, step sequencer, piano roll, named audio and
  instrument tracks, and a simple mixer. Arrange clips, notes, sample patterns,
  generated instruments, and automation with trim, split, move, loop, gain,
  mute/solo, undo/redo, and non-destructive save/reopen.
- Set tempo from 1 through 9999 BPM inclusive. Use integer/rational beat-time
  conversion so tempo changes do not accumulate floating-point drift. Support
  independently editable time signature, snap, loop range, and playhead.
- Provide sine and square generators, plus a small installed starter library
  of drums and instruments. Every bundled asset records source and license;
  missing or unsupported content is visible and never silently substituted.
- Edit imported audio speed and pitch independently, with preview and clear
  duration/quality feedback. Source media remains unchanged.
- Export a WAV master and the same arrangement as MP3 at 128 kbps CBR. Report
  actual format, rate, channels, duration, encoder, and validation result.
  MP3 encoding must use an approved, reproducibly available encoder whose
  licensing is documented before implementation.
- Keep import, waveform analysis, rendering, and encoding off the interactive
  game thread. While playback/editor work is active, measure against the
  integrated 240 FPS client and fixed 60 Hz simulation budgets.
- Luau may automate approved DAW editing actions through the transactional
  editor-automation API defined by the code-editor and Luau specs; it cannot
  access files or devices directly or bypass undo/validation.

Live co-creation and public music discovery are later capabilities. Do not
make local projects, imports, playback, or exports depend on an external
service.

## Evidence contract

### Good events

| Event | Emitted when | Required fields | Proof meaning |
|---|---|---|---|
| `audio_editor.project.opened` / `.saved` | A DAW project loads or its revision commits | `project_id`, `revision`, `content_hash`, `track_count`, `result` | The project is identified and persisted |
| `audio_editor.media.imported` | An imported asset is decoded and attached | `project_id`, `media_id`, `source_hash`, `codec`, `sample_rate`, `channels`, `duration_ms`, `result` | The selected source is usable and traceable |
| `audio_editor.transport.started` | Playback starts at the selected musical position | `project_id`, `bpm`, `time_signature`, `beat`, `sample_position` | Beat and audio clocks agree |
| `audio_editor.export.validated` | An export passes container inspection and full decode | `project_id`, `path`, `sha256`, `format`, `bitrate_kbps`, `sample_rate`, `channels`, `duration_ms`, `validation` | The output is a usable file with declared settings |
| `audio_editor.voice.preset.applied` | A generated actor voice preset is rendered or previewed | `preset_id`, `voice_revision`, `text_hash`, `duration_ms`, `result` | Voice generation is connected to the DAW without duplicating voice ownership |

### Bad events

| Event | Emitted when | Required fields | Proof meaning |
|---|---|---|---|
| `audio_editor.media.import.failed` | A selected file is unsupported, corrupt, or unreadable | `project_id`, `path_hash`, `reason`, `codec_if_known` | Failure is explicit and the project remains intact |
| `audio_editor.project.save.rejected` | Validation or storage prevents a save | `project_id`, `revision`, `reason` | The last valid revision remains recoverable |
| `audio_editor.tempo.rejected` | BPM is non-finite or outside 1..9999 | `project_id`, `requested_bpm`, `reason` | Invalid tempo cannot corrupt timing |
| `audio_editor.export.failed` / `.invalid` | Encoding or full-decode validation fails | `project_id`, `job_id`, `format`, `reason`, `partial_path` | No partial/corrupt file is reported as complete |
| `audio_editor.performance.budget_exceeded` | The stated editor workload violates an integrated game limit | `run_id`, `frame_samples`, `frames_over_4_167_ms`, `server_ticks`, `ticks_over_16_667_ms`, `hard_snapshot_timeouts`, `stalls_over_100_ms`, `max_frame_ms`, `max_tick_ms`, `largest_scopes` | A client frame exceeded 4.167 ms, fewer than 99.99% of server ticks met 16.667 ms, or a hard timeout/stall occurred |

### Accuracy indicators

- BPM accepts every integer from 1 to 9999 and rejects values outside that
  range; over a 10-minute generated click track, beat placement error is at
  most one output sample relative to the rational tempo clock.
- WAV and MP3 exports both decode completely; MP3 reports 128 kbps CBR and
  decoded duration differs from the arrangement by no more than encoder
  padding documented in the export report.
- Import and reopen preserve clip positions, tempo, pitch/speed settings,
  track order, and source identity; undo then redo restores the same hash of
  project state.
- Audio editor workload records every frame and tick in the declared run;
  every client frame is <=4.167 ms, at least 99.99% of authoritative server
  ticks are <=16.667 ms, and there are zero hard snapshot timeouts or server
  stalls above 100 ms under the integrated performance spec.

## Acceptance

1. Exercise every extension in the existing input inventory with a valid
   sample and a corrupt sample; decode the valid content, produce a specific
   useful error for the corrupt content, and preserve the original file.
   Place imported audio on a track, change speed and pitch independently,
   save, close/reopen the project, and hear the same edit.
2. Build a short musical arrangement using sine and square generators and
   installed licensed drum/instrument samples, set BPM to both endpoints (1
   and 9999), and verify the beat grid and transport against sample positions.
3. Export that arrangement to WAV and MP3 128 kbps CBR; fully decode each file,
   inspect metadata, reopen them in MiMITA, and listen to the resulting song.
4. Record subjective listenability review separately from format validation;
   a valid file alone does not prove that it sounds like a song.
5. Exercise missing media, unsupported input, corrupt input, save failure, and
   export failure. The previous valid project and source files remain intact.
6. Run the stated DAW workload in the same MiMITA executable. Every client
   frame must be <=4.167 ms, at least 99.99% of authoritative server ticks
   must be <=16.667 ms, and hard snapshot timeouts or stalls above 100 ms must
   be zero. Report the full frame-time distribution and server tick evidence.
7. Have a first-time creator produce an eight-bar drum/bass/melody loop with
   the step sequencer and piano roll. Record the task completion, missed or
   misapplied actions, audio underruns, and human judgment of editing clarity.

## Product principles

- Creation and local saving work without account rewards or pressure to publish.
- People can export their work in documented, portable formats where practical.
- Collaboration is opt-in and shows who can edit, listen, or export.
- Samples, presets, and voices expose their licenses and provenance.
- Resource use and latency are measured on low-capability devices.

## Decision log

### 2026-12-14 — Author weapon sound variants in the in-game audio editor

Decision: The in-game audio editor should support a creator workflow for
weapon sounds: clone an existing sound into a new editable asset, combine or
layer multiple sound assets into one result, trim the result, preview it, save
it as a distinct asset, and select that asset from the weapon's JSON
configuration. Keep the original sound unchanged. For the remote shotgun audio
request, the editor workflow complements per-weapon remote playback controls
and clip offsets; remote playback remains owned by the weapon/audio runtime.

Rationale: The user wants to control the remote shotgun sound and create
alternatives by copying the existing sound and combining it with other audio,
all from inside MiMITA. A clear before/after result is: before, remote NPC
gunfire repeatedly plays the same long shotgun clip; after, the weapon JSON
controls remote playback and its clip window, and the creator can make/select
shorter combined variants in the in-game audio editor.

Evidence/context: User request recorded in issue `issue-5497c63600c2` on
2026-12-14. Exact desired shotgun clip example: `start_seconds=0.01`,
`end_seconds=0.02`. This is an authoring requirement, not evidence that the
editor or remote playback supports it today.

Proof direction: In the editor, clone the source without modifying it, combine
two selected sounds, trim and preview the result, save/reopen it with the same
content hash, and select the resulting asset in shotgun JSON. In a pinned
two-client run, the remote actor plays that asset using the configured clip
window while local shooter audio remains correct. The issue owner must split
or sequence editor authoring and remote runtime integration if their existing
owners require separate implementation passes.

### 2026-12-04 — Apply the integrated Creator Studio performance target

Decision: DAW playback and editing must meet the named-workload 240-FPS
client and fixed 60-Hz simulation gates: 4.167-ms maximum frame time, at least
99.99% of server ticks at or below 16.667 ms, zero hard snapshot timeouts,
and zero stalls above 100 ms. This is not a guarantee across all hardware;
the target hardware and workload must be recorded.

Rationale: the Creator Studio goal requires audio editing and playback to keep
the game's performance targets while import, analysis, and export stay off the
interactive game thread.

Evidence/context: user context `ctx-5762bdd1075c`; tracker
`issue-5534074d9309`.

## Live collaborative editing and content-addressed samples — 2026-12-14

Each DAW participant keeps a local draft and can inspect the single
host-authoritative project revision. Clients submit typed note, automation,
track, clip, and mixer operations with stable operation IDs, resource/revision
IDs, and base revisions. The host validates permissions, bounds, compatible
timeline state, sample availability, and base revision before ordering and
broadcasting an accepted operation. Same-property conflicts preserve both
drafts and route through the shared live-revision resolution flow.

Samples are identified by content hash, independent of display name and local
path. A host may request an authorized upload or a client may request a
download; verified bytes are published to the project asset set and clients
fetch the referenced hash through the shared project transfer path. Show
progress, destination, and reason to the user. Verify declared hash, file type,
license/provenance, and size limits; hash equality proves byte identity only,
not that content is safe. A missing sample is explicit and never silently
substituted. Live collaboration and transfer use the world-project and live
revision owners; the DAW does not invent a second network protocol.

Good events: `audio_editor.operation.accepted/rejected` and
`audio_editor.sample.transfer.started/completed/rejected` include project,
revision, operation, author, sample hash, validation result, transfer direction,
and progress. Acceptance has two clients edit the same shared song, transfer a
sample once by hash, resolve a same-property conflict without losing either
draft, and reopen the persisted revision offline. Bad events include a client
applying an unaccepted note, a name/path being used as sample identity, a hash
mismatch, or an invalid sample replacing valid project content.

Decision log (2026-12-14, issue `issue-421c5be1669f`): specify DAW collaboration
as host-validated operations over independently editable local drafts, and
reuse the project content-addressed asset transfer for samples. Rationale:
collaborators need one visible shared result while keeping offline work,
asset provenance, and conflict recovery. Falsifier: one participant's edit
silently overwrites another's draft or equal sample hashes resolve to different
bytes.

## Related specifications

- [In-App Video Editor](video-editor.md)
- [Distribution](../distribution/distribution.md)
- [Music playback](../music/music.md)
- [Accessibility and portability](../../architecture/accessibility/accessibility.md)
