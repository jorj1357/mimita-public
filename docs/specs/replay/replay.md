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

## Non-destructive replay-world editing and independent cameras — 2026-12-16

**Rule R-REPLAY-WORLD-01 (issue-55a96d192b8b):** a recorded gameplay
world can be opened into a non-destructive editing session, reconstructed at
any integer source tick or fractional presentation time, scrubbed forward and
backward, and layered with persisted C01/C04 edits without changing a byte of
the source recording. The source remains identified by `replay_path` and
`source_hash`; every open rejects a missing/corrupt/incompatible source through
the C05 `replay.source.rejected` owner and never substitutes another file.

**Stable addressing.** Recorded actors keep their C05 stable actor ID
(`id`); their C04 target identifier is the lossless address
`actor:<escaped-id>` (characters outside `[A-Za-z0-9_.:-]` become `_HH`
hex escapes; overlong IDs keep a SHA-256 suffix). Recorded effects are
addressable by event identity `effect:<event_id>` and by presentation type
`effect_type:<escaped-type>`. Inserted world objects and lights use their
authored durable object ID, and independent cameras use their authored camera
ID (`camera-<slug>`, default/contract-compatible first camera `camera-main`).
Addresses survive actor spawn/death/lifetime changes because the address is
derived only from the recorded identity, not from list position or tick.

**Reconstruction and overrides.** `replay.world.state.reconstructed` reports
a bounded summary of `source_tick`, `fractional_tick`, `time_us`, `source_hash`,
`state_hash`, camera fields (mode/source/camera id/position/yaw/pitch/roll/fov/front/
quaternion/keyframed/tracking), actor/effect/entity/HUD/inserted counts and
primary actor fields, override count, revision/content hash, `immutable_source`,
`live_session_mutated`, and explicit `unsupported_categories`/`unsupported_details`;
the full reconstructed state (per-actor stable id/address/type/position/
rotation/opacity/scale/visible/health/dead, per-effect event_id/type/address/
visible/position, inserted objects/lights, entities/HUD/animations/assets) is
returned by the capability, console and Lua API result so the event stays below
the host log payload limit and is never replaced by a truncation notice.
Fractional times sample the source frame with linear position/rotation/velocity and
quaternion slerp for pose parts, plus time-evaluated C04 properties; integer
times return exact recorded values. Persistent edits submit C01 operations
(`create`, `set`, `property.define`, `property.keyframe`) and evaluate through
C04 typed property tracks. Supported recorded actor overrides are `visible`,
`opacity`, `position`, `rotation`, `scale`; effect visibility supports
`visible` on `effect:<id>` and `effect_type:<type>`. Inserted kinds are
`light`, `image`, and `object`, with position/size/radius/color/intensity/
visible/enabled authorable through C01 plus C04 properties. Undo/redo/save/
reopen are owned by the C01 journal/snapshot and C04 track evaluator.

**Independent cameras.** Recorded player camera playback (`recorded`) stays
untouched unless the owner selects another camera. Independent cameras store
C04 tracks on the camera target with the C07-shared property names
`transform.position` (position), `transform.rotation` (quaternion
`[x,y,z,w]`, replay-editor `-Z` forward convention), `roll` (scalar), and
`fov` (scalar); C06 also accepts `position`/`rotation` aliases on input and
evaluates both. Interpolation uses C04 validated modes (linear, constant,
cubic Bezier, quaternion slerp/nlerp, custom Lua). Keys evaluate exactly and
hold before first/after last. Object tracking persists `track_target`
(string) and `track_offset` (position) tracks, samples the target world
position from the same reconstructed actor/inserted state at time_us, adds the
offset, and selects a quaternion-safe look-at with a deterministic fallback up
	vector when the view direction is within 1e-4 of world up, so tracking and
	animated camera position coexist without gimbal singularities. Fly mode
	reuses map-editor-style forward/right/up movement, shift/control speed
	scaling, and yaw/pitch/roll/FOV mutation; it is view state only.

**Exposure.** Console command `replayworld <action> [key=value ...]` (alias
`replay.world`) and Lua `creative.replayworld_<action>` table calls use the
same C06 entrypoint as native C02 capabilities under `replay.world.*`
(`open`, `status`, `objects`, `seek`, `scrub`, `reconstruct`, `compare`,
`override`, `effect_visibility`, `insert`, `camera_create`, `camera_set`,
`camera_keyframe`, `camera_activate`, `camera_track`, `camera_evaluate`,
`fly`, `close`, plus offline `reconstruct_source`). The registry entry for each
capability advertises args, return kind, emitted events, reversibility,
durability, source/owner, and example. C09/C07 can call the C++ API in
`src/replay/replay-world.h`; `reconstruct_source` validates a C05 source and
returns the same deterministic source reconstruction without mutating the
live session.

