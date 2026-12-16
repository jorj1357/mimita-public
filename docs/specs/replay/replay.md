# Replay Recording, Editing, and Export

**Purpose:** specify how MiMITA records gameplay and lets people inspect,
replay, edit, and export it.
**Audience:** simulation, networking, animation, audio, effects, rendering, and
creator-tool contributors.
**Status:** active desired behavior; implementation is partial and runtime
acceptance is incomplete. Recorder, player, editor, and export code already
exist in the repository; this document does not claim that every workflow is
currently reliable.
**Does not:** promise deterministic simulation across different machines,
replace live gameplay, or define a separate video-editing application.

## Goals

- Record a short recent segment or a deliberately started and stopped session.
- Review a match, jump through time, and select useful moments.
- Combine ranges from multiple replay files into one creator project.
- Edit camera position and movement, field of view, playback speed, transitions,
  captions, audio, and supported effects.
- Export locally, with clear progress and failure information.
- Preserve a per-tick input-and-state recording for future tool-assisted
  playback and authored scenes.

The replay editor is part of MiMITA's in-game creator workspace. The broader
timeline, imported media, titles, and export workflow are specified in the
[Video Editor](../creator-tools/video-editor.md) document.

## Recording and project data

The user can start and stop a recording through a discoverable in-game action.
The recent-clip action remains a fast path; its current key binding and clip
duration must be read from the active configuration rather than duplicated in
this specification.

An earlier user report described P as saving the last 15 seconds. Verify that
binding and duration against the active configuration before treating them as
current behavior.

Replay data records the events and state required by the existing replay and
effects contracts. It must preserve event order, simulation tick identity,
actor state, relevant inputs, sounds, animation, and effect events. Use the
shared gameplay and presentation paths during playback rather than replay-only
implementations.

Vehicle Arena match capture must additionally retain vehicle movement and
control state, ball state and car-ball contact events, authoritative goals and
resets, team scores, match phase, and authoritative timer/tick timing. Preserve
the ordering between a vehicle input, predicted contact, server confirmation or
correction, and any resulting goal. Compatible replay playback must present the
same vehicles, ball events, goals, and timing; this requirement does not claim
cross-machine deterministic simulation. See
[`vehicle-arena.md`](../gamemodes/vehicle-arena.md) for mode acceptance.

Long recordings must be written and read incrementally so duration is not
limited by holding the entire recording in memory. A project may refer to
multiple replay files and ranges without copying each source into a duplicate
large file. Missing or incompatible sources must be reported clearly.

## Editing behavior

- Scrub and play at normal, slowed, and accelerated speed.
- Select an interval, trim it, and arrange ranges from multiple replays.
- Place and animate replay cameras, including position, orientation, and field
  of view.
- Control supported effects, transitions, motion blur, and audio levels.
- Choose whether playback includes captions and relevant chat presentation.
- Save edits as a separate project; never rewrite the original replay when
  trimming or arranging a movie.
- Undo and redo project edits.

Simulation-tick timing is authoritative for recorded events. Rendered output
may use another frame rate by sampling replay time; output frame rate must not
alter gameplay or event order.

## Fidelity and tool-assisted playback

The first correctness target is playback fidelity for the same replay data and
compatible game content. Replays must identify incompatible content or
configuration rather than silently presenting a materially different result.
Ragdoll state, sound retriggering, animation, and effects each require separate
acceptance; a successful export does not prove those details are correct.

Future tool-assisted playback may replay recorded inputs through the normal
simulation and compare the resulting state against recorded checkpoints. Exact
replay on the same build, configuration, assets, seed, and fixed-tick sequence
is a staged engineering target.

The long-term vision is for an NPC to reproduce a long recorded performance
across machines with negligible positional error, with an aspirational
one-hour position error below 0.00001 world units. This is a research goal
only; it is not a current acceptance requirement or implementation milestone.
Cross-machine determinism must not be claimed until measured across supported
hardware, builds, configurations, and content.

