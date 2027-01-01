# In-App Video Editor

The external ClipForge stream discovery and Metricool workflow is specified in
[Stream highlights](stream-highlights.md).

## R-VIDEO-TERMINAL-01 — Fast terminal clipping

The external CLI accepts seconds, colon timecodes and unit times such as
`1h 1m 12s`. Ask for start and end separately, or accept a range in one
entry. Render directly from the source in one export pass. Offer center fill,
fit with padding, stretch, original aspect and a manual rectangle. The optional
manual picker shows one decoded frame in a lightweight window. Drag to select
a rectangle and confirm it; closing cancels the selection. Persist the crop in
the render plan so preview and export use the same filter.

After a successful export print the path, render seconds and elapsed seconds
since script entry. Append both durations and the output path to a JSON lines
log in the tool directory. Select the output in a new Explorer window on
Windows. Offer compression using the existing 8 MB compressor, with Enter or
1 accepting and 2 declining. Preserve the original export.

Good evidence is a parsed unit range, a persisted crop that matches decoded
output, and a successful export with one timing record and a selectable file.
Failures and dry runs must not reveal or compress an incomplete output.
The existing render plan, filter graph and compressor own these operations.

### Decision log — 2026-12-26, terminal workflow

User request in Codex session 16f5b884d188. Keep terminal interaction and use
a small optional Tk rectangle picker. A full editor window adds startup and
interaction cost. Rendering intermediate trims adds another encode. Apply the
crop in the existing export graph and reuse the compressor. Verify time parsing,
crop dimensions, output timing and compression defaults with focused tests.

## R-VIDEO-MARKER-01 — Marker clip editor for ClipForge CMD

The external `content/videoeditorcmd` tool provides a quick local stream
clip workflow alongside its existing command-line renderer. This contract
does not change the in-game editor. Reuse `RenderPlan`, overlay presets,
FFmpeg composition and the existing JSON plan format.

- Open a video or saved plan. Play, pause, seek and step one frame. Set
  source in/out points for a short clip. Marker times use seconds relative
  to the clip start. M inserts the selected preset at the playhead.
- A named preset can contain an audio file, image and text independently.
  It defines duration, initial/final visual opacity and the duration of the
  linear fade at the end. Zero fade duration holds the initial opacity.
  Audio starts at the marker and fades over the same final interval.
- Retrigger defaults on. Each marker creates its own instance. Visuals
  composite in time order, with later markers on top and insertion order
  breaking ties. Audio instances mix independently. With retrigger off,
  a marker is suppressed while the same preset is active.
- Per-marker overrides apply to the named preset for that instance.
  Save presets and markers in the plan JSON. Undo/redo covers edits.
  Preview uses the same FFmpeg composition as export. Source media stays
  unchanged. Missing assets produce an error.
- Proof fixture uses markers at 20.0, 21.0 and 21.5 seconds. Decode
  preview and MP4 at boundaries and during fades, and measure audio onset
  and fade. Record any differences and test save/reopen and undo/redo.

| Rule | Owner | Evidence | Failure |
|---|---|---|---|
| R-VIDEO-MARKER-01 | `content/videoeditorcmd/core/marker_project.py`, `editing/filtergraph.py` | `tests/test_markers.py` decodes both outputs at 10 fps, checks nine frame comparisons and five audio windows per output | Frame mean absolute error ≥ 8 on RGB 0–255, missing onset, incorrect fade, or sound after the final instance |

The generated fixture uses a one-second preset with a half-second fade.
Audio sums at configured gain, so overlapping loud assets can clip. The
preview renders a bounded window with the export graph. FFplay audio and
the displayed frames run in separate processes during interactive playback.
Human responsiveness and device audio synchronization remain unverified.

### Decision log — 2026-12-23

The user requested a quick stream clipping workflow. Extend the existing
render plan and filter graph with marker instances and use the same
composition for preview and export. A separate project format would
duplicate persistence. A separate preview compositor could drift from
export. Rule owner for the external tool is `core/render_plan.py` and
`editing/filtergraph.py`. The three-marker decoded-output fixture can
falsify timing or opacity agreement. Interactive responsiveness remains
subject to human review.

**Purpose:** specify a built-in editor for turning MiMITA replays and user
media into finished videos.
**Audience:** replay, rendering, audio, UI, accessibility, and content-tool
contributors.
**Status:** DRAFT — target contract; implementation, export, and human
interaction acceptance are pending.
**Does not:** promise parity with every professional editor, publish content
automatically, or require users to sign in or upload.

## First playable slice — replay to a music edit

The first usable path through Creator Studio lets a player turn a recent
gameplay replay into a short, locally playable music edit without leaving
MiMITA. This slice establishes the editing flow and shared project handoff.
The complete editor goals below remain the target.

### In-game flow

1. Open **Create**, choose **Video**, then **New project**. The name field
   starts with the UTC ISO 8601 time of the click and an editable video label.
   Use the existing text field shortcuts, including select all and cut.
   **Create** accepts defaults in one action. Start with 1080p at 60 fps,
   and expose resolution and frame rate without requiring a settings wizard.
2. In **Media**, choose a recent replay and a local music file. Show the
   replay duration and the song duration. Offer recording start/stop and the
   configured recent-clip action as ways to obtain replay material. With no
   replay available, show how to record and return to the project.
3. In **Compose**, show a preview, a playhead, and video, music, and text
   tracks. Scrub the replay, mark in and out, and place the range on the
   timeline. Trim or split it, move the pieces, and add a title. Play/pause
   and undo/redo work with the current selection. Keep the source replay
   unchanged.
4. In **Music sync**, audition the song, tap tempo or enter BPM, and place
   or adjust beat markers. Snap a cut to a marker. Apply a simple FOV or
   speed change with keyframes on the selected clip. The preview follows the
   same project clock as the music. Automatic beat detection can propose
   markers when available, and the player can correct them.
5. Save, close, and reopen the project. The same ranges, title, markers,
   keyframes, and track positions appear. A missing source is identified and
   can be relinked without losing the edit.
6. Open **Export**. **Quick export** uses the in/out range when set, or the
   active timeline when no range is set. Show path, resolution, frame rate,
   and quality settings with usable defaults. Export in the background while
   the player returns to the game. A progress notification ends with a
   success or actionable failure. Clicking success opens the output folder
   with the file selected.

