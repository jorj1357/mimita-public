# MiMITA Creator Studio

**Status:** DRAFT — target contract for review. Implementation must follow the
ordered migration phases and the focused owner specs below.
**Owner:** creator-tool integration. **Companions:** video editor, DAW, code
editor, Luau world scripting, live voice generation, world projects, replay,
audio, GUI, hot reload, performance, NPC interaction, and RPG profile owners.
**Does not:** replace the game, create separate user-facing editor apps, define
one universal project format for every media type, publish media automatically,
or authorize scripts to bypass game authority.

## Purpose

Make one MiMITA application the place to play the game and create worlds,
videos, music, and scripts. The existing replay and map editors remain usable;
the video editor, DAW, and Luau code/place editor become integrated workspaces
inside the running `mimita.exe` window. A creator can move from a game replay to
video editing, from an audio arrangement to a game actor voice, and from a world
project to its scripts without launching another user-facing application.

Prefer current game systems and safe combinations of their capabilities. Add
C++ only where an existing owner cannot express the required behavior. New
feature behavior stays live-fixable through the game generation and project
reload paths; ordinary creator-tool corrections do not require restarting
`mimita.exe` or losing the world/session.

## Scope / does not

This contract owns the integrated workspace entry points, editor-to-editor
project handoffs, the common project browser, save/reload continuity, and the
shared creator-tool proof contract. The focused editor specs own their editing
models and file formats. Existing world-project, replay, audio, actor, GUI,
profile, navigation, and networking owners remain authoritative for those
systems.

The Studio includes:

- the existing in-game map/world and animation editors;
- a replay-based video timeline and export workflow;
- a multitrack audio editor/DAW with imported audio and generated instruments;
- editable text-to-speech voices usable by any supported actor/NPC;
- a Luau code editor for world scripts and bounded editor automation;
- in-app browsing, creation, reopening, versioning, and forking through the
  existing project owners.

## First playable workspace