**Events.** `replay.world.opened` records project/replay path/source hash/
record id/source kind/schema/map/tick rate/total ticks/stable identity count/
creative revision+content hash/unsupported lists/`immutable_source=true`.
`replay.world.seeked` records action (`seek`/`scrub`), from/to/source/
fractional tick, time_us, signed delta/direction, camera mode/pose/fov;
`replay.world.state.reconstructed` carries the reconstructed state;
`replay.world.state.compared` records expected/actual fields,
`compared_count`, `mismatch_count`, `match`, and each mismatch; camera
lifecycle events (`replay.world.camera.created/updated/keyframed/activated/
tracked/evaluated`) identify project/source hash/camera/property/time/value/
interpolation/revision/content hash; `replay.world.override.set`,
`replay.world.effects.updated`, and `replay.world.object.inserted` identify
stable target/address/property/value/revision/content hash and
`source_immutable=true`; `replay.world.fly.updated` records pose/fov.
`replay.source.rejected` remains the C05 rejection event. Prohibited/bad:
accepting a source hash mismatch, rewriting or replacing the source file,
silently dropping an unsupported category, accepting a malformed/non-finite
override or keyframe, evaluating a recorded actor override against the wrong
stable identity, or reporting a compare match when any requested field differs
outside tolerance.

**Explicit unsupported recording categories (not claimed as implemented):**
full skeletal rig/skinning beyond the recorded 6-part rig (`skeletal_full_rig`),
continuous microphone/voice-chat audio (`voice_chat`), HUD captions/layout
geometry beyond captured semantic HUD elements (`captions`), and full ragdoll
joint physics (`ragdoll_joint_physics`). Source metadata from C05 is surfaced
verbatim in open/status/reconstruct state; no fake overlay is advertised for
these categories. Other presentation categories not yet editable through C06
(weapons beyond actor state, HUD text styling, decals/particles beyond recorded
effect events) are left unmodified and reported as recorded, not silently
pretended.

| Event | When | Required fields | Proves |
|---|---|---|---|
| `replay.world.opened` | Verified C05 source loaded into C01 project | project_id, replay_path, source_hash, record_id, source_kind, schema_version, map_name, tick_rate, total_ticks, stable_actor_ids, identity_count, revision/content_hash, unsupported_categories/details, immutable_source | Source verified; non-destructive session opened with stable identities and unsupported disclosure |
| `replay.world.seeked` | Seek/scrub command | project_id, replay_path, source_hash, action, from_tick, to_tick, source_tick, fractional_tick, time_us, delta_ticks, direction, camera fields | Random-access forward/backward scrub evaluated at exact source/fractional time |
| `replay.world.state.reconstructed` | Reconstruct/compare/seek/scrub | bounded state summary plus source_tick/fractional_tick/time_us/source_hash/state_hash/offline/live_session_mutated; full state returned by API/capability/Lua | Expected versus actual reconstructed world state is observable |
| `replay.world.state.compared` | Compare command | project_id, source_hash, source_tick, fractional_tick, time_us, compared_count, mismatch_count, match, expected, actual, mismatches | Positive match and deliberate wrong expectation mutation fail visibly |
| `replay.world.camera.created` / `.updated` / `.keyframed` / `.activated` / `.tracked` / `.evaluated` | Independent camera lifecycle | project_id, source_hash, camera_id, property, time_us/value/interpolation (as applicable), mode/target/offset/tracking, revision/content_hash | Independent camera edits/keyframes/tracking persist via C01/C04 and evaluate at source time |
| `replay.world.override.set` / `replay.world.effects.updated` / `replay.world.object.inserted` | Non-destructive override/effect visibility/insert | project_id, source_hash, target_id/address, property/value, revision/content_hash, source_immutable; inserted kind/position/radius/color/intensity | Edits persist through C01/C04 without rewriting source |
| `replay.world.fly.updated` | Fly-camera input/state update | project_id, source_hash, action, camera_mode, position, yaw, pitch, roll, fov | Map-editor-style fly controls mutate view state without touching source |
| `replay.source.rejected` | Source validation fails on open | path, reason, context, expected/actual hash | Missing/mutated/incompatible source is rejected |

