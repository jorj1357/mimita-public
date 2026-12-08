# In-App Video Editor

**Purpose:** specify a built-in editor for turning MiMITA replays and user
media into finished videos.
**Audience:** replay, rendering, audio, UI, accessibility, and content-tool
contributors.
**Status:** DRAFT — target contract; implementation, export, and human
interaction acceptance are pending.
**Does not:** promise parity with every professional editor, publish content
automatically, or require users to sign in or upload.

## Product goal

MiMITA has one creator application inside the game. The video editor, replay
editor, map editor, and future audio tools are integrated workspaces in the
same product, not separate MiMITA Studio, DAW, and video-editor applications.
Platform builds may have different input layouts and capabilities while
sharing project formats and core workflows where practical.

A new user should be able to make a simple, shareable clip from a replay in
about five minutes. Deeper tools should be available without making the quick
path harder to discover.

The finished editor supports both a quick clip path and deep, precise creative
work. A user can choose a recent replay, compose an approximately 90-second
music-led montage, preview it smoothly, and export it locally. The intended
visual language includes skate videos, Rocket League freestyle, quickscope
montages, 4:3 framing, fisheye lenses, fast cuts, high field of view, expressive
camera motion, layered effects, and timed text. It should feel approachable
and enjoyable to use while still allowing exact control.

The editor is for anyone. Its timeline treats replay footage, music, other
audio, camera, depth of field, blur, text, transitions, and visual effects as
editable layers over one shared project clock. Every animated value can be
keyframed, interpolated with named easing or a user-edited curve, and changed
again without altering the captured replay. Effects may be stacked in any
order, including many simultaneous instances of the same effect, and each
instance's parameters can vary over time or be procedurally randomized from a
seed and explicit tick/frame interval.

The common editing operations are immediate and fluid: direct manipulation,
undo/redo, useful keyboard shortcuts, smooth timeline zoom and navigation,
clear selection, precise snapping, and continuous preview while adjusting
values. The interface may reduce preview resolution as needed to preserve
responsive interaction and legible timing feedback; it must not silently move
an edit or desynchronize sound, image, text, and effect timing.

## Project contents

A video project can refer to:

- one or more MiMITA replay ranges;
- imported video and still images;
- music, sound effects, and recorded or generated voice;
- titles, subtitles, and optional speaker labels;
- camera paths, field-of-view changes, transitions, and visual effects;
- output dimensions, frame rate, and quality settings.

Export defaults to MP4 in a local MiMITA user-data folder and to the captured
game resolution at 60 frames per second. Users can choose 1080p and set other
supported output sizes and frame rates, including 24, 60, 120, 240, and 999
frames per second. The export frame rate changes only sampling of the rendered
project timeline; simulation playback remains at its recorded fixed tick rate.
An output request at a frame rate higher than the source simulation rate
reconstructs between source ticks using the replay's interpolation rules while
keeping tick-authored events at their exact times.

The editor should preserve source files and replay data. Edits are
non-destructive project instructions until the user exports a finished file.
Projects should report missing media clearly and let the user relink it.

### Replay capture and reconstruction

From gameplay, `record_start` immediately begins a recording and `record_stop`
ends it. Both are initially available as console commands. A recent-recording
command reports the resulting replay path, and the editor can browse and open
recent replay recordings. Each recording is a compact, lossless description of
the observed gameplay: fixed-tick state and events plus the client-side visual
and audio effects needed to reconstruct what the player actually saw and
heard, including their occurrence order and timing. Replay data is the source
material, not a baked video. The editor can re-render the same events with
different camera paths, timing, framing, audio, text, and effects, and can
combine multiple replay recordings in a single project. A rendering choice
never mutates its source recording.

The capture representation preserves the smallest complete set of rules and
data needed for faithful reconstruction, not a redundant full position dump
for every rendered frame. It is lossless with respect to the recorded game and
client-visible events. Compression or derived checkpoints may reduce storage
without changing reconstructed tick state or visible effects.

### Musical timeline and synchronization

Music import supports MP3, WAV, FLAC, and OGG. On import, the editor analyzes
the complete song and proposes tempo, beat phase, and confidence, then creates
a beat grid with selectable beat, bar, and subdivisions including 1/2, 1/4,
1/6, 1/7, 1/8, 1/12, and 1/16 of a beat. The user can audition the detected
grid against a metronome, tap or adjust tempo and phase, and refine it at any
song position. The detected grid is an editable starting point; tempo changes
within a song can be represented as local tempo segments.