The Create dashboard is the shared entry point for 2D, 3D, audio, video, and
code work. Each workspace opens its own validated project through the existing
project owners. The first playable milestone is **Create → Video → New project**
through replay selection, music sync, timeline editing, save/reopen, and local
export. See the [video editor slice](video-editor.md#first-playable-slice--replay-to-a-music-edit).

The dashboard shows the available workspaces and clearly identifies those that
are not yet usable. Moving between workspaces preserves the current project
and provides an explicit way back. The video milestone can use imported music
without requiring a complete DAW. Later workspace handoffs should reuse saved
assets and project identities through the owners described in their specs.

The milestone is accepted when a player can create, edit, reopen, and watch
the exported video from inside this flow. Verify the actual export and review
the interaction separately from source or build evidence.

This spec does not promise that every professional-editor feature is already
available, allow scripts to access the operating system or arbitrary files,
make remote sharing mandatory, or change the fixed 60 Hz gameplay clock.

## Evidence contract

Events use the common structured JSONL envelope. Event emission is edge-based,
sampled, or aggregated at 1 Hz; never emit one event per rendered frame or
audio sample.

### Good events

| Event | When | Required fields | Proves |
|---|---|---|---|
| `creator.workspace.opened` | an in-app editor workspace opens | `pid`, `workspace`, `project_kind`, `project_id`, `revision` | the editor is running in the game process with an identified project |
| `creator.project.loaded` / `.saved` | a project revision loads or saves | `project_kind`, `project_id`, `revision`, `content_hash`, `result` | the correct project revision is persisted and reopened |
| `creator.media.relinked` | a missing external asset is relinked | `project_id`, `media_id`, `content_hash`, `result` | media references are explicit and recoverable |
| `creator.edit.applied` | an undoable editor operation commits | `project_kind`, `project_id`, `operation`, `transaction_id`, `undoable` | the intended selection received the edit |
| `creator.automation.applied` | an approved Luau editor-automation transaction commits | `project_id`, `script_id`, `source_hash`, `operation_count`, `transaction_id`, `timebase` | repeated edits are bounded, attributable, and undoable |
| `creator.live_change.applied` | project/script/game-code change becomes active without process restart | `pid`, `change_kind`, `from_hash`, `to_hash`, `game_generation`, `active_latency_ms` | a same-process live edit reached the running feature |
| `creator.export.validated` | an exported media file passes container, stream, metadata, and full-decode checks | `project_kind`, `path`, `sha256`, `container`, `codec`, `duration_ms`, `video_frames`, `audio_samples`, `validation` | the file is usable, not merely written |
| `creator.performance.window` | one-second performance aggregation is recorded | `pid`, `run_id`, `workspace`, `frames`, `frame_p50_ms`, `frame_p95_ms`, `frame_p99_ms`, `frame_p9999_ms`, `frame_max_ms`, `frames_over_4_167_ms`, `server_ticks`, `ticks_over_16_667_ms`, `background_jobs` | editor use is measured against game budgets |
| `creator.sandwich.loop.window` | the sample world reports its 1 Hz loop summary | `world_id`, `script_hash`, `orders_total`, `orders_served`, `orders_rejected`, `gold_awarded`, `stuck_actors`, `duplicate_rewards` | the authored game loop continues and its rewards reconcile |

### Bad events

| Event | When | Required fields | Means |
|---|---|---|---|
| `creator.project.load.failed` / `.save.rejected` | invalid, corrupt, or unwritable project | `project_kind`, `project_id`, `revision`, `reason` | old valid data must remain available |
| `creator.media.missing` | a referenced asset cannot be resolved | `project_id`, `media_id`, `path_hint`, `reason` | preview/export must identify the missing source |
| `creator.edit.rejected` | invalid selection or operation | `project_kind`, `project_id`, `operation`, `reason` | no neighboring control or wrong clip may be changed |
| `creator.automation.failed` / `.rolled_back` | editor script fails, exceeds a cap, or produces an invalid edit | `project_id`, `script_id`, `source_hash`, `phase`, `reason`, `rollback_result` | the project remains at its last valid revision |
| `creator.live_change.rejected` | validation or activation fails | `pid`, `change_kind`, `source_hash`, `reason`, `active_generation` | the prior working generation remains active in the same PID |
| `creator.export.failed` / `.invalid` | export or full-decode validation fails | `project_kind`, `job_id`, `reason`, `partial_path` | no invalid/partial file is reported as complete |
| `creator.performance.budget_exceeded` | the measured editor workload exceeds the frame or tick budget | `run_id`, `workspace`, `frames_over_4_167_ms`, `ticks_over_16_667_ms`, `max_frame_ms`, `max_tick_ms`, `largest_scopes` | the 240 FPS/60 Hz target failed for the stated workload |
| `creator.sandwich.loop.invariant_failed` | an order, item, or reward is lost or duplicated | `world_id`, `order_id`, `reason`, `profile_revision` | the demo loop is not correct or repeatable |

### Accuracy indicators

- The editor workspace and game share the same `mimita.exe` PID. A hot edit
  keeps that PID and active session; project/script edits take effect at a safe
  owner boundary and preserve the last valid revision on rejection.
- The video acceptance export is 60 seconds within one output frame and uses
  at least three distinct replay IDs. Every output frame decodes; text, image,
  camera, transition, and audio tracks are present in the output.
- Playback-speed and pitch controls are independently measurable against a
  known source signal. A pitch-only change preserves duration within one audio
  sample per edit boundary; a speed-only change preserves pitch within 0.1
  semitone where the selected processing mode promises pitch preservation.
- The audio editor accepts BPM values at both inclusive endpoints, 1 and 9999.
  Tempo and beat positions survive save/reopen exactly; rendered event timing
  differs from the rational project time by at most one output sample.
- WAV and MP3 exports both fully decode. MP3 bitrate is 128 kbps CBR within
  1%; the MP3 is derived from the same arrangement revision as the WAV.
- At least ten stable voice-preset IDs are available. The creator confirms
  that each is audibly distinct; generated lines retain speaker, preset,
  timing, and text identity through actor playback, replay, and video export.
- The sandwich-shop world completes at least 100 consecutive orders and a
  30-minute run continues until the human stops it, with zero duplicate or
  missing rewards and zero stuck customers at the register.
- In the defined integrated workload, every client frame is at or below
  4.167 ms and at least 99.99% of authoritative server ticks are at or below
  16.667 ms. Report all exceedances, hardware, frame/tick counts, percentiles,
  and the exact pinned run; average FPS alone never passes.

## Current state and facts

- `ReplayEditor` in `src/replay/replay-editor.h/.cpp` loads one replay edit
  session and already owns camera/time keyframes, music, extra audio tracks,
  persistence, and undo/autosave behavior. Its current data model is not a
  multireplay composition timeline.
- `src/replay/replay-export.cpp` and its FFmpeg/Media Foundation helpers export
  replay media. This does not prove a project can compose several replay
  sources, text/image layers, transitions, and independent audio processing.
- `MusicManager` in `src/audio/music-manager.cpp` handles playback playlists;
  `decodeAudioToPCM` in `src/audio/audio.cpp` provides PCM decoding. Neither is
  a multitrack DAW or a song renderer.
- `WorldProjectStore` in `src/worldproject/world-project-store.cpp` owns world
  project versions, drafts, forks, import, and export. Luau 0.748 is linked
  into replaceable game generation 1030 and a bounded terminal harness ran in
  pinned run `20261204_174051`. No code-editor workspace, project-backed script
  store, game API, or world-script lifecycle is implemented; sandbox review
  remains outstanding.
- `src/gui/hud/chat-bubble.cpp` renders `ActorChatState`; the actor-chat spec
  records that this state currently belongs to player actors. There is no
  verified runtime path for NPC-authored generated speech.
- The hot-reload source manifest maps ordinary replay, audio, and map-editor
  implementations to the replaceable game layer; the module loader, window,
  renderer/device, and audio device remain resident. Source ownership is not
  same-PID runtime proof.
- Gameplay simulation is fixed at 60 Hz. The client target is every rendered
  frame at or below 4.167 ms; the server tick target is at least 99.99% of ticks
  at or below 16.667 ms under a stated workload.

## Existing owners / reuse map

| Concern | Existing owner |
|---|---|
| Replay edit state and camera/time/audio tracks | `ReplayEditor::load`, `addCameraKeyframe`, `addTimeKeyframe`, `setAudioTrack`, `saveEdit`, and `undoLastAutosave` in `src/replay/replay-editor.cpp` |
| Replay export | `src/replay/replay-export.cpp`, `src/replay/replay-export-ffmpeg.cpp`, `src/replay/replay-export-mf.cpp` |
| Audio playback and decode | `MusicManager` in `src/audio/music-manager.cpp`; `decodeAudioToPCM` and the stable mixer in `src/audio/audio.cpp` |
| World project persistence/fork | `WorldProjectStore::createFromMap`, `saveVersion`, `fork`, `importPackage`, `exportPackage`, `writeDraft`, `promoteDraft` in `src/worldproject/world-project-store.cpp` |
| Map editing | `MapEditor` in `src/mapeditor/map-editor.cpp`; reuse its active-world mutation/save path |
| Luau sandbox and game API | `LuauRuntime::execute` in `src/luau/luau-runtime.cpp` runs the P0 harness; no MiMITA game API or capability registry is implemented; future world/editor API work follows `docs/specs/mods/luau-scripting.md` |
| In-app code editor and script tree | none; this spec's companion `code-editor.md` owns the authoring UI |
| Actor chat bubbles | `addChatMessage`, `updateChatBubbles`, and `renderChatBubbles` in `src/gui/hud/chat-bubble.cpp`; actor chat replication is defined by `docs/specs/npc-behavior/actor-chat-and-emotion.md` |
| RPG profile/reward authority | `RpgProfileStore` in `src/rpg/rpg-profile-store.cpp` and `rpg.profile.*` events in `docs/specs/data-saving/rpg-world-profile-sync.md` |
| NPC goal and navigation | shared NPC goal/navigation owners in `src/npc/npc-goal.h`, `src/npc/npc-navigator.cpp`, and `src/npc/npc-nav-request.cpp`; the Studio must not add a second pathfinder |
| Game-code reload | resident `HotReloadSystem` plus the game-generation loader; see `docs/specs/hotreload/hotreload.md` and `docs/specs/hotreload/hotness-matrix.md` |
| Frame/tick budgets | `docs/specs/performance/performance.md` and its per-frame/per-tick measurement owners |

## Terms

- **Workspace:** an editor surface opened inside the game process.
- **Project provider:** an existing owner for a project kind; the Studio lists
  and opens its projects without replacing its persistence format.
- **Game-generation edit:** an ordinary game-code change compiled and activated
  into the already-running process through the hot-reload path.
- **Project revision:** a validated data/script/media revision owned by the
  relevant world, video, or audio project format.
- **Editor automation:** an explicitly invoked, sandboxed Luau transaction that
  applies repeatable operations to the currently selected project.

## Design

### One in-game application

- Open workspaces from MiMITA's existing UI and keep them in the same
  `mimita.exe` process and main window/context.
- Keep the familiar gameplay, map editor, and animation editor available while
  adding video, audio, and code/place workspaces. Opening an editor must not
  create another user-facing program or require an account.
- Use one project browser/navigation surface, but dispatch world, video, and
  audio project operations to their authoritative owners. Do not create a
  second world store, replay store, or audio playlist owner.
- Preserve existing project IDs, replay files, and media. Save edit instructions
  non-destructively; an export never overwrites its source project or replay.
- Report missing media and allow explicit relinking. Display the resolved path,
  identity/hash, and project revision before export.

### Video, audio, and code workspaces

The video workspace composes replay ranges, camera paths, text and image
overlays, imported audio, independent speed/pitch controls, and transitions.
The detailed timeline, preview, and export contract lives in
[`video-editor.md`](video-editor.md).

The audio workspace imports audio, edits multiple tracks on a beat/sample
timeline, uses sine/square generators and bundled licensed samples/instruments,
and exports WAV and 128 kbps MP3. It exposes an inclusive 1–9999 BPM range and
the detailed workflow in [`mimita-daw.md`](mimita-daw.md).

The code/place workspace edits Luau scripts stored with a world project, shows
the project's hierarchy and API help, validates a capability manifest, and
reloads scripts at the owner boundary. A separate editor-automation context
uses the same interpreter with a smaller capability manifest to repeat video
and audio project operations and align edits to the audio clock. The detailed
authoring UI is owned by [`code-editor.md`](code-editor.md); script authority,
budgets, and failures remain owned by
[`../mods/luau-scripting.md`](../mods/luau-scripting.md).

Generated text-to-speech lines are editable project assets and actor dialogue.
They use the shared audio, chat, replay, and video paths. The voice-generation
owner defines the ten or more presets and provider/license behavior in
[`../live-voice-generation/live-voice-generation.md`](../live-voice-generation/live-voice-generation.md).

### Project and media handoff

- Project IDs, revisions, hashes, and type remain owned by their provider.
- Cross-workspace media handoff passes a stable project/media ID and revision,
  not a raw owning pointer or an unvalidated C++ object.
- A project opened in more than one workspace has one authoritative revision;
  simultaneous writes from two editors are serialized or rejected with a clear
  revision conflict. The last valid revision remains readable.
- Sample packs, presets, voices, and included effects carry provenance/license
  metadata. External dependencies or costs are disclosed before use.
- Import/export/codec helpers may run as bounded background jobs, but MiMITA
  remains the only user-facing application. Jobs report progress and never
  block input, gameplay simulation, or project saving.

### Live editing and recovery

- Workspace UI, replay composition, DAW behavior, project adapters, actor
  speech policy, and editor-specific code belong in the replaceable game layer
  where current ownership permits.
- The resident EXE keeps the stable window/device/mixer and module loader.
  Feature behavior communicates through existing POD/capability boundaries;
  do not move editor state across a DLL boundary through owning C++ objects.
- A game-generation update activates in the same PID and preserves the active
  world, editor selection, timeline playhead, audio device, project revisions,
  and save state. Schema/state migration and rollback follow the hot-reload
  contract.
- A Luau script edit validates first and applies at the next eligible script
  boundary. An editor-automation script builds a proposed transaction, previews
  affected operations, and commits them as one undoable project revision.
- A failed script, project load, asset decode, compile, or activation leaves the
  previous valid state usable and reports a bounded reason. The creator can
  correct the script/project/source and retry without restarting `mimita.exe`.
- Shared/downloaded world scripts remain subject to the approval and capability
  rules in the Luau and distribution specs. The local creator's own project is
  editable without network access.

## Ordering / authority / ownership

1. The project provider validates identity, revision, and content before an
   editor opens or writes.
2. The active editor owns selection and the current undo transaction; pointer,
   keyboard, and controller actions target the visibly selected object.
3. Video/audio project edits are deterministic project operations. Export jobs
   read one pinned revision and cannot silently include later unsaved edits.
4. Server gameplay, inventory, rewards, NPC movement, collision, and replication
   remain owned by existing authoritative systems. Luau queues bounded calls to
   those owners; it never mutates their containers or sends raw packets.
5. Gameplay collision, damage, and physics remain fixed at 60 Hz. Video frame
   rate, audio sample rate, DAW BPM, and editor preview rate are separate clocks.
6. Hot-reload activation owns game-code revisions; project/script loaders own
   data revisions. Neither may claim a successful edit until the owner event
   reports the active revision/hash.

## Failure modes

- Missing, corrupt, or unsupported source media: preserve project data, mark the
  exact reference unresolved, offer relink, and refuse to claim a valid export.
- Invalid project revision: keep the last valid revision and report the field,
  schema, and project ID.
- Invalid or hostile Luau: reject network/filesystem/OS/secrets/authority,
  enforce instruction/time/memory caps, and keep the world/project running.
- Failed editor automation: roll back the entire proposed transaction; never
  leave a partial multi-clip or multi-track edit.
- Failed game-generation activation: keep the prior generation in the same PID
  and preserve the edit session; do not silently fall back to resident behavior.
- Failed export: retain source data and any partial file under a clearly marked
  temporary name; report the encoder/decoder/validation failure.
- Performance overrun: record the owning stage and workload; do not conceal it
  behind average FPS, reduced visual quality, or paused simulation.

## Performance budgets and evidence

Measure game-only baseline and integrated-workspace workloads on the same
hardware, build/generation, map, workload, and run duration. Exercise gameplay
with the workspace open, replay/video preview, DAW audio playback, editor
automation, and background export as separate named scopes and together.

- Meet the existing client gate: every rendered frame in the controlled window
  is at or below 4.167 ms. Report `p50`, `p95`, `p99`, `p99.99`, max, jitter,
  and every over-budget frame.
- Meet the existing server gate: at least 99.99% of fixed ticks are at or below
  16.667 ms, with zero hard snapshot timeouts and zero stalls above 100 ms.
- Report client UI layout/text/font/draw/panel/HUD/overlay scopes, script phase
  cost, export CPU/GPU use, audio underruns, memory, and storage throughput.
- Exports are background work; they may reduce throughput but may not block
  gameplay input, editor interaction, save/reload, or fixed simulation.
- Keep quality settings fixed during comparison. State hardware, display
  refresh, frame/tick counts, source revision, EXE SHA, generation, run ID, and
  exact client/server journal paths.

## Acceptance

1. Open and use the game, map editor, animation editor, video editor, DAW, and
   code/place editor inside one `mimita.exe` process. Save and reopen one project
   of each type with the same IDs, revisions, and visible edits.
2. Export a playable 60-second video composed of at least three different game
   replays with camera keyframes, on-screen text and images, imported audio with
   independent speed/pitch controls, fade-to-black, crossfade/mixing, and white
   flash transitions. Verify the complete output decode and playback.
3. Import user audio, compose a listenable song at 1 BPM and 9999 BPM, use
   sine/square generators and included instrument/drum samples, export a valid
   WAV, then export that same revision to a valid 128 kbps MP3 and listen to
   both.
4. Create, edit, and preview ten or more distinct actor voice presets. Use any
   preset to make an NPC/actor speak authored text with optional above-head
   dialogue/subtitles; preserve timing and identity in replay and video export.
5. In the Luau code editor create a new world and author behavior using only
   documented safe APIs backed by existing game owners. Prove denied/hostile
   scripts cannot access files, network, OS, secrets, or server authority.
6. Author and play the sandwich-shop world: NPCs navigate to the register, offer
   one of three orders, the player combines ingredients in the back room and
   serves a sandwich, the customer reacts with above-head dialogue, and the
   player earns server-owned money. Continue through at least 100 orders and a
   30-minute soak until the creator stops it; no reward duplication/loss or
   stuck customer is allowed.
7. Correct a project/script/game-code problem in each editor surface and
   observe the fix in the same PID and session without restarting `mimita.exe`.
   Reject a deliberately broken change and verify the last good state remains
   active.
8. Meet the stated 240 FPS client and 60 Hz server budgets under the recorded
   integrated workload. Human visual, listening, and interaction acceptance is
   recorded separately from build and journal evidence.

## History: attempts and related regressions

- `video-editor.md` now defines the requested multi-replay, overlay, transition,
  and full-decode acceptance; no implementation or export evidence exists.
- `mimita-daw.md` now defines the in-app DAW and requested file/tempo evidence;
  no DAW implementation or listened-to export evidence exists.
- `code-editor.md` now defines world/script authoring, Luau automation, and the
  sandwich-shop acceptance loop. Only a bounded terminal Luau harness exists;
  there is no editor UI, project script persistence, world API, or sample game.
- `luau-scripting.md` defines game and editor contexts, safe API binding, and
  good/bad events. The pinned 0.748 build and P0 success/error/interruption
  events are recorded; immutable-global isolation, memory exhaustion,
  capability review, game API, and live reload remain unproven.
- `live-voice-generation.md` defines ten editable fictional-style presets and
  actor playback acceptance; no TTS runtime, voices, or human listening proof
  exists.
- `hotness-matrix.md` now records each Creator Studio runtime feature's
  required same-PID game-generation path; those rows have no live-edit proof yet.
- The RPG vertical, actor-chat, world-project, and profile specs contain reusable
  ownership contracts; current runtime behavior must be freshly verified before
  treating them as complete.

## Open decisions

1. Complete the remaining Luau sandbox review and isolation/memory tests before
   enabling any project or gameplay API. Generation 1030 proves build and basic
   bounded execution only.
2. Select a local-first TTS engine and ten distributable voices after licensing,
   offline availability, voice quality, package size, and pronunciation review.
3. Define exact user-data roots and whether each imported asset is copied into a
   project or referenced externally; preserve the existing relink workflow.
4. Confirm export-container/codec defaults and bundled encoder/decoder
   provenance while retaining the requested WAV/MP3 and video acceptance.
5. Confirm the editor-automation API and atomic undo model against the Luau,
   video-timeline, and DAW owners.
6. Record representative hardware, project sizes, and simultaneous workload for
   the integrated 240 FPS/60 Hz acceptance run.

## Review checklist

- [ ] Review `video-editor.md`, `mimita-daw.md`, `code-editor.md`,
      `../mods/luau-scripting.md`, and `../live-voice-generation/live-voice-generation.md`.
- [ ] Review replay, world-project, GUI v2, audio/music, hot-audio, hot-reload,
      hotness matrix, performance, RPG profile, shop/dialogue, actor-chat, and
      NPC movement/navigation contracts.
- [ ] Confirm project/provider ownership and stable IDs before adding storage.
- [ ] Confirm all new event names in `docs/architecture/naming/canonical-names.md`
      and the common event envelope.
- [ ] Confirm every editor behavior has a bounded good event, bad event, and
      numeric indicator.
- [ ] Confirm replay, audio, script, and editor-source edits keep the same
      process/session and use the last-valid rollback path.
- [ ] Confirm the sample world reuses NPC navigation, interaction, profile,
      dialogue, inventory, and chat owners rather than local substitutes.

## Migration phases

1. **Contract and owner review:** reconcile current implementation facts and
   resolve open decisions before each new cross-owner behavior. The P0 Luau
   harness is implemented; project APIs and editor UI still require reviewed
   contracts before implementation.
2. **Integrated project/workspace shell:** in-app navigation, project browser,
   save/reopen, media relink, event identity, and same-PID workspace proof.
3. **Video composition:** multi-replay timeline, keyframes, text/image layers,
   audio transforms, transitions, full-decode export proof.
4. **DAW and audio assets:** imported audio, beat/sample timeline, instruments,
   WAV/MP3 export, and listening proof.
5. **Actor voice generation:** ten licensed presets, actor playback, captions,
   replay/video identity and timing.
6. **Luau code/place editor and automation:** world script hierarchy, safe game
   API, editor automation transaction, reload/failure proof.
7. **Sandwich-shop authored world:** end-to-end composition using existing
   movement, interaction, profile, inventory, and dialogue owners.
8. **Integrated hot-reload and performance acceptance:** correct feature code
   live in the same PID, exercise rollback, and meet measured 240 FPS/60 Hz
   budgets in the named workload.

## Decision log

### 2026-12-15 — Start Creator Studio with the video workflow

Decision: make the dashboard-to-video workflow the first playable creator
milestone. Preserve the complete 2D, 3D, audio, video, and code workspace goals.

Rationale: a replay-to-music edit gives the creator a useful result and a way
to evaluate the flow while exercising shared project navigation and persistence.

Evidence/context: user context `ctx-fa261d0ec43f`.

Agreed by: user for video-first direction. Detailed interaction defaults are
proposed in the video editor contract for review.

### 2026-12-04 — One in-app creator suite with concrete media and world proof

Decision: pursue video editing, a multitrack DAW, actor text-to-speech, Luau
world/code editing, editor automation, and the sandwich-shop world as required
MiMITA capabilities in the same `mimita.exe`; retain the existing 240 FPS client
and fixed 60 Hz simulation goals; require same-process live correction and
evidence for each editor.

Rationale: the creator requested one place to play, author, edit, and fix these
features live, and supplied concrete video, audio, voice, script, and game-loop
acceptance scenarios. Reuse current replay, map, audio, project, NPC, profile,
and UI owners wherever they can meet that behavior.

Evidence/context: user context `ctx-5762bdd1075c`; tracker `issue-5534074d9309`.
Agreed by: user, Codex.

### 2026-12-04 — Use a dedicated working branch

Decision: create and continue work on `codex/creative-studio`, based on the
previously checked-out commit, while preserving the existing dirty worktree
contents and other task's running game processes.

Rationale: the user explicitly requested that this goal be separate from the
recently used branch. No existing source edits or live processes are adopted or
removed by the branch change.

Evidence/context: user context `ctx-5762bdd1075c`; tracker
`issue-5534074d9309`.
Agreed by: user, Codex.

### 2026-12-04 — Luau P0 harness is implemented, not the code editor

Decision: record the pinned compiler/VM build and bounded terminal execution
as the first implementation milestone while retaining the complete Creator
Studio acceptance. The next code/place work still requires the JSON-driven
editor surface, project-backed scripts, reviewed capabilities, and same-PID
revision reload.

Evidence/context: generation 1030; build
`game-dll-20261204T173050798662Z-31ca4c`; run `20261204_174051`; issue
`issue-5534074d9309`.

### 2026-12-22 — Creative engine direction

Prioritize the development workflow first, then the tools that let creators
make games. Strengthen Luau so creators can author complete games and their
interfaces. Explore 3D modeling and 2D animation practice as possible creative
skills without committing to an order. Try making a video edit and record the
friction encountered.

This direction comes from user context `ctx-4c4a533777b8`. It does not establish
new feature acceptance or reorder individual implementation issues.

## Related specifications

- [Video editor](video-editor.md)
- [MiMITA DAW](mimita-daw.md)
- [Code editor](code-editor.md)
- [Luau world scripting](../mods/luau-scripting.md)
- [Live voice generation](../live-voice-generation/live-voice-generation.md)
- [World projects](../world-projects/world-projects.md)
- [Replay](../replay/replay.md)
- [Hot reload](../hotreload/hotreload.md)
- [Performance](../performance/performance.md)


### 2026-12-27 — Independent creator-platform direction

Decision: Continue toward Luau-authored game modes such as Zombie, Tower and
TDM, alongside the integrated map, audio and video workspaces. Keep Steam
as a later distribution option. Explore local clipping and optional publishing,
and opt-in Discord notices for MiMITA uploads and streams. Reuse the focused
editor, distribution and website notification owners. The exact rollout,
automatic upload permissions and notification scopes remain open for review.
Local creation and export must remain usable without a central service.

Context: ctx-79c5aab7e59b, issue-35736d408bd4.