Commands: `replayworld describe|status|presentation|open|objects|seek|scrub|
reconstruct|reconstruct-source|compare|override|effect-visibility|insert|
camera-create|camera-set|camera-keyframe|camera-activate|camera-track|
camera-evaluate|fly|close`; Lua:
`creative.replayworld_describe/status/presentation/open/objects/seek/scrub/
reconstruct/compare/override/effect_visibility/insert/camera_create/camera_set/
camera_keyframe/camera_activate/camera_track/camera_evaluate/fly/close/
reconstruct_source`.

### R-REPLAY-WORLD-02 — Generalized worker-safe presentation reconstruction

C06 exposes `ReplayWorld::reconstructPresentation(replayPath,
fractionalTick, projectId, cameraId, projectStateOverride, PresentationFrame&,
error, trackTimeUs)` and `presentationToJson`, plus direct schema-v2
`describeRecording`/`replayworld describe` (`replay.world.describe`) and
`replay.world.presentation`/`creative.replayworld_presentation`. Input is a
hash-verified C05 schema-v2 stream, optional immutable project state override,
active camera id and fractional source tick. The result is pure data
(`PresentationFrame`) with no GL/rendering or live-session mutation so C09
background workers, C07 preview/editor and Lua consumers evaluate the same
state.

Supported presentation fields: direct schema-v2 import/validation with
`source_hash`, `record_id`, schema/tick rate/total ticks; immutable source flag;
map references (`map_name`, `map_path`, `map_identity`, `map_ref`), asset
references/materials, lighting and world metadata; stable actor addresses,
model/outfit/avatar/character/weapon references, transforms, velocities,
quaternions, health/ammo/dead/shooting/reloading/grounded flags and recorded
6-part body animation poses plus actorExt animation/action state; weapons;
projectile-classified effects and projectile entities; full recorded effect
fields (direction/from/to/rotation/scale/color/velocity/normal/lifetime/
gravity/asset/material/sound/source-target ids/beam/burst/dash) and visibility;
schema-v2 entities (ball/vehicles/projectiles/dynamic lights/world objects)
with stable `entity:<id>` addresses; semantic HUD elements (`hud:<id>`);
creation/destruction lifecycle events at the source tick; inserted lights,
images and objects with evaluated C04 transforms/color/intensity; recorded player
camera plus every independent C01 camera evaluated through C04
`transform.position`/`transform.rotation` quaternion/`roll`/`fov` and tracking;
and non-destructive C01/C04 overrides applied at evaluation time. Hidden actors,
effects and disabled entities remain visible in state (`visible=false`) with
hidden-id lists while `scene` carries the render-ready non-hidden state.

Time contract: source sampling interpolates requested fractional tick; C04
override/camera tracks evaluate at `trackTimeUs` when provided (project timeline
time for C07/C09) or source time otherwise, with both values reported
(`time_us`, `track_time_us`). Source cache rechecks file size, mtime and SHA-256
on every call; changed/missing/corrupt/hash-mismatched sources reject explicitly
(no silent substitution). Independent camera ids must name a C01 `camera` object
or fail `camera_not_found`; `recorded`/empty selects recorded camera and `fly`
requires live fly state.

Good events: `replay.world.recording.described` (source_hash, record_id, tick_rate,
total_ticks, map_name, map_path, asset_count, direct_import, immutable_source);
`replay.world.presentation.reconstructed` (source_hash, state_hash, fractional
tick/time/track time, camera id/mode/pose/quaternion/fov, actor/entity/inserted/
weapon/projectile/hud/asset counts, immutable_source); `replay.world.status.read`
(non-empty emittedEvents for C02 validation). Bad/prohibited: accepting invalid
or mutated source, evaluating at wrong time/camera, mutating the live session
or recording during offline reconstruction, silently dropping schema-v2
entities/hud/animations, or advertising unsupported capture categories as
implemented. Unsupported categories remain explicit: `skeletal_full_rig`
(beyond 6-part rig), `ragdoll_joint_physics`, `captions` (beyond semantic HUD
elements), `voice_chat`.

### Decision log — non-destructive replay-world editing