All audio samples, replay events, clips, camera changes, keyframes, titles,
transitions, and effects resolve against one authoritative project timebase.
Snapping to a beat or subdivision commits the same project timestamp for
every layer, with no per-track offset or accumulated rounding drift. Playback
and export evaluate the timeline at rational time positions. Simulation-tick
capture time, project time, audio sample time, and output-frame time have
explicit conversions; changing export frame rate never changes the recorded
simulation or shifts a beat.

The editor provides real-time playback and scrubbing with music and footage
locked together. Beat markers are visible on the timeline, and edits can snap
directly to the selected grid. Audio playback speed and pitch are independent
editable values.

### Persistent composition model

A video project is a versioned, non-destructive document separate from any
single replay's `.rple.json` edit. Its complete composition stores:

- `schema_version`, stable `project_id`, monotonic `revision`, and a project
  content hash;
- replay source records keyed by `source_id`, containing the source path,
  SHA-256, source tick rate, and total source ticks;
- ordered tracks with stable IDs and a track kind;
- clips containing stable IDs, `source_id`, an inclusive start and exclusive
  end source tick, a non-negative rational project start time, and positive
  rational playback speed;
- keyed, interpolated, and procedurally generated property values attached to
  timeline objects, with deterministic seeds and explicit time domains;
- audio analysis, tempo segments, beat phase, beat/subdivision markers,
  selected snapping mode, and user refinements;
- project frame dimensions, export frame rate, and output settings.

The project has console commands for immediate recording start/stop and for
finding recent recordings. Its save file is human-readable JSON, supports
Ctrl+S and autosave, and is visible in the local project folder. Revisions are
append-only under `replays/video-projects/<project_id>/` and are identified by
revision number and content hash. If concurrent writers produce more than one
head at the same revision, the store reports a conflict instead of choosing
one silently.

Project time is exact rational time. Replay source positions remain integer
simulation ticks; audio positions use sample indices; exported frames use
rational frame rates. Conversions preserve exact ordering and shared beat
timestamps and never repeatedly add rounded durations. Replay clip ranges are
non-empty and within the source's declared tick range. Every referenced replay
is checked against its recorded SHA-256 before preview or export. A missing or
changed source keeps the project editable, emits `video_editor.media.missing`,
and cannot be silently substituted. Save writes a complete validated revision
atomically; a failed save preserves the last valid revision.

## Editing experience

- Provide a timeline with selectable, draggable clips and clear track labels.
- Make the visible selection match the item that receives keyboard, pointer,
  or controller actions. A click must not activate a nearby control.
- Support trim, split, reorder, audio level, fades, titles, captions, and
  preview. Undo and redo cover edits to the current project.
- Let users select, move, and keyframe replay cameras, field of view, lens and
  depth-of-field properties, focus, blur, text, transitions, and effects
  without changing recorded gameplay. Camera rotation, FOV, speed ramps, and
  effect values interpolate continuously using named or editable easing.
- Support multiple overlapping visual and audio layers, arbitrary supported
  effect stacks, and deterministic seeded parameter randomization with
  intervals specified in project time, simulation ticks, or output frames.
- Support 4:3 and other project framing, including fisheye presentation,
  independently of the source replay's rendered view.
- Provide a responsive, shortcut-rich editing workflow with smooth timeline
  navigation, direct manipulation, beat-aware snapping, and clear playhead,
  selection, and timing feedback.
- Keep presets editable. The built-in MiMITA effects and exports are free to
  use. List included effects and disclose any external dependency or cost
  before the effect is applied or exported.
- Make subtitle timing and speaker-label visibility independently adjustable.

## Replay and media integration

Replay editing is the source of game-state footage; imported media is an
additional source. The project can combine both on one timeline. Replay
playback and export must reuse the shared replay, animation, audio, and effects
owners wherever possible rather than creating export-only copies.

The editor can consume a generated voice line from
[Live Voice Generation](../live-voice-generation/live-voice-generation.md).
It does not turn proximity voice chat into editable character dialogue.

## Rendering and responsiveness

Preview, editing interaction, and final export are separate workloads. Long
exports run without blocking the editing interface and report progress,
completion, or a useful failure reason. Where supported, exports can continue
without rendering every frame into a visible game window. During editing,
interaction and preview target 240 responsive updates per second. Under load,
preview quality and displayed pixel count may reduce before interaction
responsiveness or timeline timing feedback does. A reduced preview never
changes final export quality or timing.