Exact input/state reproduction is the replay and regression mode. It is not the
runtime NPC decision policy. A movement demonstration may be segmented and
annotated to author reusable Luau skills, but a live NPC must select and adapt
those skills from current goals, world facts and movement state. The NPC behavior
contract owns that dynamic policy; this replay contract owns faithful capture
and playback of the source trace.

## Decision log

- 2026-12-15 — A tick-accurate human movement recording is a reference and
  regression trace for dynamic NPC skill authoring, not a fixed policy script.
  Exact trace playback remains useful for replay fidelity, while Luau makes
  context-sensitive runtime choices. Context: `issue-b3d7a9a0efb8`.

## Export and performance

Interactive and headless export use the same render path and report
equivalent final status. Interactive export shows progress at least once per
60 source simulation ticks and reports completion or failure. Export must not
require every frame to be displayed in a visible window.

Editing input remains responsive while final frames are rendered. Measure
preview frame time, export throughput, memory use, and frame pacing on named
hardware. A 240-FPS export on a low-end device remains an aspiration to measure,
not a universal guarantee. Follow the fixed 60-Hz gameplay simulation rule;
do not raise the simulation tick to meet an export frame-rate target.

## Reported problems to verify

Earlier user notes reported missing ragdoll fidelity, sounds not retriggering,
and export failures. These are investigation targets, not proof of current
behavior. The 2026-10-27 export screenshot records an exit-code-3 failure with
unknown cause; retain its evidence and diagnose from the exact export request,
subprocess output, and live journal before assigning an owner.

## Acceptance scenarios

1. Start and stop a recording, reopen it, and verify actors, audio, animation,
   effects, and tick positions.
2. Export a recent clip and a long recording without unbounded memory growth.
3. Build one project from ranges in multiple replay files and preserve the
   source files.
4. Edit a replay camera, field of view, audio, and an effect, then confirm the
   export matches the project.
5. Interrupt or fail export and show a useful status while leaving the
   project and source replay recoverable.
6. Compare same-build input replay against recorded checkpoints; report
   cross-machine results separately.
7. Record and reopen a complete Vehicle Arena match; verify vehicle motion,
   contested ball contacts and their confirmed outcomes, goals, resets, score,
   phase, and timer align at the same simulation ticks.

## Capture schema, coverage and incremental I/O — 2026-12-15

**Rule R-REPLAY-CAPTURE-01 (draft, issue-09ac398deea2):** a recording is a
versioned, append-only, compact lossless description of observed gameplay and
presentation. It identifies every visible element with a stable recorded ID and
records source ticks, cameras, actors/body poses, weapons, effects/tracers/
damage numbers/particles/decals, vehicles, ball, projectiles, dynamic lights,
world objects, animation/action and RNG state, audio and killfeed events, HUD
state, creation/destruction, and map/asset/material identities. Every required
category is either present with counts/IDs or explicitly listed as unsupported
with a reason and reconstruction plan (no silent omission). Testing/scenario
capture and creative/gameplay capture reuse the same capture manifest
vocabulary and event envelope; creative edits never rewrite a source recording.

**Stream format (schema version 2, `.replaylog.jsonl`):** line 1 is a `header`
record (record_id, source_kind `gameplay|test|creative`, schema_version,
tick_rate, start_tick, UTC start time, map/asset/config/build identity, RNG
seed); each following record is one `tick` record (tick, time, input, camera,
actors — first full snapshot then lossless `delta:true` field deltas — effects,
changed entities/HUD/actor-ext, sounds, killfeeds, lifecycle);
the final line is a `footer` record (total/duration ticks, stop time,
categories present/absent/unsupported, coverage counts, bounded index of
tick→byte offset, write/flush/RSS stats, and `source_hash` = SHA-256 of every
byte before the footer). Long recordings are appended and flushed incrementally
with bounded recorder/ring state; readers verify the hash and reconstruct by
streaming with bounded working state, and seek through the footer index.
Legacy JSON recordings carry the same `manifest`/coverage/entity/HUD fields and
a canonical schema-2 `source_hash` computed with the hash field absent. A
missing/corrupt/hash/schema-incompatible source is rejected explicitly
(`replay.source.rejected`), never silently substituted.