The tab names describe the proposed flow. The existing GUI v2 and command
owners should supply the controls. Music sync can be a panel within Compose
if it keeps the same actions accessible. The console remains available using
the configured binding.

### Example acceptance session

Make a 10-second edit from one replay and one song. Select two replay ranges,
place them in sequence, snap one cut to a manually marked beat, animate FOV
between two values, and show a title over the second range. Save and reopen,
then export a local MP4 at 1080p/60 fps. Decode and play the result. The two
cuts, title, FOV change, and music must match the preview. At exactly 10 seconds
and 60 fps, expect 600 output frames. Report the actual audio duration and
alignment. Record the user's assessment of scrubbing, selection, and playback
separately from machine evidence.

### Scope of this milestone

This slice includes the dashboard entry, replay and music import, basic
timeline editing, a title, beat markers, one animated property, persistence,
and local export. The larger target includes imported video and images, layered
effects, arbitrary keyframes and curves, 3D text, automatic lyrics and silence
removal, reusable templates, AI editing, and live collaboration. Keep those
requirements in the full editor contract. The first slice does not require
building the complete 2D, 3D, audio, or code editors to produce a video.

### Existing owners / reuse map

| Owner | Source evidence | Slice work |
|---|---|---|
| Replay capture and playback | `src/replay/replay-recorder*`, `replay-player*` | Reuse recording and playback. Verify the active capture settings and bindings. |
| Replay editing and camera | `src/replay/replay-editor*`, `replay-camera*` | Reuse range and camera behavior where compatible. Connect clip-local keyframes to project time. |
| Video project storage | `src/replay/video-project-store.*`, `replay-editor-commands.cpp` | `video_project` exposes create, add-replays, and open operations. Extend the validated model for music, titles, and edits as needed. |
| Export | `src/replay/replay-export*` | Reuse the existing replay rendering and encoder path where applicable. Verify composition and background lifetime before claiming project export. |
| Studio and UI | [Creator Studio](creator-studio.md), [GUI v2](../gui/guiv2.md) | Connect the Create entry and editing panels to the same validated project operations. |
| Audio | [MiMITA DAW](mimita-daw.md) | Reuse audio playback and sample timing where available. A full DAW is outside the first slice. |

Source inspection on 2026-12-15 confirms the project command and queued store
operations exist. The complete dashboard-to-export interaction, music sync,
and composed export have no runtime proof in this review. A replay export
backend alone does not establish composition export.

### R-VIDEO-SLICE-01 — Playable replay edit

| Status | Applies | Owner | Supersedes | Last reviewed |
|---|---|---|---|---|
| draft | First video editing slice | Video editor, project store, replay and export owners above | - | 2026-12-15 |

| Numbers | Good events | Bad events | Falsifier |
|---|---|---|---|
| Example duration 10 s, output 60 fps, 600 frames. Beat and edit share one project timestamp. | Existing `video_editor.project.saved`, `.opened`, `video_editor.clip.added`, `video_editor.camera.keyframed`, `video_editor.export.validated` | Existing `video_editor.edit.rejected`, `video_editor.media.missing`, `video_editor.export.failed` and `.invalid` | Reopened edits differ, the cut misses its marker, preview and output disagree, or export is reported valid before full decode. |

Record project ID and revision with the source hashes, selected ranges, marker
and cut timestamps, camera values, output frame count, audio alignment and
export job ID. Use the existing event envelope and add bounded diagnostics
for missing evidence. Exercise missing media and export failure as well as
the happy path. The example dimensions and duration are acceptance fixtures;
the project settings own user-selectable values.

### Decision log — 2026-12-15

- 2026-12-15 — Replay source material for the video editor uses the shared
  schema-v2 incremental capture stream and canonical `replay.*` lifecycle
  events defined in `../replay/replay.md` (`R-REPLAY-CAPTURE-01`,
  `issue-09ac398deea2`). Sources are verified by SHA-256/config/map identity
  before preview or export and are never modified by editor operations.

Decision: start with a replay-to-music edit accessible from the shared Create
dashboard. Keep the complete editor goals below.

Rationale: a finished local clip lets the creator evaluate the editing flow
while exercising reusable project navigation, timing and persistence.

Evidence/context: user context `ctx-fa261d0ec43f`. The proposed 1080p/60 fps
defaults and panel arrangement are open to interaction review.

Agreed by: user for video-first direction. Slice details are proposed for review.

### Decision log — 2026-12-16 (C07 first playable slice implementation)

- **Context:** user context `ctx-296f68363d0f` (C07 claim: begin the actual
  Lua-authored editor immediately, do not wait for advanced C06/C08/C09
  capabilities, prioritize the 14-step record -> Main Menu -> Create -> Video
  -> edit/audio/camera/marker/save/reopen -> export/open workflow, visible
  actual-navigation runtime proof). Contract and file list:
  `docs/evidence/creative-c07/c07-interface-contract.md`.
- **Decision:** implement the slice as `scripts/apps/video-editor.luau` in the
  shared C03 editor runtime, launched by the native Create -> Video menu via
  `LuauScriptHost::launchVideoEditorProject`, with three thin C07 bindings
  (`video.preview`, `video.editor`, `video.export`) routing to C04/C08/C09
  owners. Project edits use only C01 operations: timeline `main`, C04
  properties for `camera-main/transform.position|transform.rotation|fov`,
  C08 `audio.import`/`audio.clip`, and a C01 `c09_composition` object whose
  primary replay layer id `camera-main` lets C09 consume the shared FOV track.
- **Rejected alternatives:** native hard-coded editor UI or private store
  (duplicates shared editing system/ownership); embedding playback/export/audio
  logic in the Lua host (duplicates C04/C08/C09 owners); waiting for full
  C06 replay-world or advanced C09 effects (the user explicitly requires
  starting now against published interfaces); synthetic self-test-only
  console flow (user requires visible application navigation).
- **Why chosen:** satisfies the playable slice while preserving shared
  ownership and durable C01 persistence; requires no new dependency.
- **Falsifiable checks:** `devscripts/quality/test_creative_c07.py` static +
  8 mutations; `video_editor_slice_v1` scenario asserts real button clicks,
  timeline/camera/WAV/marker/save-reopen, preview and C09 full-decode MP4
  1920x1080/60 240 frames preview-aligned export, open output, and prohibited
  events absent. Full C07 acceptance remains open on formal C06/C08/C09
  requirements and human responsiveness judgement.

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

