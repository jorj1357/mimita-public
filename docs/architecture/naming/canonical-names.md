# Canonical names

**Status:** ACTIVE — set 2026-12-04. This document is the single vocabulary for
names that agents, contributors, and the human use in code, config, packets,
events, logs, docs, and chat. When a name here conflicts with an older doc or
chat message, this document wins until it is deliberately amended.

**Purpose:** stop the same concept having several names ("disaster primitives"
vs "disaster ingredients", `jason` vs `jason_fog`, "catalog" vs "pack") and make
reports searchable by one exact id.

**Does not:** rename ids that already ship in config or on the wire without a
migration. It does not own behavior; each feature spec still owns behavior.

## Rules

### Identifiers

- Stable ids are lowercase `snake_case`: `survive_disasters`, `avalanche`,
  `jason_fog`, `spawn_physics_body`, `contact_damage`.
- Stable ids never contain a version, date, display phrase, or agent name.
- Display names are human Title Case and are separate from the id:
  `survive_disasters` → "Survive the Disasters"; `jason_fog` → "Jason + Fog".
- Do not translate an id in prose. Write `avalanche`, not "the avalanche
  disaster" when the id matters.

### Events

- Event names are dot-separated lowercase: `<domain>.<subject>.<verb>`.
- `survive.*` belongs to the core mode loop (intermission, selection, begin,
  round end, result, points, counter, reset).
- `disaster.*` belongs to the primitive runtime (spawn, contact, environment,
  fuse, beam, decal, cleanup, budget, overrun, orphan).
- One event means one thing. Do not emit `survive.disaster.begin` and
  `disaster.begin` for the same transition.

| Event | Meaning |
|---|---|
| `vehicle.physics.backend.selected` | One authoritative Rocket League backend was selected for a simulation island; records backend, RocketSim/Bullet revision and cache identity, arena mesh hash, 120 Hz tick rate, and owner entity IDs. |
| `vehicle.physics.backend.sampled` | Bounded one-second backend health sample; records selected backend, authoritative tick range, car/ball IDs, step count, state hash, and duplicate-owner count. |
| `vehicle.physics.backend.ownership_conflict` | A tick attempted to let more than one physics backend mutate the same authoritative car or ball; records entity, tick, and both owners. |
| `vehicle.physics.backend.fallback` | The selected backend could not continue and fallback was attempted; records reason, prior/next backend, entity IDs, and whether a state transfer completed. |
| `vehicle.physics.experiment.config` | The active vehicle profile's three native physics experiment selectors and its immutable content revision, emitted once per profile revision per vehicle; identifies a trial configuration. |
| `vehicle.physics.suspension` | One per-wheel suspension solve sample: denominator, `clipInv`, normal speed, the selected relative velocity, threshold branch, compression, damping branch/rate, spring, damping and total caps, final impulse and load. |
| `vehicle.physics.friction.curve` | One per-wheel friction-curve sample: which point supplied the curve velocity (contact or wheel hardpoint), that point's velocity, side/along speeds, the `0.05 m/s` threshold, curve input/output, handbrake and the resulting lateral/longitudinal factors. |
| `vehicle.physics.friction.mass` | One per-wheel bilateral effective-mass sample: contact and projected lever arms, selected lever, axle, inverse-mass and angular Jacobian terms, effective mass, side speed, lateral factor, impulse, application point and the resulting delta-v/delta-omega. |
| `vehicle.physics.experiment.tick` | One per-vehicle per-tick guard sample for a physics experiment trial: wheel mask, pre/post linear and angular velocity and the three selector values, so an unintended effect outside a treatment's named operation is visible. |
| `vehicle.wall.hold` | The bounded wall hold is pressing the car into a wall surface it already touched (R-RL-WALL-HOLD-01); records the held normal, current wheel contacts, accel, ticks since the last real wall touch, speed, throttle and boost. |
| `vehicle.fuzz.gate` | One-time per-process record of whether the seeded vehicle fuzz probe is enabled and whether its controlled initial state/profile is available. |
| `dashboard.cpu_cap.applied` | Windows Job Object hard cap was installed for the dashboard process; includes PID, whole-host percent, and job scope. |
| `dashboard.cpu_cap.failed` | The dashboard could not apply its process-wide CPU cap and exits before opening Tk; includes failure stage and reason. |
| `dashboard.work.refresh_coalesced` | A newer status refresh intent replaced an older pending status refresh; includes replaced count. |
| `dashboard.events.dropped_oldest` | The bounded dashboard diagnostic queue discarded oldest diagnostic records; includes dropped count and queue capacity. |
| `dashboard.session.started` | The dashboard opened a session-scoped event journal; includes dashboard session ID, PID, journal path, and selected `font_family`. |
| `dashboard.control.requested` | A dashboard user action entered the local control FIFO; includes action ID, action, and checkout ID. |
| `dashboard.control.sent` | The dashboard began an authenticated daemon call; includes action ID and daemon PID. |
| `dashboard.control.acknowledged` | The daemon call returned; includes action ID, accepted state, request ID when available, elapsed milliseconds, and response message. |
| `dashboard.control.completed` | An admitted dashboard launch reached authoritative success; includes action ID, request ID, run/launch identity, and evidence path when available. |
| `dashboard.control.failed` | A dashboard RPC failed or an admitted launch reached terminal failure; includes action ID, first failed layer, reason, daemon PID, and evidence path when available. |
| `dashboard.events.persist_failed` | The dashboard could not append a diagnostic event to its own journal; includes session ID, path, and write error. |
| `dev-loop.launch.stage` | One dev-loop launch pipeline stage; includes stage/result, request/run IDs, selected artifact/build identity, timing, and reason. `stable_launch_stage` also records `staging_strategy`, copied file names/bytes when applicable, and verified `sha256`. |
| `community.preset.selected` | The community menu resolved a selected server preset; includes preset id, category, map, mode, and weapon-set policy. |
| `community.preset.launch_requested` | The user invoked launch for the resolved community server preset; includes preset id, category, map, mode, and weapon-set policy. |
| `community.preset.invalid` | A community server preset could not be resolved or validated; includes preset id and rejection reason. |
| `community.preset.launch_rejected` | The shared server launch path rejected a resolved community preset; includes preset id and rejection reason. |