**Recording-time expected checkpoints:** at a bounded cadence (first tick, 1 s,
then every 10 s, at most 32 per recording) the recorder emits
`replay.record.checkpoint` with live camera, sampled actor/entity/HUD state,
audio/effect counts and stable IDs. Verification reconstructs the same tick
from the written file and compares within 1e-4 world units/radians (floats),
exact IDs and exact audio event ticks; mismatches fail the verification.

**Explicit unsupported categories (with reconstruction plan):** full skeletal
rig/skinning beyond the existing 6-part rig (plan: extend pose table to full
skeleton without changing the ID contract); microphone/voice-chat continuous
audio (plan: capture the existing audio bus/mic track when enabled by config);
HUD captions/layout geometry beyond captured semantic HUD elements (plan:
capture layout/caption owner snapshots); full ragdoll joint physics (plan:
capture ragdoll constraint state from the ragdoll owner). These are listed in
every recording summary as unsupported rather than silently missing.

| Event | When | Required fields | Proves |
|---|---|---|---|
| `replay.record.started` / `replay.record.stopped` | Recording lifecycle | `record_id`, `source_kind`, `schema_version`, `tick_rate`; stopped adds `path`, `source_hash`, `duration_ticks`, `total_ticks`, `categories_present`, `categories_absent`, `categories_unsupported` (with reasons/plans), `coverage`, `bytes`, `perf` | Capture started and produced a complete, hashed, category-summarized recording |
| `replay.record.checkpoint` | Bounded sampling while recording | `record_id`, `tick`, camera, sampled actors/entities/HUD, audio/effect counts/ticks, stable IDs | Live expected state exists independently for reconstruction comparison |
| `replay.verify.completed` / `replay.verify.failed` | Incremental verification of a source | `path`, `source_hash`, `total_ticks`, `bytes_read`, `duration_ms`, `checkpoints_checked`, `coverage` / `reason` | Source hash, tick continuity, coverage and reconstructed state verified or explicitly rejected |
| `replay.source.rejected` | Load/play/export/verify rejects source | `path`, `reason`, `expected_hash`, `actual_hash`, `context` | Missing/mutated/incompatible source is not silently substituted |
| `replay.inspect.sampled` | Explicit tick inspection | `path`, `tick`, reconstructed camera/actors/entities/HUD/audio summary | Recorded state can be reconstructed and inspected at a source tick |
| `replay.playback.started` | Playback begins | `replay_id`, `source_hash`, `path`, `start_tick`, `timebase`, `output_fps`, `instance_id` | Playback started without mutating the source |
| `replay.export.started` / `.progressed` / `.completed` / `.failed` / `.validated` | Replay export lifecycle | job/source id+hash, output path, settings, bounded progress, validation fields; `.validated` only after full decode | Export lifecycle is observable and validated |

Bad/prohibited: source hash mismatch or missing source accepted; source replay
mutated by creative edits; category omitted without summary/unsupported entry;
recording memory grows with duration; validation reported without decode;
reconstruction mismatch beyond tolerance; per-tick unbounded event emission.

Commands: `record_start [source_kind]`, `record_stop`, `replay.verify
<path>`, `replay.verify_latest`, `replay.inspect <path> <tick>`,
`replay.inspect_latest <tick>`; existing `replay.record`/`replay.stop` remain
and share the same capture architecture. Scenario/test capture keeps its
existing `scenario.record.*` roundtrip and shares manifest/coverage vocabulary.

### Decision log — presentation capture

- 2026-12-15 — Presentation-complete capture uses schema v2 incremental
  `.replaylog.jsonl` plus enriched legacy JSON, a stable ID/category manifest,
  bounded live checkpoints and explicit unsupported classifications; test and
  creative capture share the manifest/event vocabulary. Decision context:
  `issue-09ac398deea2`, user context `ctx-081eb86c30e2`. Falsifier: a listed
  category is missing from a recording without an unsupported entry, a source
  mutation is accepted, or a >ring recording fails continuity/hash/bounded-read
  verification.