Replay metadata inspection, full-file hashing, project revision reads/writes,
media import, rendering, and encoding run through bounded host jobs, never as
unbounded work on the interactive game thread. A job owns copied paths, IDs,
and values; it does not retain pointers into mutable game state. The host's
generation lease keeps the owning game code loaded until its job callback
returns. A failed queue request reports a useful error and leaves the last
valid project revision available. The same-PID hot-reload acceptance must
exercise a pending creator job across a generation request and prove that the
old callback completes or is rejected before its code generation can unload.

The integrated Creator Studio target retains the game's 240-FPS client and
fixed 60-Hz simulation while editing and exporting in the named acceptance
workload: every client frame is at most 4.167 ms, at least 99.99% of
authoritative server ticks are at most 16.667 ms, and there are zero hard
snapshot timeouts or server stalls above 100 ms. This is a target for the
declared workload and hardware, not a universal promise for every low-end
device. Record the full frame and tick distributions, export throughput,
memory use, and output quality on named representative hardware. Emit
`video_editor.performance.budget_exceeded` when any of these gates fail. Use
reduced-quality preview when needed, keep import, render, and encode work off
the interactive game thread, and preserve final export quality. Video output
frame rate is an export setting and must not change recorded gameplay or its
fixed simulation rate.

## ClipForge integration

The user-provided ClipForge CMD folder is a source of workflow and rendering
ideas. Before integration, inventory every file, preset, media dependency,
configuration input, and automation behavior. Reuse or port the local
render-plan, trimming, overlay, and encoding behavior that fits this spec; do
not make the in-game editor depend on a second user-facing Python application.

Keep external posting explicit and user initiated. Browser-profile selection,
account tokens, automatic posting, daily streaks, and repeated upload reminders
do not become default game behavior. Do not copy credentials or account
configuration into MiMITA or the repository. Any later platform upload
integration requires its own opt-in, privacy, and platform-policy design.

## Accessibility and acceptance

The editor must support keyboard navigation and controller navigation where
the platform allows it. Provide readable hit targets, scalable text, captions,
independent audio controls, reduced-motion options, and clear focus/selection
feedback.

Acceptance should include:

1. A first-time user creates a simple clip from a replay and exports it without
   an account or upload.
2. From a recent Vehicle Arena replay, the user selects a moment, adds text,
   previews it, and exports a clip while retaining the original match replay.
3. A project combines replay footage, an imported clip, music, a title, and a
   caption, then reopens with the same edits.
4. Missing media, failed export, and a long-running export are explained
   without freezing editing input.
5. The user can see which effects are included and any cost or dependency
   before use.
6. Pointer, keyboard, and controller selection do not apply edits to a
   neighboring control.
7. Record gameplay with immediate `record_start` and `record_stop` commands;
   locate and open that replay from the recent-recording list. Reconstruct its
   observed client-side effects and audio, combine it with another replay, and
   make materially different camera and timing choices without modifying
   either source.
8. Import a full-length supported music file, analyze tempo and beat phase,
   audition and refine the grid with the metronome, and visibly place beat and
   selected subdivision markers. Verify clips, audio, text, camera, and effects
   snapped to a shared beat have identical project timestamps and remain
   synchronized through preview and export.
9. Create and export an approximately 90-second music-led montage with a 4:3
   fisheye look, camera rotation and FOV animation, depth of field, blur,
   layered effects, text synchronized to music, speed changes, and custom
   easing. Reopen the project, fully decode the export, and verify its
   duration, streams, replay IDs, frame count, and audio samples.
10. Break one media reference and submit one invalid edit, then verify the error
   is visible, the last good project is intact, and the export is never marked
   valid.
11. Complete the export while interactively using MiMITA. For the declared
   target workload, every client frame must be at most 4.167 ms and at least
   99.99% of authoritative server ticks must be at most 16.667 ms, with zero
   hard snapshot timeouts or server stalls above 100 ms. Retain full
   distributions and human visual review separately. A missed budget emits
   `video_editor.performance.budget_exceeded` and fails this acceptance item.

## Evidence contract

Events are emitted per project action or export job, with bounded per-second
progress aggregation. They use the common MiMITA event envelope.

### Good events