### Launch failure codes

| Code | Meaning |
|---|---|
| `stable_launch_path_failed` | The selected immutable artifact could not be staged or activated at the firewall-stable launch path. |

### C++ and files

- Source files are lowercase `kebab-case`: `disaster-primitives.cpp`,
  `disaster-package.cpp`, `disaster-environment.cpp`.
- Types are `PascalCase`; functions and variables are `camelCase`; compile-time
  constants are `kPascalCase` or `UPPER_SNAKE` for wire/macro values.
- Packet enums are `PACKET_<DOMAIN>_<THING>`; packet structs end in `Packet`
  (`PACKET_DISASTER_WORLD_EFFECT`, `DisasterWorldEffectPacket`).
- A file name and its primary type should share the concept, not the mode name.

### Agents and lanes

- Agent and lane ids are lowercase hyphenated and stable: `survive-core`,
  `survive-disaster-primitives`.
- Handoffs, activity, leases, issues, and commit messages use that exact lane
  id. Do not invent `survive-hazards`, `disaster-guy`, etc.
- A lane owns a concept, not a file name: `survive-core` owns the loop;
  `survive-disaster-primitives` owns the primitives and content.

### Launch modes and profiles

- Dev profiles are `<lane>-<purpose>`: `survive-core` (core proof),
  `survive-proof` (manual/alternate proof profile).
- Launch modes keep the display "Survive the Disasters - core loop" for mode 78.
- The mode id is always `survive_disasters`; the gamemode id is the same.

## Canonical names for the Survive slice

