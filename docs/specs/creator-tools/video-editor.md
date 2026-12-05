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

After Vehicle Arena replay fidelity is established, prioritize a quick clip
path before advanced camera tooling or automatic highlight selection: choose a
recent replay moment, add a text title/caption, preview, and export. Keep the
recent-clip action and selected range discoverable; preserve the source replay
and save edits non-destructively in the project. Advanced camera controls and
automatic highlights remain later editor work.

## Project contents

A video project can refer to:

- one or more MiMITA replay ranges;
- imported video and still images;
- music, sound effects, and recorded or generated voice;
- titles, subtitles, and optional speaker labels;
- camera paths, field-of-view changes, transitions, and visual effects;
- output dimensions, frame rate, and quality settings.

The editor should preserve source files and replay data. Edits are
non-destructive project instructions until the user exports a finished file.
Projects should report missing media clearly and let the user relink it.

### Persistent composition model

A video project is a versioned, non-destructive document separate from any
single replay's `.rple.json` edit. Its initial replay-composition slice stores:

- `schema_version`, stable `project_id`, monotonic `revision`, and a project
  content hash;
- replay source records keyed by `source_id`, containing the source path,
  SHA-256, source tick rate, and total source ticks;
- ordered tracks with stable IDs and a track kind;
- clips containing stable IDs, `source_id`, an inclusive start and exclusive
  end source tick, a non-negative project `start_us`, and positive rational
  playback speed;
- clip-local camera keyframes addressed by source tick.

The first in-game proof surface is the `video_project` terminal command with
`create`, `add-replays`, and `open` operations. Project IDs are 1–64 lowercase
letters, digits, `_`, or `-`. One project revision is limited to 128 replay
sources, 64 tracks, and 4096 clips; exceeding a limit rejects the complete
edit. Revisions are append-only under `replays/video-projects/<project_id>/`
and are identified by revision number and content hash. If concurrent writers
produce more than one head at the same revision, the store reports a conflict
instead of choosing one silently. This command surface is an in-game
inspection/authoring path; it does not count as timeline UI acceptance.

The project timebase is integer microseconds. Clip positions and durations are
computed from their original source ticks and rational playback speed, never by
repeatedly adding rounded durations. Replay clip ranges must be non-empty and
within the source's declared tick range. Every referenced replay is checked
against its recorded SHA-256 before preview or export. A missing or changed
source keeps the project editable, emits `video_editor.media.missing`, and
cannot be silently substituted. Save writes a complete validated revision
atomically; a failed save preserves the last valid revision. A project must be
able to persist and reopen clips from at least three replay sources before the
render/export acceptance work begins.

This first persistence slice does not claim that replay ranges can already be
composited into one rendered video. Text/image/audio layers, transitions,
effects, project preview, and final encoding retain the requirements below and
must be added to this same project document before the 60-second export can
pass.

## Editing experience

- Provide a timeline with selectable, draggable clips and clear track labels.
- Make the visible selection match the item that receives keyboard, pointer,
  or controller actions. A click must not activate a nearby control.
- Support trim, split, reorder, audio level, fades, titles, captions, and
  preview. Undo and redo cover edits to the current project.
- Let users select, move, and keyframe replay cameras and supported effects
  without changing the recorded gameplay.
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
without rendering every frame into a visible game window.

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
7. Build and export a 60-second video from at least three different MiMITA
   replays. Include camera keyframes, text, an imported image, imported custom
   audio with independently changed speed and pitch, fade-to-black, a video
   crossfade/mix, and a white flash. Reopen the project, fully decode the
   export, and verify its duration, streams, replay IDs, frame count, and audio
   samples.
8. Break one media reference and submit one invalid edit, then verify the error
   is visible, the last good project is intact, and the export is never marked
   valid.
9. Complete the export while interactively using MiMITA. For the declared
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
Project time uses integer microseconds, while replay positions remain integer
source ticks and playback speed is rational.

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