The capture format is the replay schema-v2 incremental stream
(`.replaylog.jsonl`; see [`../replay/replay.md`](../replay/replay.md)
`R-REPLAY-CAPTURE-01`) with a hashed footer/index, stable recorded entity IDs,
per-category coverage, bounded live checkpoints and explicit unsupported
classifications. Recording/verification emits canonical `replay.*` lifecycle
events, and sources are hash/config/map verified before playback or export;
missing/changed sources are rejected explicitly rather than substituted.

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

### 2026-12-14 — Tick measured transport response and reusable clip workflows

Decision: video-editor transport latency is measured from the simulation/client
tick that accepts Space (or the mapped play command) to the tick/sample position
at which playback begins, with a separate wall-clock measurement for audio
device onset. The project clock remains rational and device independent; audio
sample indices and output frames map to that clock, never substitute for
simulation ticks. Report median, p95, maximum, sample count, dropped/late ticks,
audio-buffer onset, and device/configuration. Acceptance requires zero
intervening client ticks where the command is accepted but transport state does
not advance; measured tick count and wall time are reported rather than claiming
zero physical audio latency.

The editor also supports a content-reuse workflow: select ranges from long
videos/replays, create named clips with stable source hashes and source ranges,
organize them into reusable bins/collections, and place the same clip in one or
more timelines without duplicating source media. A collection can carry
editorial status/tags and an ordered schedule/export manifest for creator
planning. Templates and scripts may assemble clips and effects through the
existing validated project API; they cannot bypass undo, media checks, or
project revision history. Lua automation follows the shared sandboxed creator
capability contract.

Good events: `video_editor.transport.command.accepted` and
`video_editor.transport.started` share a command ID and include client tick,
project time, sample position, and wall-time onset;
`video_editor.clip.reused` includes source hash, source range, and destination
project/track. Bad events identify a lost command, source-hash mismatch,
frame/tick clock substitution, or blocked interactive input during processing.
Acceptance reports the latency distribution on a pinned run and verifies that
placing a clip twice does not duplicate media bytes or alter source timing.

Rationale: responsiveness is causal from “tick where I pressed play” to “tick
playback starts,” while exported video still requires sample/frame clocks.
Reusable clip collections support long recordings and planned content.
Falsifier: an accepted command starts on a later unreported tick, or the same
clip reference resolves to different source bytes.

### 2026 12 14 1657 jorj writing 

mimita vidoe editore

2026 12 14 1609 jorj 

what vidoe editor end goal

- enirely inisde of mimita ALL KEYFRAMEABLE, ANIMATEABLE, ON WAHTVER FPS/TICKRATE U WANT, LIVE COLLABORATIONABLE, AND AI CAN DO ALL THINGS HUMAN CAN DO + MORE 
  - import some mp4 or mp3 or .gif or .jpg or .png etc anyting
  - put text ons creen with animations
  - get general effects like
    - inverrt color
    - contrast editintg
    - motion blur
    DEPTH OF FIELD 
    - FISHEYE/LENS THING
    - chromatic aberration
    - texture breahte
    - monochrome 
    - green screen
  - transitions
    - star fade like vid 1 is out of star, vid 2 is in the star
    - fade to black
    - fade to white
    - slideshow
    - 3d cube
  - ACTUAL CONTENT MAKING TOO
    - auto remove silences for clips
    - auto add subtitles
    - auto read transcript and put subtitles from that
    - auto object following/panning 
  - templaets
    - so u make 1 thing and just reuse it
    - dont ever ahve to make it again jsut reuse it
    - and submit to the mimtia github so that 1 eprson makes it = all ppl can use it and benefit frmo it
      flow

flow

- open mimita
- go to create
- press video 
- press make new project
- project deafutl name: iso 8601 time as of button press UTC , type = auto adds the text u write to it after the time, and reusing the existing text editing cfunction u can ctrl + a  and ctrl + x it and then write whatver u want 
- options
  - for this entire step u can just press “ok” and it will use defaults dont makme it so u have to fill every single step out
    - focus on speed and seamlessnesss and fun and quickness 
  - fps
    - default 60 bc 60hz tickrate
  - import replay(s)
    - press a button in mimta = save last 15 sec , P, exports rpleay and also saves the .json?
    - neednew binds like save last 60 sec, 
    - cmds to start/stop recording, in the game 
    - ez export and share 
  - resoution
    - default 1920x1080?
      - PRESETS
        - 1024x768 
        - or
        - 1280x720
- click create
- im in the video editor now
- tab 1 = media import
- tab 2 = compose them together 
- tab 3 = export/finalize? 
- might need new tab for super fine grained editign of things 
- TAB 2.5 = MUSIC SYNC
  - import a song or multiple songs
  - or pick from pre timed songs to make editts to 
  - each song has
    - bpm
    - markers of cool parts on the song
      - with colors like
      - this is a slowe seciton
      - this isfaster
    - info like length, size, path, etc
  - import a song + do a bpm click to get the bpm of the song
    - click… click… click.. oh its 158 bpm cool
  - put timing points on the song liek markers
    - u can do automatic
      - need to figure out atuomatic but detect beat and put the markers there
    - u can do manual
      - put markers urself with the song
    - u can do both
      - automatic bpm markers + ur own version of markers 
  - THEN
    - we need 
    - a native video editor thing that makes it so things snchronize naturallt to the msuic 
    - liek davinci resovle a problem i had was i was just reusing cop pasting the same clip over and over
    - we need to not dothat
    - 1 clip/layer that has some effects in it somehow
    - andn it auto starts/stops based on the timer that u already put for the song
    - lets do this especially for speed up/slow down and fov chanegs
    - so u can zoom in/out based on the speed of the song
    - or speed up/slow down based on the osng like
    - for parts of the song that get quiet so u can come back in to be loud/impactful, quieter part = slow video to 0%, then go back to 100% when song back to normal 
    - and 0% speed to 100% speed, that range idk, math it so it naturally ends up at the position it should be so u arent skipping
    - like
    - 0% on tick 128, 100% on tick 129
    - betwen tick 128 and 129, idk do like a big speed percent? so u catch up? or just skip it? idk need to code it here 