| Concept | Canonical id / name | Notes |
|---|---|---|
| Mode | `survive_disasters` / "Survive the Disasters" | never `survive`, `survivors`, `disaster mode` |
| Core lane | `survive-core` | loop, roster, selection, results, points, counter, arena |
| Primitives lane | `survive-disaster-primitives` | runtime, packages, Avalanche, Jason, fog |
| Disaster catalog | `survive` | `config/disasters/survive/` |
| One disaster package | `config/disasters/survive/<id>/config.json` | folder is canonical; `<id>.json` is the JSON-only form |
| Disaster | `avalanche` / "Avalanche" | never `snowball`, `snow` |
| Disaster | `jason_fog` / "Jason + Fog" | never `jason`, `fog`, `jason_and_fog` |
| Primitive | `spawn_physics_body` | one body/mass/shape contract |
| Primitive | `spawn_npc` | includes Jason; no `spawn_jason` |
| Primitive | `contact_damage` | shared visible touch event |
| Primitive | `fog` | environment override |
| Primitive | `cleanup` | despawn/reset policy |
| Primitive (deferred) | `timed_fuse`, `area_damage`, `beam`, `decal`, `shockwave`, `sound`, `spawn_model`, `projectile_volley`, `infection`, `moving_wall`, `safe_zone` | use these spellings when added |
| Core event | `survive.disaster.begin` | not `survive.round.begin` |
| Core event | `survive.disaster.selected` | includes number/seed/reason |
| Core event | `survive.round.end` | not `survive.disaster.end` |
| Primitive event | `disaster.primitive.spawn` | body or NPC |
| Primitive event | `disaster.contact.begin` / `.damage` / `.end` | one episode |
| Primitive event | `disaster.environment.apply` | fog/sky/music |
| Primitive event | `disaster.cleanup.done` | removed/orphans/ms |
| Bad event | `disaster.primitive.orphan` | runtime object survived cleanup |
| Bad event | `disaster.contact.duplicate` | same episode re-applied |
| Bad event | `disaster.budget.exceeded` | package over cap |
| Bad event | `disaster.tick_overrun` | primitive phase over budget |
| Packet | `PACKET_DISASTER_WORLD_EFFECT` / `DisasterWorldEffectPacket` | visible contact effect |
| Packet | `PACKET_DISASTER_ENVIRONMENT` / `DisasterEnvironmentPacket` | fog override |
| Source | `src/gamemode/disaster-primitives.*` | runtime |
| Source | `src/gamemode/disaster-package.*` | catalog loader/validator |
| Source | `src/gamemode/disaster-environment.*` | client render override |
| Launch mode | `78` / "Survive the Disasters - core loop" | dev only |
| Profile | `survive-core` | core proof |
| Profile | `survive-proof` | alternate proof |

## Canonical names for MiMITA Creator Studio