- 2026-12-16 — Stream actor records after each actor's first full snapshot are
  lossless deltas (`delta:true`, `id`, only changed fields); readers merge them
  into bounded live actor state before checkpoint/coverage comparison. Why:
  the 2026-12-16 01:11 UTC jugger_horde run wrote 193 MB for ~70 s because 100
  moving actors repeated identity strings and unchanged 6-part pose tables every
  tick, and `replay.verify_latest` then performed a full hash-validation pass
  and a second JSON/reconstruction pass on the main thread, exceeding the 15 s
  command delivery window. Verification now hashes, parses, reconstructs and
  compares checkpoints in one streaming pass for schema v2 streams; inspection
  reports `tick_found`/`checkpoint_recorded`/`checkpoint_verified` and sets
  `tick_verified` only after an actual checkpoint comparison; checkpoint
  loading falls back to `MIMITA_EVENTS_FILE` because the game-DLL logging
  bridge does not own `eventsPath()`. Runtime rehearsal now uses the lighter
  vs_jason Dust2 match (`launch_mode 46`) rather than jugger_horde's 100-actor
  roster. Playback/export end-to-end lifecycle acceptance remains owned by
  C09/C07; this recording scenario proves record/verify/inspect only.
- 2026-12-16 (final gen1316 proof) — Checkpoints are also persisted beside each
  stream in a bounded `<recording>.checkpoints.jsonl` sidecar (rewritten per
  session, copied by mutation fixture preparation) and `loadCheckpoints`
  prefers the current journal then the source sidecar, so verifying copied or
  mutated fixtures in a later run still performs checkpoint comparison. The
  unsupported coverage entries for `captions` and `voice_chat` are stored in
  the coverage object before the unsupported-branch `continue`. Verify and
  inspect commands enqueue their file work through the resident host Jobs
  capability (`runDetached`) behind a serialization mutex; the frame thread
  returns `terminal.command.completed` immediately and scenarios wait for
  `replay.verify.completed`/`replay.inspect.sampled` or path-filtered
  `replay.verify.failed` events. Gen1316 runtime proof: completeness run
  `20261216_040913` PASS 40/40 (4675 ticks, 9 checkpoints, verify 3280 ms),
  vehicle run `20261216_041108` PASS 29/29 (705 ticks, 3 checkpoints, verify
  417 ms), mutations run `20261216_041313` PASS 6/6 (four rejected reasons:
  source_hash_mismatch, category_missing:damage_numbers,
  checkpoint_mismatch:actor_missing, source_missing).

## Related specifications

- [Video Editor](../creator-tools/video-editor.md)
- [Distribution](../distribution/distribution.md)
- [Effects and replay fidelity](../effects/effects.md)
- [Performance](../performance/performance.md)
- [Accessibility and portability](../../architecture/accessibility/accessibility.md)

### Tick-authored TAS files and capture-to-clip flow — 2026-11-28

> “save a tas file + run it on any fps performance etc”

Interpretation: a TAS file is a portable, versioned gameplay input sequence, not a video or a list of render-frame transforms. It records one authoritative input sample per simulation tick and enough identity/checkpoint information to replay, inspect, and report divergence. Playback must be independent of render FPS. Exact cross-machine playback remains a measured support target; a file must disclose incompatible game/content identity rather than silently claim the original outcome.

> “press P to export and it has voice acivity picke dup”

Interpretation: the recent-clip action should offer a quick path from live duels or vehicle matches into a saved editor project and export. When the active capture configuration enables microphone/voice recording, retain the voice track and its timing alongside game audio and replay events so the user can include it in the clip. Preserve the existing rule that the binding is owned by active configuration; do not hard-code P here. This is a capture and editing path, not automatic publication.