- tab 2.6 = music lyrics?
  - cuz in capcut i would listen to the actual song
  - over nad over
  - and then 
  - at this time
  - drag the keyframe marker thing
  - slowly
  - and it is so painstaking
  - just auto get the beats of the song
  - and to the auto gotten beats of the song put lyrics
  - this entire tab’s purpose is to sync lyrics frmo the song to the video 
  - and do it in special ways like the text is just data
  - but u can get cool animated text or diffrent methods of showing text like jugg edit or the y2k style edts
  - but just avoid having to do the same repetitive actions over and over just do it all at once
  - and then ocne u do it u can reuse the same song
  - AND TIME STRETCH IS GOOD LIKE U CAN time stretch up or down or 0 or 9999999 etc and beats all snchronized fine 

perf header

- ENSURE 240FPS 60HZ PERFORMANCE EVEN WIHT A BUNCH OF EFFECETS 
  - or just sometjing going on while its exporting 
- but
- already present: my mimtia replays of me plauing
  - the .mp4s
  - and the .jsons of me plauing
  - drag and drop either of them , if its a mimita suppored json then it can recreate the scene 1 to 1 but camera editable and stuff
  - so u can go tick for tick like what h appened at each tick
- drag and drop a json of me plauing, some mp4s of overlays
  - need in engine method to makeoverlays and stuff that looks nice like noise 
- scrub thru it wiht the timeline, 240fps no issues
  - OPTIONAL: play audio at that tick when u jump to that tick/frame in teh timeline
    - timeline in ticks or frames? idk
    - frames b default 
    - but need to be able to edit per tick the positon/actions of things in the replay 
    - and then the .json u made , its kept as original, but ur edits to it  in the video editor project  is made as a clone/copy/its own thing
- go to idk tick 6137 where i got a epic kill on GamingHank274
  - select the camera from the in window object/entity viewer
    - u can view any parts of the map/place u are in at any tick
      - select projectiles, 
      - bullet tracer visuals, 
      - weapon models
      - a model
      - a model’s arm
      - a model’s arm’s vertices/edges/faces
      - a vertices/edges/faces position/orienttion/data/texture/etc
      - ultra ultra editable 
      - ths should be like a generalized system, inspector/entity editor
      - that was the intention at th estart, a entity editor that handles all editing  using same underlying funcitons 
  - keyframe one of its many properties, the camera
    - position
    - rotation
      - xyz? or quaternon?
      - multiple dimensions like 4 or more? etc
      - or 2 dimensions? if 2d ainimaton
    - fov
    - movement/keyframe interpolation mode
      - editable in a ingame blender style keframe viewer editor
      - do it like blender bc as of 2026 12 14 1633 its i like it better than the davinci resolve thing
      - i rather doit like that 
  - make it go from over there to over here like over 60 ticks 
  - roll, rotate, pos movement, keframe all of it
    - SMOOTH TOO 
    - no snappign 
    - its smooth 
  - do that for the entire thign 
  - and do that for actor positions like make them shoot over here to mkae it look cooler 
    - divergent from the original replay 
  - etc, fov changes, camera angles
  - then, put text on screen for lyrics
    - MUSIC TAB
    - do it all in the music tab get the markers and lyrics all written down 
    - then, the editor jus tmakes pretty visuasl like 
    - u ahev text, how do u want it to appear
    - just normal
  - text options
    - make it 3d
    - xyz rotation
    - font u want
    - big/small
    - rotate about whatever axis
    - FOV of the camera viewing the text like big/small,
      - support 0.01 fov to 359.9 fov
      - idk why we dont its so cool
      - no other game i see has supported that much range idk why not i wnat todo that 
    - color, 
      - per letter
      - per set of letters
      - all keyframeable like
      - “rainbow” each letter a diffrent color
      - each letter changes rainbow colors over the timeline
      - and has its own unique own like time itll change, some rotate e.g. if rrainbow is a circle, some is 1 degree per sec/frame/tick(?), some is 0.2 degree per time unit, some is 5 degree etc , some is -1, some is -999
  - use these text options to snchronize the whole song
    - also suppor other languages liek russian for guerlain and japanese

putting text on screen , snchronzie to the music
fov snchronize
DEPTH OF FIELD effect so the backgrund is  blurred but foreground cooler
updscaling? idk

then , do this

go to the export tab? idk

select point A on timeline, press I
point B, e.g. 300 ticks forward, press O 
now that is ur In and Out points
go to the export tab

QUICK EXPORT button just export I and O , if no I and O then export the entire active timeline/thing u were using 
but just export 

export settings
1. what path
2. what resoltion
++ altho we alread defined that
3. all those random wahtever settings liek bitrate and whatever

press export
go back into the game u can run around while it exports and u can watch the progress in the tips thing in the bottom right

exporting...exorting...done!!!!!! click this tip to view it
click = opens the path on ur comptuer with the video highlighted so that u  dont play it accdientallt 
and now u ahve a video yayyyyy its an edit to music with fov edits and cool edits of it with slowing down/starting etc 
all is keframeable all is doable 
all is doen thru a gui
all is live collaborationable 

live collaboration method ?
shoudl be generalized for all createive things 

clients send requests to the server about what they want todo 

flow like this