| Concept | Canonical id / event domain | Notes |
|---|---|---|
| Integrated creator workspace | `creator` | `creator.workspace.*`, `creator.project.*`, `creator.media.*`, `creator.edit.*`, `creator.automation.*`, `creator.live_change.*`, `creator.export.*`, `creator.performance.*`, `creator.sandwich.loop.*`; exact events and fields are owned by `docs/specs/creator-tools/creator-studio.md` |
| Model/mesh/rig authoring | `model` | `model.editor.selection.changed`, `model.editor.hierarchy.changed`, `model.mesh.operation.*`, `model.rig.*`, `texture.*`; exact behavior and fields are owned by `docs/specs/creators/model-and-texture-editor.md` |
| Animation authoring | `anim` | `anim.editor.*`; exact behavior and fields are owned by `docs/specs/animations/animation-editor.md` |
| Animation proof board | `anim.proof` | `anim.proof.goal.viewed`, `.navigation`, `.confirmed`, `.cleared`, and `anim.proof.progress.write_failed`; logged by the Animation Proof Lab Luau script |
| Material and surface authoring | `material`, `surface` | `material.*`, `surface.*`; exact behavior and fields are owned by `docs/specs/creators/materials-and-surface-sounds.md` |
| Video timeline/export | `video_editor` | `video_editor.project.*`, `video_editor.project.job.*`, `video_editor.clip.*`, `video_editor.camera.*`, `video_editor.audio.*`, `video_editor.transition.*`, `video_editor.media.*`, `video_editor.export.*`, `video_editor.performance.*`; see `docs/specs/creator-tools/video-editor.md` |
| In-game video project command | `video_project` | `video_project create`, `video_project add-replays`, and `video_project open`; operates on non-destructive multi-replay video project revisions |
| Music editor/DAW | `audio_editor` | `audio_editor.project.*`, `audio_editor.media.*`, `audio_editor.transport.*`, `audio_editor.export.*`, `audio_editor.tempo.*`, `audio_editor.voice.*`; see `docs/specs/creator-tools/mimita-daw.md` |
| Generated actor voice | `voice` | `voice.preset.*`, `voice.line.*`, `voice.generation.*`, `voice.provider.*`, `voice.audio.*`; see `docs/specs/live-voice-generation/live-voice-generation.md` |
| Starter text-to-speech presets | `voice_neutral`, `voice_bright`, `voice_deep`, `voice_boy`, `voice_girl`, `voice_feminine`, `voice_masculine`, `voice_whisper`, `voice_shout`, `voice_creepy`, `voice_warm` | fictional editable styles, each with its own preset ID/revision; see `docs/specs/live-voice-generation/live-voice-generation.md` |
| In-game code/place editor | `code_editor` | `code_editor.workspace.*`, `code_editor.external_change.*`, `code_editor.external_file.*`, `code_editor.script.*`, `code_editor.world.*`, `code_editor.automation.*`, `code_editor.live_reload.*`, `code_editor.project.*`, `code_editor.api.*`, `code_editor.authority.*`, `code_editor.scratchpad.*`, `code_editor.view.*`, `code_editor.collaboration.hash_mismatch`; see `docs/specs/creator-tools/code-editor.md` |
| In-game Map Editor | `map-editor` | `map-editor.transform.*`, `map-editor.scene.*`, `map-editor.goal_volume.applied`, `map-editor.project.*`; see `docs/specs/entity-editor/entity-editor.md` |
| Shared GUI scrolling | `ui.scroll.*` | Hover routing, wheel, navigation and scrollbar evidence; see `docs/specs/gui/guiv2.md` |
| Shared GUI renderer batch evidence | `ui.render.batch_flush`, `ui.render.batch_flush_failed` | bounded renderer submission diagnostics; see `docs/specs/gui/guiv2.md` |
| Luau world and editor scripts | `luau` | `luau.runtime.compile.*`, `luau.runtime.execution.*`, `luau.runtime.state.*`, `luau.script.*`, `luau.disaster.*`, `luau.trigger.*`, `luau.api.*`, `luau.tick.*`, `luau.memory.*`, `luau.world.*`, `luau.round.*`, `luau.authority.*`, `luau.client.*`, `luau.editor.*`; see `docs/specs/mods/luau-scripting.md` |
| Sandwich-world Luau capability surface | `npc.request_goal`, `inventory.combine`, `profile.grant_currency`, `actor.say` | bounded, owner-backed API entries for the sample creator world; see `docs/specs/mods/luau-scripting.md` |
| Physical part impact contacts | `impact` | `impact.body_contact.applied` (moving server-simulated part against an actor or another part); fields `part_id`, `network_id`, `actor_id`/`other_part_id`, `speed`, `mass`, `damage`, `health_after`, `cut_created`, `fractured`; see `docs/specs/mods/luau-scripting.md` and `src/network/server-body-contact.cpp` |
| Actor-authored speech and bubbles | `actor.chat` | `actor.chat.selected`, `actor.chat.sent`, `actor.chat.voice_scheduled`, `actor.chat.voice_unavailable`, `actor.chat.rate_limited`, `actor.chat.no_phrase`, `actor.chat.too_long`, `actor.chat.duplicate`, `actor.chat.spam`, `actor.chat.bad_token`, `actor.chat.unauthorized`; text/identity is owned by `docs/specs/npc-behavior/actor-chat-and-emotion.md`, synthesis/playback by `docs/specs/live-voice-generation/live-voice-generation.md` |

## Canonical names for the agent issue workflow