| Event | When | Required fields | Proves |
|---|---|---|---|
| `video_editor.project.opened` / `.saved` | A timeline revision loads or saves | `project_id`, `revision`, `content_hash`, `clip_count`, `track_count` | The non-destructive edit decision is identified and persisted |
| `video_editor.clip.added` | A replay or media range is placed on a track | `project_id`, `clip_id`, `source_kind`, `source_id`, `source_hash`, `in_ms`, `out_ms`, `track_id` | The selected source range is part of the visible timeline |
| `video_editor.camera.keyframed` | A camera keyframe is committed | `project_id`, `clip_id`, `replay_id`, `time_ms`, `camera_hash` | Camera edit is attached to the correct replay and time |
| `video_editor.audio.transform.applied` | Imported audio speed/pitch settings commit | `project_id`, `clip_id`, `speed_ratio`, `pitch_semitones`, `independent` | Speed and pitch are independently stored |
| `video_editor.transition.applied` | A transition/effect is committed | `project_id`, `from_clip`, `to_clip`, `effect`, `duration_frames` | The requested transition connects the intended clips |
| `video_editor.export.validated` | Container inspection and full decode succeed | `project_id`, `job_id`, `path`, `sha256`, `container`, `codec`, `duration_ms`, `video_frames`, `audio_samples`, `replay_ids`, `validation` | The output is a usable file with all expected inputs |
| `video_editor.project.job.queued` / `.completed` | A project create, replay import, or open operation is accepted and finishes | `job_id`, `operation`, `project_id`, `revision`, `content_hash`, `result` | File inspection, hashing, and persistence ran off the interactive game thread |

### Bad events

| Event | When | Required fields | Means |
|---|---|---|---|
| `video_editor.media.missing` | A timeline source cannot be found or decoded | `project_id`, `clip_id`, `source_hash`, `reason` | Preview/export identifies the missing dependency |
| `video_editor.edit.rejected` | Selection, transform, or transition is invalid | `project_id`, `operation`, `clip_id`, `reason` | No neighboring clip or track was modified |
| `video_editor.export.failed` / `.invalid` | Rendering, encoding, container validation, or full decode fails | `project_id`, `job_id`, `reason`, `partial_path` | An incomplete file is never reported complete |
| `video_editor.project.job.failed` | A queued project operation cannot read, validate, or save its revision | `job_id`, `operation`, `project_id`, `reason`, `previous_revision_active` | The operation failed without replacing the last valid project revision |
| `video_editor.performance.budget_exceeded` | Named preview/export workload fails an integrated game limit | `run_id`, `frame_samples`, `frames_over_4_167_ms`, `server_ticks`, `ticks_over_16_667_ms`, `hard_snapshot_timeouts`, `stalls_over_100_ms`, `max_frame_ms`, `max_tick_ms`, `largest_scopes` | A client frame exceeded 4.167 ms, fewer than 99.99% of server ticks met 16.667 ms, or a hard timeout/stall occurred |

### Accuracy indicators

- The acceptance export has 1,800 frames at 30 fps and 60,000 ms duration
  within one output frame; the audio stream spans the same timeline within one
  audio buffer quantum.
- `replay_ids` contains at least three distinct replay IDs, with source hashes
  matching the selected replay files. Each replay contributes visible frames.
- Camera keyframes, text, at least one imported image, imported audio, speed
  change, pitch change, fade-to-black, crossfade/mix, and white-flash transition
  are represented by the saved project revision and visible in decoded output.
- The output container and every audio/video stream are fully decoded; report
  codec, duration, frame count, stream metadata, and SHA-256. A successful
  encoder exit alone is insufficient.
- Export remains background work. The exact export workload records all client
  frame and server tick samples and must satisfy the integrated performance
  spec.
- Beat-grid analysis records the selected song hash, tempo segments, phase,
  confidence, and user refinements. All snapped events resolve to one shared
  project timestamp; decoded audio/video alignment remains within one output
  frame and one audio buffer quantum over the complete export.
- Reconstructed replay observations are identical at every recorded source
  tick before creative transforms. Captured client-visible events appear at
  their recorded tick and ordering; creative edits affect only the derived
  composition.
- Under a named representative editing workload, timeline input remains
  responsive at the 240-update target, or emits measured preview degradation
  while preserving timestamp accuracy, visible timing cues, and editing
  responsiveness. Record frame-time distribution, input-to-visible latency,
  preview resolution, and active layer/effect counts.
- Under the declared acceptance workload, every client frame is at most
  4.167 ms, at least 99.99% of authoritative server ticks are at most
  16.667 ms, and there are zero hard snapshot timeouts or server stalls above
  100 ms; aggregate averages do not hide individual overruns.
- During source hashing and project persistence, the game thread does not wait
  for file I/O. A queued operation either completes with the same PID and a
  persisted revision or fails explicitly while the previous revision stays
  openable; no callback runs after its owning game generation unloads.