1. im client A 
2. make server A, imthe host/admin 
3.  run a cmomand? somehow? idk, ingame, in the map
  btw we need like inagme indicatros of what u are doing like
  idle,
  in video editor
  in audio editor
  in map editor
  in map eidotr 3d editor
  in image ediotr/2d editor 
  in dashboard/note editor
  in code editor
  out of game
    and like since when
    since N ticks ago
    so u can watch it counting up like
    6782... 6983... 7014... 7284...
    typing...
    "bro can u check vidoe editor and send ur files"
    EpicGamer111 is in video editor for N ticks
  command can be like "videoeditor 0 | 1" , 0 = get out, 1 = be in it
  the console is accessible from any state of the gmae at all, always all the time
  with the ` key
  it is always accessible and u can playy the whole game thru the terminal 
4. join the server vidoe editor
  if just u, same flow , client sending requests to server
  if u and N other clients, same flow, client ssending request to servre
  server process them in a queue of work so dont diminish 60hz
    SHOW THE QUEUE IN THE DASHBOARD we need a dashboard to show 

### 2026-12-16 — Interactive preview scheduler stability and child teardown

Decision: interactive inline 3D preview uses C09's bounded latest-request-wins
preview worker (`R-C09-PREVIEW-STABILITY-01`), separate from the export
job/queue. New scrub/camera requests supersede pending/running obsolete previews;
the Lua editor does not fight the scheduler every playback tick and marks
preview dirty after pause/scrub. `video.preview` also exposes `action="status"`
and `video_preview_status` reports counters/bounds/latency/memory. Export keeps
rendering every required output frame in its own background job. Provider child
process exit stops the log capture thread and closes logging before static
destruction using `ProcessLogTeardown`. Rationale: current-gen run
`20261217_004646` failed C07 65/67 on one child access violation and 14
`preview-busy` events; this preserves real 3D frames without dropping export
frames or stalling the main thread. Verified by unchanged
`video_editor_slice_v1` 67/67 and `video_editor_preview_stability_v1`.

### 2026-12-16 — C09 composition/export interface for the first playable slice

Decision: the C07 editor writes a C01 object `c09_composition`
(`object_type="c09_composition"`, properties per
`docs/specs/creator-tools/creative-video-compositor-export.md`) for ordered
layers, adjustment layers, per-instance effects/parameters, audio layers and
output settings; effect parameter keyframes reuse C04 `state.properties` keyed
by `propertyTrackKey(instance_id, param)`, and C08 `state.audio.clips` are
consumed when composition audio is omitted. C09 exposes
`startVideoExport`/`pollVideoExport`/`renderVideoPreview`/
`openVideoExportOutput` plus console/Lua-discoverable capabilities; preview and
export call one `renderCompositionFrame`. Rationale: unblocks the C07
replay-to-music first slice with independently decodable MP4/MOV output and
validated notification/package flow without touching C07 UI or C08 audio
owners. Open decisions: imported video decode and GL/PostFX shader path remain
follow-ups; MP4/MOV only.

## Shared timeline and audio editing controls (C07/C08 first-slice UI)

Status: target contract for the human-facing Lua editor controls in
`scripts/apps/video-editor.luau`, implemented over the existing C08 audio
backend, C04 timeline/property/keyframe/time owners, and C01 operation/history
pipeline. Video and audio clips share one timeline interaction model so future
C06/C07/C08/C09 clips behave consistently. No Gate 1/Gate 2 or human listening
acceptance claim.

### R-VIDEO-AUDIO-UI-01 — Visible Lua timeline and audio controls

| Status | Applies | Owner | Supersedes | Last reviewed |
|---|---|---|---|---|
| draft-verified | C07/C08 first-slice editor UI | C07/C08 Lua editor owners | - | 2026-12-16 |

**Numbers:** timeline view spans `max(10s, project duration)` across the
shared 1510 px track area; snap targets are timeline markers and C08
annotation beat markers (exact rational beat times resolved to microseconds);
waveform display uses 64 buckets per imported asset (or returned bucket count);
drag/trim/split commits one C01 operation with `elapsed_ms` measured from
pointer-down to accepted submit; waveform generation reports `generation_ms`
and `display_ms`; scrubbing reports exact C04 output frame/source microseconds
and C08 transport sample position with `sync_error` 0.

**Interaction contract (shared by video and audio clips):** every rendered
timeline clip has a body drag region and 8 px edge trim handles. Pointer down
on a clip selects it; body drag moves it with optional snapping to markers and
musical beats; edge drag trims its in/out point with the same snapping; release
commits exactly one C01 operation (`timeline.clip move`/trim or `audio.clip
move`/trim) so undo/redo restores the previous clip geometry. Empty timeline
clicks seek the playhead. Audio clips additionally draw waveform bars, fade
curves, volume automation curve and volume keyframe markers; audio split at the
snapped playhead commits one C01 `audio.clip split` operation producing two
non-overlapping clips. Multiple audio clips are supported on sequential slots
or additional audio tracks (`audio`, `audio2`); C01 overlap rejection remains
the authority. Volume, fade-in/out, keyframe insert/move/delete, BPM, lyric
markers, snap toggle and audition state are edited through visible controls and
persist only through C01 operations; undo/redo uses existing C01 author-scoped
history. Import supports a visible file-picker overlay/path field (with native
audio-file selection when available) and drag-and-drop WAV import.

**Input formats:** WAV remains the first-slice import format. Investigation of
existing decoder owners shows miniaudio v0.11.23 is built with built-in WAV,
FLAC and MP3 decoders; OGG/Opus/AAC/M4A are handled by the existing music
manager's FFmpeg predecode cache, not by the direct C08 decoder path. No new
decoder or external dependency is approved in this slice; non-WAV files remain
explicitly rejected by the WAV-first C08 operation until content probes,
fixtures and license review are added. See
`docs/evidence/creative-c08/c08-input-format-investigation.md`.

**Good events:** existing C01/C04/C08 events (`creative.timeline.*`,
`creative.audio.clip.*`, `creative.keyframe.*`, `creative.property.*`,
`creative.operation.undone/redone`, `audio_editor.media.imported`,
`audio_editor.waveform.generated`, `audio_editor.transport.*`,
`audio_editor.sync.verified`) plus bounded UI events emitted through the
`video.editor` action `audio_ui`:
`video_editor.audio.waveform.rendered` (`asset_id`, `clip_id`, `bucket_count`,
`peaks_rendered`, `generation_ms`, `display_ms`),
`video_editor.audio.drag.committed` (`clip_id`, `from_us`, `to_us`, `snap_us`,
`snap_kind`, `elapsed_ms`),
`video_editor.audio.trim.committed` (`clip_id`, `edge`, `old_us`, `new_us`,
`snap_us`, `snap_kind`, `elapsed_ms`),
`video_editor.audio.split.committed` (`clip_id`, `new_clip_id`, `split_us`,
`snap_us`, `snap_kind`, `elapsed_ms`),
`video_editor.audio.volume.changed` (`clip_id`, `value`, `elapsed_ms`),
`video_editor.audio.fade.changed` (`clip_id`, `fade_in_us`, `fade_out_us`,
`elapsed_ms`),
`video_editor.audio.keyframe.changed` (`clip_id`, `action`, `keyframe_id`,
`time_us`, `value`, `elapsed_ms`),
`video_editor.audio.tempo.changed` (`annotation_id`, `asset_id`, `bpm`,
`beat_count`, `lyric_count`, `elapsed_ms`),
`video_editor.audio.lyric.added` (`annotation_id`, `lyric_id`, `time_us`,
`text`, `lyric_count`),
`video_editor.audio.snap.changed` (`enabled`),
`video_editor.audio.audition` (`clip_id`, `timeline_us`, `source_us`,
`output_frame`, `sync_error`, `playing`, `elapsed_ms`),
`video_editor.audio.picker.opened` (`candidate_count`, `recent_count`) and
`video_editor.audio.file.imported` (`path`, `source`, `asset_id`, `clip_id`,
`duration_us`, `elapsed_ms`).

**Bad events:** `video_editor.edit.rejected` (overlap, empty trim/split,
invalid keyframe/BPM, unsupported drop format), `audio_editor.media.import.failed`
with no asset state, `audio_editor.tempo.rejected`, and no accepted
waveform/drag/trim/split/audition/file event for rejected input.

**Falsifier:** a visible scenario that launches through Main Menu -> Create ->
Video must show waveform bars on audio clips, commit mouse drag/trim/split,
multiple audio clips, volume/fade changes, keyframe insert/move/delete, BPM and
beat/lyric markers, snap to marker/beat, scrub audition with transport events,
picker/drop imports, and undo/redo with canonical C01 events and no
`luau.api.denied`, `luau.script.failed`, `video_editor.export.failed`, or
unexpected `process.crash`. Existing C07 camera/save/export assertions remain
green.

### Decision log — 2026-12-16 (C08 human-facing video-editor controls)

- **Context:** user context `ctx-05bdd05c89b0`; continuation of
  `issue-5bff685c4248` coordinated with C07 `issue-56cb9a62608a`.
- **Decision:** implement reusable Lua-authored shared timeline interaction
  helpers inside `scripts/apps/video-editor.luau` (single loaded Lua app) for
  video and audio clip hit regions, drag/trim/select/snap; expose C08 audio
  waveform peaks, bounded `video_editor.audio.*` UI events, audio-file picker
  and scrub-audition support through small C07 `video.editor`/`video.preview`
  binding extensions; add atomic C01 `audio.clip` action `split`; keep WAV-first
  and document existing miniaudio formats without adding dependencies.
- **Rejected alternatives:** a native hard-coded timeline widget was rejected
  because the user prioritized reusable Lua-authored controls and the C03
  runtime already owns immediate-mode Lua widgets; bypassing C01 for split or
  keyframes was rejected because undo/redo and persistence must use the shared
  operation pipeline; enabling FLAC/MP3/OGG by adding decoders was rejected
  because no dependency/licensing approval exists and WAV-first is the current
  slice contract.
- **Why chosen:** preserves one C04/C08/C01 data owner, works with the existing
  hot-reloadable Lua editor and C03 widget runtime, keeps C07 camera/export
  behavior intact, and gives deterministic mouse-driven runtime proof.
- **Falsifiable checks:** offline static+mutation checker detects removal of
  waveform/drag/trim/split/keyframe/BPM/snap/audition/picker/undo hooks; visible
  `video_editor_audio_controls_v1` scenario passes exact assertions plus existing
  `video_editor_slice_v1` remains green; measured interaction/waveform/sync
  fields are bounded and reported separately from human feel acceptance.

## C07 human-usable gameplay montage editor (direct schema-v2 import, real 3D preview/export, timeline, camera and export controls)

Status: implemented in canonical `scripts/apps/video-editor.luau` (C07 Lua
work merged back from the temporary `video-editor-c07.luau` copy after runtime
proof; duplicate removed), `src/luau/luau-script-host.{h,cpp}`,
`src/luau/luau-app-ui.{h,cpp}`, `config/luau/capabilities.json`, and generated
Lua API docs. Runtime proof is recorded in
`docs/evidence/creative-c07/c07-interface-contract.md`; no Gate 1/Gate 2 or
human aesthetic acceptance claim.

### R-VIDEO-WORKFLOW-UI-01 — Human workflow from recorded gameplay to real 3D MP4

| Status | Applies | Owner | Supersedes | Last reviewed |
|---|---|---|---|---|
| draft-verified | C07 human editor UI | C07 owner | - | 2026-12-16 |

**Numbers:** media browser lists schema-v2 `.replaylog.jsonl` recordings with
duration_ms / created_utc / size_bytes / categories_present / absent /
unsupported and supported/incomplete state (four visible rows plus Open Replay
dialog); inline preview requests 640x360 frames asynchronously, refreshes at
least every 120 ms while playing and immediately on scrub/camera/edit changes,
with a 2 s failure retry cooldown; inline preview/export frames must come from
the C09 real 3D provider (no placeholder fallback), report non_black_pixels,
distinct_colors, mean_luma, frame_sha256, source_tick, camera_id and render
metadata; timeline base span is `max(10 s, project duration)` with 1.0x–8.0x
zoom and horizontal scroll; export presets are 1080p60 (1920x1080, 60 fps),
720p30 (1280x720, 30 fps), 480p30 (854x480, 30 fps), MOV/MP4 container, CRF
12–30 (default 18), audio include toggle, optional explicit output path, and
in-flight cancellation.

**Import/preview contract:** Media → Refresh calls `video.media
action="list_recordings"`; row click or `.replaylog.jsonl` drag/drop calls
`video.media action="inspect"` then C01 `import` + C04 `timeline.clip action="add"`
with no legacy `replay.save` intermediate. Inline preview uses `video.preview
action="frame"` (C09 non-blocking `requestReplayPreviewFrame` /
`pollReplayPreviewFrame` around the C06/C09 offscreen frame provider) and
renders the returned PNG through `gui.image` (`reload=true`). Provider failures
emit `video_editor.preview.frame_failed` and surface visibly; no placeholder
image is substituted.

**Timeline/camera/world contract:** timeline supports pointer clip drag/trim,
split at the playhead (`timeline.clip` trim/add with copied clip object `clipN`
ids), multiple video/audio clips, marker M shortcut and Ctrl+S save shortcut,
plus zoom/scroll buttons and scroll slider. Camera `camera-main` is a C01
camera object with C04 `transform.position`, `transform.rotation` quaternion
(`quaternion_slerp`), and `fov` tracks; Use Recorded copies the C06 recorded
camera pose at the source tick into keyframes; Pos/Rot/FOV buttons keyframe at
the playhead; Cam Rec/Cam Main switch the replay layer `camera_id` between
recorded and independent camera modes. C06 interactive controls use
`video.editor action="world_call"` forwarding bounded `replay.world.*`
operations to `ReplayWorld::capabilityCall`: Open World opens the live C06
session against the same `PROJECT_ID` and selected recording, Objects lists
stable objects, Track calls `replay.world.camera_track` on the selected object,
nudge/hide call `replay.world.override` position/visible, and Fly uses WASD/QE
plus preview drag mouse-look to move/rotate `camera-main` while forwarding
`replay.world.fly` input when a C06 session is open. C09 provider evaluates the
same C04 camera tracks/overrides; recorded and independent camera modes must
produce different frame metadata (`camera_id` recorded vs camera-main).

**Export contract:** Export opens a settings overlay; Start Export calls
`video.export action="start"` with configured width/height/fps/container/crf/
audio/output_path; Cancel Export calls `video.export action="cancel"` and
emits `video_editor.export.cancel_requested`. Final export must reach
`video_editor.export.validated` with full_decode and preview_export_aligned
and produce an independently decodable MP4 with real 3D frames.

**Good events:** media list/import (`video_editor.media.recordings.listed`,
`video_editor.clip.added`, `creative.timeline.clip.added`), real preview
(`video_editor.preview.frame_requested`, `.frame_ready`,
`.recorded_camera`), timeline/camera/UI (`video_editor.camera.keyframed`,
`.timeline.split`, `.timeline.zoom`, `.timeline.scroll`, `.marker.shortcut`,
`.save.shortcut`, `.export.settings.changed`, `.export.cancel_requested`), C06
(`replay.world.opened`, `.objects.listed`, `.camera.tracked`,
`.camera.activated`, `.override.set`, `.fly.updated`), and C09 export
(`creative.render.started`, `.failed reason_code=cancelled` for the deliberate
cancel, `.preview`, `video_editor.export.validated`, `.notification.shown`,
`.open_requested`).

**Bad events:** `video_editor.preview.frame_failed`, `luau.script.failed`,
`luau.api.denied`, `video_editor.edit.rejected`, `creative.operation.rejected`,
`video_editor.export.invalid`, or `process.crash`; no placeholder frame may be
accepted as `frame_ready`.

**Falsifier:** visible isolated `video_editor_slice_v1` run records 10 s RPG
gameplay to schema-v2 `.replaylog.jsonl` without `replay.save`, imports by
browser row click, gets real non-black/color-rich preview frames, plays/pauses,
scrubs, trims, copies/keys camera pose/FOV/rotation, splits to two video clips,
opens C06 world, selects/tracks/overrides/fly-moves an object, switches Cam
Rec/Cam Main and observes preview `camera_id` switch, zooms/scrolls timeline,
drops WAV, adds marker with M, saves with Ctrl+S, reopens, renders sync preview,
configures export settings, cancels an in-flight export, then completes a real
3D 1920x1080 60 fps 4 s MP4 validated and opened from output; exported frames
must decode to non-uniform reconstructed 3D imagery.

### Decision log — 2026-12-16 (C07 human-usable editor and real 3D path)

- **Context:** user request `ctx-209b63d6f493` (14-step human video-editor
  workflow) and C06 integration context `ctx-c65eb5f0e3e8`; coordinated with
  `issue-56cb9a62608a`, C06 `issue-55a96d192b8b`, C09 `issue-54de55cb8e5e`.
- **Decision:** keep the editor Lua-authored and use shared owners: host
  `video.media`/`video.preview frame`/`video.editor world_call`/`video.export`
  bindings; `gui.image` reload for inline real 3D PNG frames; C06 worker-safe
  `reconstructPresentation` as the offline camera/world source for both preview
  and export; C09 provider child process for GL rendering; C04 camera object +
  property tracks and C01 import/timeline operations for persistence; layer
  `camera_id` selects recorded vs independent camera; overlay-based export
  settings with in-flight cancel. During shared-lease coordination the C07 Lua
  lived in `scripts/apps/video-editor-c07.luau` (all C08 controls preserved);
  after the passing visible run it was merged byte-for-byte into canonical
  `scripts/apps/video-editor.luau` (sha256
  `2f4f37dc28f54f19b3d18e81770c7104a733652cc4ff6fe3eb964963baf5c7f7`) and the
  duplicate was removed. Visible GUI pointer automation is shielded from
  host cursor callbacks/sampling while an agent pointer is active
  (`InputRouter`); a real host mouse press reclaims pointer ownership.
- **Rejected alternatives:** keeping legacy `replay.save` JSON import was
  rejected because recordings are schema-v2 streams and legacy imports had no
  actors/camera; C09 placeholder software `drawReplayLayer` was rejected as
  fake visual output; synchronous main-thread GL rendering was rejected because
  it would stall the editor; an independent Lua timeline/keyframe store was
  rejected in favor of C01/C04/C06/C08/C09 shared owners; duplicating camera
  transforms into a private camera state instead of C04 tracks was rejected
  because preview/export must share the same edited camera.
- **Why chosen:** proves the complete human task through real GUI controls,
  keeps one owner per concept, preserves C08/C09 parallel work, and makes
  preview/export share the exact C06/C04 state.
- **Falsifiable checks:** `test_creative_c07.py` static + 15 mutations;
  `luau-api-docs.py --check`; `test_capability_registry.py`;
  `test_lua_app_layer.py`; visible `video_editor_slice_v1` runtime assertions
  plus independent decode/metric inspection of exported frames.

### Decision log — 2026-12-16 runtime hardening for human editor proof

- **Context:** visible `video_editor_slice_v1` runs on generations 1346–1350
  exposed three integration issues outside the first C07 contract: C09
  provider teardown crash/hang after complete preview artifacts, an unfocused
  GLFW host cursor callback clobbering the agent-injected GUI pointer, and an
  in-flight 4 s preview becoming out-of-duration after Trim Out shortened the
  composition.
- **Decision:** keep C09 parent acceptance of validated provider result/raw
  artifacts on nonzero child exit with early termination after artifact
  validation; make `InputRouter` ignore host cursor callbacks/sampling while
  an agent pointer owns the cursor (preserving it across focus toggles) until
  a real host mouse press; clamp preview requests to the last valid frame,
  retry failures after a short cooldown, and have the human workflow wait for
  the displayed 4 s preview before trimming at 4 s.
- **Rejected alternatives:** waiting indefinitely on provider child exit was
  rejected because engine teardown sometimes hung/crashed after END OF RUN;
  ignoring GUI input failures or treating `preview.frame_failed` as success
  was rejected because the editor must show real frames; allowing the desktop
  cursor to overwrite agent pointer state made visible scenarios
  non-deterministic; suppressing the preview failure race only by asserting
  away `frame_failed` was rejected in favor of the human-like wait.
- **Why chosen:** keeps real 3D rendering and GUI automation truthful and
  reproducible while preserving normal focused human mouse behavior.
- **Falsifiable checks:** generation 1351 visible run `20261216_190534`
  PASS 320 steps/67 assertions with zero prohibited events; independent
  ffprobe/ffmpeg/PIL inspection shows 240 real 3D frames (82k–137k distinct
  colors, luma std ~40), preview/export MAE 3.15 RGB, non-silent audio; offline
  C07/C08 checks 15/15 each.

## R-VIDEO-MUSIC-01 — Saved background music picker

The marker editor offers a searchable saved-song picker using the local
`content/videoeditorcmd/music-paths.json` library. Songs retain their source
start and optional end in seconds, including legacy `offset` entries. Each song
has a volume multiplier. 1.0 preserves source level, 0.5 halves it, and 0.0
mutes it. Preview auditions the selected source range at that level. Apply
places the song at clip time zero, clamped to the clip and selected source
range. Save/reopen and undo/redo retain the selection and multiplier. Preview
and MP4 export use the same audio graph. Adding, editing and deleting library
entries changes the library only. Missing audio is reported. After a successful
MP4 export, open a new Windows File Explorer window with that MP4 selected.

Good evidence is a selected source offset and duration surviving a plan round
trip and matching decoded preview/export audio onset. Bad evidence is silence
at the selected start, playback beyond the selected end, or a missing file
accepted for rendering. The rule owners are `core/music_library.py`,
`editing/music_picker.py`, `core/render_plan.py` and `editing/filtergraph.py`.

### Decision log — 2026-12-23, music picker

Context `ctx-cb0fa8cb2a47`. Reuse the local copy of the original music library
and the existing audio overlay renderer. A separate playback mixer would risk
preview/export drift. Requiring manual file entry loses the saved offsets. Check
with a nonzero source offset, bounded end and a multiplier below one in decoded
preview and export.

### Decision log — 2026-12-24, intro/outro default

Context `ctx-fcac73960c8d` requests the local MiMITA outro asset.
Use `assets/video/mimitaoutrov1.webm` when the intro/outro prompt is left
blank. A custom dropped file remains available and typing `skip` opts out.
Check that blank input resolves to the repository asset and that custom/skip
choices resolve as requested.

### Decision log — 2026-12-24, export reveal

Context `ctx-c0320ad7de60`. After a successful marker-editor MP4 export,
launch a new Windows File Explorer window with that output selected. Do not
open Explorer for failed or cancelled exports. The completion callback is the
existing owner of the success result.


## Proposed live spectator camera and shared presentation controls

### R-SPECTATOR-CAMERA-01 — Target and view

The proposed live spectator interface exposes `spectator_target` and
`spectator_view`. List actors available to the viewer with 1-based numbers,
names and stable actor IDs. Selecting `spectator_target 1` or
`spectator_target 28` selects the corresponding entry in that displayed list.
Resolve the number to an actor ID at selection time so later list changes do
not silently switch the target. Reject an invalid number and report when a
selected actor disappears. Respect the current mode's spectator permissions.

`spectator_view 1stp | 3rdp | auto | cinematic` selects the presentation.
First person follows the target's available eye pose. Third person follows
from outside the actor with obstruction handling. Auto chooses a useful angle
and avoids rapid switching. Cinematic provides adjustable framing and a
presentation preset using existing PostFX controls, with optional 21:9 or
other aspect-ratio framing. Preserve the user's settings and restore them on
exit. A cinematic view can be used for observation without recording.

### R-SPECTATOR-CAMERA-02 — Shared creative controls

Expose camera position, rotation, FOV, aspect framing and available PostFX
parameters as editable presentation controls. Where supported, reuse the
video editor's camera tracks and keyframes for recorded material. Live viewing
must leave simulation state unchanged. Preview and export use the same authored
camera and effect values. Aspect framing must remain visible in preview and
match the export crop or padding. Offer presets and individual controls so
creators can experiment with looks.

### Evidence contract

Proposed bounded events `spectator.target.selected`,
`spectator.view.changed` and `spectator.target.lost` identify the actor ID,
displayed index, requested view and effective view as applicable. Record
rejections for invalid targets and unauthorized views. Verify list indices 1
and 28, actor removal, first/third person, and restoration after exit. For auto,
measure switches over a fixed observation interval and check for oscillation.
For cinematic, compare preview and exported framing and effect values at the
same timestamps. A wrong actor, unauthorized view, persistent settings leak,
or differing preview/export framing fails acceptance. Exact auto selection
criteria, switching thresholds and cinematic preset values require review.

### Existing owners and open decisions

The death spectator path in `src/engine/engine-tick-camera.cpp` forces
freecam from replicated actor state. The replay spectator orbit in
`src/replay/replay-player.cpp` is an existing camera behavior. Reuse
`src/render/post-fx.h` and the replay camera and video editor tracks where
compatible. The proposed live commands are not established by these paths.
Confirm how team selection maps to spectator permission before relying on
`teamswitch 1`. Decide whether cinematic is an independent camera mode or
a presentation preset layered over a view, and whether aspect changes use
letterboxing or a resizable preview viewport.

### Decision log — 2026-12-27, spectator camera proposal

Context `ctx-c380cb20f714`. The user proposed numbered actor selection,
first/third person, automatic and cinematic views, and expanded video-editor
and PostFX utilities. Record these as a design proposal for review. Reusing
camera and effect owners keeps live viewing and authored edits consistent.
Check target identity after roster changes and compare preview with export.