- 2026-12-16 — Persist replay-world edits only through C01 operations and C04
  property/keyframe tracks on a separate C01 project (source recording read-only
  and hash-verified at open). Why: reuses the verified operation pipeline,
  journal/snapshot, undo/redo, property interpolation and preview/export
  consumers; a parallel override file or in-place source edit would duplicate
  state and risk mutating the recording. Rejected alternatives: direct mutation
  of `ReplayClip` (violates user's “original recording should remain intact”),
  and a second keyframe evaluator (would diverge from C04/C07). Context:
  `issue-55a96d192b8b`, user context `ctx-8639c72f32f4`, human quote “The
  original recording should remain intact.”
- 2026-12-16 — Use lossless stable target addresses (`actor:<escaped-id>`,
  `effect:<event_id>`, `effect_type:<escaped-type>`) because C01 identifiers
  allow `:._-` but not spaces, while C05 recorded IDs may contain arbitrary
  text. Why: stable identity survives entity lifetime changes and maps back to
  the recorded ID without list-order indexing. Falsifier: an override applied
  to one actor must never appear on another actor or vanish on respawn/tick
  change.
- 2026-12-16 — Independent cameras reuse C07's C04 target/property contract
  (`camera-<id>`/`camera-main`, `transform.position`, `transform.rotation`
  quaternion, `roll`, `fov`) and C06 accepts `position`/`rotation` aliases.
  Tracking evaluates target world position at the same time_us and applies
  offset; orientation comes from a quaternion-safe look-at with deterministic
  pole fallback, while animated position remains independent. Why: one camera
  track owner shared with the video editor and compositor; falsifier: create
  two cameras, keyframe pose/roll/FOV and track an actor over moving ticks with
  exact evaluated values and no NaN/singularity event.
- 2026-12-16 — C09 requests deterministic reconstruction: expose
  `reconstruct_source`/`replay.world.reconstruct_source` and C++ declaration
  `ReplayWorld::reconstructSource(...)` returning a verified source state
  without mutating the live session, plus live `reconstructAt`. Why: export
  and compositor frame sampling must be deterministic and not race editor
  session state. Falsifier: two offline reconstructions at identical
  source/fractional time produce identical `state_hash` and the source hash
  remains unchanged.
- 2026-12-16 — Unsupported categories are passed through from C05 footer
  metadata and explicitly listed in open/status/reconstruct events; no visual
  edit surface is claimed for full skeleton, ragdoll joints, captions or voice
  chat. Why: honest capability tracking per human rule.
- 2026-12-16 — Generalized C06 presentation reconstruction is pure data (C++
  `PresentationFrame` + JSON state) with a worker-safe `projectStateOverride`
  and explicit `cameraId`/`trackTimeUs`, rather than performing GL rendering or
  reading the live session inside replay-world. Why: C09 owns GL/readback and
  background export, C07 owns editor UI; one C06 reconstruction feeds both and
  avoids duplicating evaluation or touching the live session (Agent3/Agent1
  C06→C07/C09 contract, `issue-55a96d192b8b`). C05 `loadStreamClip` does not
  expose schema-v2 entities/hud/actorExt/lifecycle, so C06 parses those sparse
  extension channels into its own presentation supplement instead of widening
  high-fanout `replay-scene.h`. Falsifier: source/entity/actor fields at
  fractional tick and independent camera pose must match between JSON state,
  `PresentationFrame`, and C07/C09 consumers; mutation/corruption rejects.
- 2026-12-16 — Direct schema-v2 `.replaylog.jsonl` import metadata is added to
  the existing C04 video-project-store import path using C05
  `validateSourceBeforeLoad` + footer/header manifest rather than converting the
  stream to a baked legacy JSON replay. Why: the editor/compositor must import
  verified recordings directly while preserving the immutable source and using
  the C06 provider at render time; falsifier: legacy JSON import and
  schema-v2 import both produce valid C04 sources with the same range/timing
  rules and unchanged source bytes.
- 2026-12-16 — `replay.world.status` now emits `replay.world.status.read` and
  the capability declares that real event; `describe`/`presentation` expose
  manifest and full presentation reconstruction to console/Lua. Why: C02
  registry validation requires non-empty emitted events and Lua/editor
  consumers need discoverable validation/state operations.
- 2026-12-16 — `replay.world.state.reconstructed` emits a bounded summary
  (camera/source/time/counts/primary actor/offline + state_hash) rather than
  the entire generalized state object, while the API/capability/Lua result
  remains full. Why: the game-DLL host log bridge replaces payloads over
  `kMaxLogPayloadBytes` with a truncation notice; after schema-v2 entities/HUD/
  assets were added the old full-state event exceeded the limit and broke the
  gen1334 runtime assertions. Falsifier: both C06 visible scenarios report all
  camera/offline/actor summary assertions on a freshly published generation
  while `creative.replayworld_presentation` still returns full state.