## Related specifications

- [Replay](../replay/replay.md)
- [Distribution](../distribution/distribution.md)
- [Accessibility and portability](../../architecture/accessibility/accessibility.md)
- [Live voice generation](../live-voice-generation/live-voice-generation.md)
- [MiMITA DAW](mimita-daw.md)

### Fast clips from play — 2026-11-28

> “video editor for rocket lague mode and duels”
>
> “press P to export and it has voice acivity picke dup”

Interpretation: the first-use workflow should make a short clip from a recent duel or vehicle match with minimal steps, preserving replay timing, game audio, and any voice track that was enabled during capture. The action should open a reviewable edit/export flow and preserve the replay source. Active configuration owns the shortcut. Export remains local and user initiated; the editor does not auto-post clips or require a daily publishing target.

### 2026-12-04 — Apply the integrated Creator Studio performance target

Decision: video preview and export workloads must meet the named-workload
240-FPS client and fixed 60-Hz simulation budgets: 4.167-ms maximum frame
time, at least 99.99% of server ticks at or below 16.667 ms, zero hard
snapshot timeouts, and zero stalls above 100 ms. This is not a guarantee
across all hardware; the target hardware and workload must be recorded.

Rationale: the Creator Studio goal requires all editors to preserve the game's
performance targets. Video export therefore remains asynchronous and may use
reduced-quality preview, while the acceptance workload explicitly fails on
budget overruns.

Evidence/context: user context `ctx-5762bdd1075c`; tracker
`issue-5534074d9309`.

### 2026-12-04 — Keep video composition projects separate from replay edits

Decision: a video project owns a versioned timeline of replay-source
references, source ranges, project-time positions, and clip camera keyframes.
It references immutable replay files by path and SHA-256; it does not rewrite or
fold multi-replay composition into the existing per-replay `.rple.json` edit.
Project time uses exact rational values, while replay positions remain integer
source ticks and playback speed is rational. This preserves ordering across
simulation ticks, beat fractions, audio samples, and output frames without
rounding drift.

Rationale: the existing `ReplayEditor` edits one replay source at a time, while
the video requirement composes several replay sources. Keeping the project
document separate allows the existing replay camera/editor and export owners to
be reused without making a single-replay edit file carry a different project
identity or timeline.

Evidence/context: source audit of `ReplayEditor::load` / `saveEdit` and
`docs/specs/replay/replay.md`; user goal tracker `issue-5534074d9309`.

### 2026-12-04 — Run replay project I/O through generation-leased jobs

Decision: replay source hashing, metadata inspection, and video project file
operations must be queued through the existing host Jobs capability. Creator
jobs carry copied immutable inputs only; they cannot hold references to live
editor/game state. The host job lease keeps a callback's game generation loaded
until the callback finishes, and the editor reports queue or job failure while
preserving the last valid project revision.

Rationale: replay files can be large and synchronously hashing them would steal
time from the 240-FPS game thread. The existing `mimita::game::runDetached`
bridge submits callbacks through the resident host job service, whose job lease
protects callbacks during same-PID generation swaps.

Evidence/context: source review of `src/game/job-bridge-module.cpp`,
`src/game/replay-worker-bridge-module.cpp`, and the host job-lifetime contract;
user goal tracker `issue-5534074d9309`.

### 2026-12-08 — Make the editor a beat-synchronized replay video studio

Decision: the normative editor target is a smooth, layered, non-destructive
music-video workspace for anyone. It reconstructs captured gameplay and
client-visible effects from compact replay data, allows multiple recordings to
be creatively recomposed, analyzes complete songs to propose an editable beat
grid, and synchronizes audio, footage, text, camera, and effects on one project
clock. It supports arbitrary animated values, layered effects, speed changes,
custom easing, expressive framing and camera work, responsive shortcut-driven
editing, and locally exported montage video.

Rationale: the user wants a complete freestyle/skate-montage workflow inside
MiMITA, where the music, visuals, and edits meet exactly on shared beat times.
The recorded replay must preserve what happened while leaving the resulting
video free to become something visually different. Performance is part of the
editing experience: preview quality may adapt, while editing response and
temporal correctness remain intact.

Evidence/context: user requirements in conversation on 2026-12-08. Falsifier:
an export or preview where a beat-snapped audio, visual, text, or replay event
lands at a different project time; a reconstructed source tick that differs
from its recording; or a declared-load editing interaction that loses timing
feedback or fails its responsiveness target.