| Concept | Canonical id / name | Notes |
|---|---|---|
| Issue attempt ledger | `issue_attempts` | append-only table; one row per attempt |
| CLI | `issue attempt add` / `issue attempt list` | not `issue log`, `issue try`, `attempts` |
| CLI | `issue repair` / `issue metrics` | strip control characters / first-attempt report |
| Event | `coord.issue.attempt` | domain `coord`, subject `issue`, verb `attempt` |
| Event | `coord.user_context.recurrence_checked` | deterministic lexical match result for a newly captured user context; coordination journal only |
| Issue and task owner claims | `owner_claim_history` | append-only, versioned claims; owner labels are `<agent>` then `<agent> vN`; governed by `R-COORD-TASK-OWNER-01` |
| CLI | `task claim <task_id>` / `issue assign <issue_id> <owner>` | claims an unowned issue/task or explicitly transfers ownership |
| Events | `coord.issue.owner_claimed`, `coord.issue.owner_expired`, `coord.issue.owner_released`, `coord.task.owner_claimed`, `coord.task.owner_expired`, `coord.task.owner_released` | lifecycle of versioned issue/task owner claims; preserves the prior owner and version |
| Human preference and non-goal ledger | `coord.preference` | `coord.preference.recorded`, `coord.preference.opened`, `coord.preference.open_failed`, `coord.preference.principle.proposed`, `coord.preference.superseded`; exact source, scope, and rationale remain linked; see `docs/specs/dev-loop/agent-self-improvement.md` |
| Prompt | `DO ISSUE <id>` / `issue brief --prompt` | display phrase; the stored id is the issue id |
| Spec | `docs/specs/dev-loop/agent-issue-contract.md` | kebab-case |

## Canonical names for TDM actor roles

| Concept | Canonical id / name | Notes |
|---|---|---|
| TDM elite NPC role | `tdm_elite_npc` / "TDM Elite NPC" | TDM-only role; leaves weapon selection to the mode or explicit host override. |

## Canonical names for Rocket League runtime verification

| Concept | Canonical id / name | Notes |
|---|---|---|
| Wheel-less rigid-body settle telemetry | `physics.rigidbody.settle` | `stage` is `started`, `sample`, or `complete`; complete rows carry edge and flat control verdicts. See `docs/specs/vehicles/rocket-league-physics-and-glb.md` §11.4. |
| Rocket League flip eligibility timeout | `vehicle.flip.expired` | One client presentation event when the configured second-jump/dodge window times out; not emitted when the flip is used. See `docs/specs/vehicles/rl-freeplay-1to1.md`. |

## Moving entity poses

| Concept | Canonical id / name | Notes |
|---|---|---|
| One sampled pose consumed by render, outline, contact, carry, and markers | `presentation pose` | one pose per entity per frame; never a separate render pose and contact pose |
| One authoritative pose record | `pose sample` | `(server_tick, transform, velocity, angular_velocity)` |
| How far presented time trails the newest sample | `buffer delay` | configured, bounded; shown as `sample_age_ms`/`window_ms` in events |
| Owner that resolves actor-vs-entity contact | `contact owner` | exactly one per actor/entity pair per tick |

## Deprecated aliases (do not use in new work)

| Alias | Use instead |
|---|---|
| disaster ingredients | disaster primitives |
| hazard system / hazard runtime | disaster primitives (a "hazard" is one spawned object, not the system) |
| jason | `jason_fog` when naming the disaster; `spawn_npc` when naming the primitive |
| snowball / snow | `avalanche` |
| disaster mode | `survive_disasters` |
| pack catalog / catalog pack | disaster catalog (`survive`) or mode pack, whichever is meant |
| primitive "touched" event | `disaster.contact.begin` |
| render pose (as a transform separate from contact) | `presentation pose` |
| contact pose (as a transform separate from render) | `presentation pose` |

## Adding a name

1. Choose the stable id (lowercase snake_case) and the display name.
2. Add the event/packet/file names only if a new concept is needed.
3. Add one row to the table above and, for a new feature, one row to the
   feature spec's decision log.
4. Search for the old alias before writing docs: `rg -i "<alias>" docs src config`.
5. Never rename a shipped id without a config/wire migration and a spec entry.

## Related

- `docs/specs/gamemodes/disaster-primitives.md`
- `docs/specs/gamemodes/mode-packs.md`
- `docs/specs/gamemodes/disaster-packages.md`
- `docs/specs/gamemodes/survive-the-disasters.md`
- Issue `issue-862af3eb9ad9` (stale issues and naming pass)
