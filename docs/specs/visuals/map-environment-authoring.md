// 2026-11-29
/* purpose
* define per-map authoring of skybox, ambient and direct lighting, fog, weather
* (rain), and an optional day/night cycle as part of the world project
* give creators one environment profile that saves, versions, hot-reloads, and
* is visible to every client in the session
* this file DOES NOT define new renderer or fog algorithms; it binds authored
* values to the existing skybox, lighting, fog, and audio owners
* this file DOES NOT own NPC movement, particle physics, or arbitrary scripts
*/

# Per-map environment authoring

**Status:** Desired behavior contract.

## Audience and authority

This specification is for world-project, map-editor, render/skybox, lighting,
fog, weather, and audio owners. It supplements
[world projects](../world-projects/world-projects.md),
[entity editor](../entity-editor/entity-editor.md),
[graphics lighting](../graphics/graphics-lighting.md),
[graphics fog](../graphics/graphics-fog.md), and
[graphics presentation](../graphics/graphics-presentation.md).

The world-project store owns the versioned environment document. The renderer
owns how a skybox, sun, ambient light, fog, and rain are drawn. The audio owner
owns rain sound. The editor owns presentation and input only. No new renderer,
lighting, fog, or audio subsystem is created by this spec.

## Model

An **EnvironmentProfile** is a versioned document owned by one world project and
referenced by the map that uses it. It has these sections, each independently
inheritable from the shipped default:

- **skybox**: sky color or cubemap/asset id, optional star/cloud layer, exposure.
- **lighting**: sun direction and color, sun intensity, ambient/sky light color
  and intensity, optional local-light defaults.
- **fog**: enabled flag, color, near/far distances or density, height falloff.
- **weather**: rain on/off, intensity, audible volume, wind direction; weather
  presets are named and may be referenced by mode or trigger volume.
- **time_of_day**: optional cycle enabled flag, start time, cycle length in
  fixed ticks, sun/moon path, and per-time keyed color/intensity stops.

A world may select an environment profile for the whole map and MAY override
named sections per zone. A zone override names its bounds and the sections it
replaces; unlisted sections inherit the map profile. Overrides are data, not
code.

## Invariants

- Each map MUST resolve exactly one effective environment profile per point or
  zone; there MUST NOT be two conflicting sources of truth for the same field.
- Environment data MUST live with the world project, not in the checkout's
  shipped `config/` defaults. Shipped defaults are inheritance sources only.
- A per-map or per-zone override MUST win over the shipped default and over the
  project-wide profile in that order.
- Adding a new environment section or field MUST preserve existing values and
  the previous profile revision MUST remain readable.
- Every edit MUST be validated as one complete profile before it is applied.
  A rejected profile MUST leave the last valid revision active and visible.
- The server MUST own the authoritative environment revision and the world clock
  for a shared session. Clients MUST NOT make their local edit authoritative in
  a shared session.
- A day/night cycle MUST advance deterministically from the world clock; the
  same revision and server tick MUST produce the same sun/fog/light values on
  every client.
- An environment change MUST NOT alter authoritative movement, collision,
  damage, or interaction results.
- Environment application MUST NOT run file I/O or profile parsing on the fixed
  60 Hz simulation thread.
- The authored environment MUST reuse the existing skybox, lighting, fog, and
  audio owners; it MUST NOT add a parallel draw or sound path.
- Diagnostics MUST NOT log secret or user-identifying data; environment events
  carry profile ids, revisions, and numeric values only.

## Decision log

- **2026-11-30 — implementation slice (issue-1e01f275c858, ctx-a0ec4072c9e7).**
  The map document (`MapObjectiveConfig`) owns one `environment` block; the
  world-project store versions and forks it unchanged. Section inheritance is
  limited to "authored block present or shipped default" for this slice; per-zone
  overrides and the inheritance display remain future work.
- **2026-11-30 — one resolution point.** A new `EnvironmentRuntime` resolves the
  authored profile once per rendered frame and writes the existing
  `Skybox`/`LightingConfig`/`RainSystem` owners. The renderer and shadow pass
  therefore read identical light. Ambient color is carried by a new
  `uAmbientColor` shader uniform so the control has a real effect; the default
  tint stays white, so maps without an authored environment look unchanged.
- **2026-11-30 — day/night clock.** The cycle is a pure function of
  `(startHour, cycleSeconds, worldTick)`. A shared session uses the
  authoritative server tick; the local editor/playtest uses monotonic render
  time so a frozen editor world still previews. The same authored values and
  tick therefore produce the same sun/ambient/fog on every client; no per-frame
  packet is sent.
- **2026-11-30 — replication reuses the map config snapshot.** The environment
  rides the authored map JSON that the server already ships reliably to non-host
  clients. An environment-only revision keeps the geometry signature, so the
  client loads the new JSON without rebuilding level geometry. The server sends
  the snapshot only after the author saves (the registry is no longer dirty) and
  the environment content hash changed, so slider drags and preview edits do not
  stream snapshots. A client's environment editor is read-only while it holds an
  authoritative server snapshot.
- **2026-11-30 — authored environment wins over mode weather.** When a map
  authors an environment block, its fog and rain answers replace the gamemode /
  Zombie Tower presentation flags for that map. A map without the block keeps
  the existing behavior.

## Implementation status

Implemented (2026-11-30, issue-1e01f275c858): the environment block and its
save/version/parse path; skybox folder + enable override; fog color, distance,
density, and density mode; rain enable; ambient color/intensity; day/night
enable, start hour, cycle length, and day/night ambient intensity; the Map
Editor Environment panel; `mapeditor env`, `env_set`, and `env_panel`; the
`EnvironmentRuntime` binding; env-only snapshot apply without a geometry
rebuild; the server's debounced environment snapshot broadcast; and the remote
read-only guard. Build/run identity and the exact journal/screenshot evidence
are recorded in the issue and the session changelog.

Open gaps: per-zone overrides and inheritance display; network environment
revision is the existing map config revision/content hash rather than a
dedicated packet; the skybox is static under the day/night cycle (only lighting,
ambient, and fog cycle); rain audio intensity/volume is not authored yet;
human visual acceptance is reported separately.

Currently working (2026-11-30): generation 937 / 940. Run `20261130_072103`
(gen 940) created, saved, reopened, and switched between projects
`envproof-a2` and `envproof-b2`; each kept its own environment
(`env.state.reported`). Run `20261130_071323` (gen 937 replication code) proved
`env.snapshot.broadcast` -> `env.snapshot.applied` with
`geometry_rebuild=false` on a remote client, and matching `env.time.applied`
values at equal server ticks. Window captures show the authored warm ambient
and blue fog by day and the darkened night phase. The editor panel uses -/+
step rows rather than sliders because the 1024x768 window scales the editor UI
and slider labels were unreadable; field values are journal-proven. Shipped maps
were restored after the multiplayer proof.

## Behavior

### Editing

The Map Editor exposes an **Environment** view with tabs for Skybox, Lighting,
Fog, Weather, and Time of Day. Each field is live-editable with a visible
preview. Editing changes the working revision only; nothing is broadcast until
the creator saves or explicitly applies the revision to the running session.

The editor shows which value is inherited and from where. A creator can reset a
section to the inherited value without editing the parent. Undo/redo follows the
existing Map Editor contract.

### Preview and apply

A valid save installs the new revision at the next safe boundary. For a local
play test, the local authoritative runtime applies it at a fixed-tick boundary
and reports the active revision. For a shared session, the host/server applies
it; connected clients receive the environment revision and switch at a
tick-bounded boundary. A client that joins later receives the current revision
before its first frame is accepted as in-sync.

A time-of-day cycle advances from the authoritative world clock. A creator may
pause, scrub, or jump to a named time for preview; a scrub action is an explicit
edit/apply and MUST NOT silently desynchronize clients.

### Failure behavior

A malformed document, unresolved skybox asset, out-of-range value, or invalid
zone bounds is reported at the owning field and keeps the previous revision
active. A missing optional asset falls back to the shipped default for that
section and is reported as a warning, not a session failure. The session MUST
NOT start with a half-applied environment.

## Events and commands

Terminal and editor actions share one service. Command names follow the world
editor surface; exact aliases are owned by the terminal command system.

- `environment_show` — report the effective profile, revision, and inheritance.
- `environment_set <section> <field> <value>` — edit the working revision.
- `environment_apply` — validate and install the working revision.
- `environment_reset <section>` — return a section to its inherited value.
- `environment_time <value|pause|resume>` — set or control the world clock.
- `environment_save` — persist the project revision.

Structured events:

- `env.profile.loaded`, `.applied`, `.rejected` — profile id, revision, source
  (default/project/zone), result, and rejection reason.
- `env.edit.applied` — profile id, section, changed fields, before/after values,
  revision.
- `env.runtime.applied` — the resolved skybox/fog/rain/ambient/sun values and
  the environment content hash after the runtime binds them to the owners.
- `env.time.applied` — world tick, time of day, cycle enabled, paused state.
- `env.snapshot.applied` — a remote client applied an environment-only revision
  with `geometry_rebuild=false`.
- `env.snapshot.broadcast` — the server replicated a saved environment revision
  through the authoritative map config snapshot.
- `env.sync.sent` / `.received` / `.applied` — session id, profile id, revision,
  bytes, tick.
- `env.asset.missing` — section, reference, fallback used.

## Performance and resource rules

- Environment application is O(number of changed sections) and MUST NOT rebuild
  level geometry.
- Per-frame skybox/light/fog evaluation MUST stay within the existing render
  frame budget; a cycle with keyed stops MUST use bounded interpolation, not a
  per-frame file read or allocation.
- Network environment updates are revision-based and rate-bounded; a steady
  day/night cycle does not stream a packet per frame.
- The fixed 60 Hz simulation tick MUST NOT pay environment parse or asset
  I/O cost.

## Migration

1. Add the versioned environment document and inherit shipped defaults.
2. Bind the existing skybox, lighting, and fog values to the document.
3. Add editor tabs and live preview.
4. Add zones, weather presets, and the optional day/night cycle.
5. Replicate the environment revision to session clients.

## Acceptance

- Create a project, set skybox, sun/ambient light, fog, rain, and a 4-minute
  day/night cycle; save; reopen the project and confirm every value and the
  cycle length persist.
- Open a second project and confirm it still uses its own/default environment.
- Reject an invalid profile (bad asset, out-of-range value) and confirm the
  previous revision stays active and a rejection event names the field.
- With the cycle enabled, a pinned run shows the same time-of-day value on
  server and every client at the same tick for a sampled window.
- Add or remove rain and confirm the rain audio owner starts/stops with the
  authored intensity without a new audio path.
- Record that a scenario with environment changes has no missed 60 Hz server
  ticks attributable to environment application.
- Human visual acceptance is reported separately from the runtime events.

## Non-goals

This spec does not define new volumetric fog, weather physics, destructible
lighting, or a shader language. It does not allow downloaded scripts or
arbitrary native code. It does not own NPC movement, spawn density, or
gameplay balance. It does not decide monetization or cross-world environment
sharing.

## R-ENVIRONMENT-AUTHORING-PROOF-01 — Skybox and rain controls

The user reported a black sky for every selected skybox and no visible rain.
The actual rendered result remains unverified. The current map selector resolves
six PNG files under `assets/skybox/<folder>`, while rain has a single enable flag
and fixed particle count, speed, radius and streak length.

Creators need to select custom sky images from their project assets. Support
PNG and JPEG for each cubemap face, validate all six decoded faces and their
dimensions before replacing the current sky, and preserve the last valid sky
on failure. Expose per-face UV scale and offset with the same interpretation as
block textures. Document face orientation and tiling at seams. Add bounded rain
intensity, fall speed, wind and streak length to the existing rain owner. Define
defaults for older maps and persist and replicate authored values with the map.

Use `mapeditor env` and `mapeditor env_set <field> <value...>` as the existing
command surface. Implement and verify the command path before binding GUI
controls to that same service. Report effective values, decoded face dimensions,
render submission and active rain particle count in bounded events. A loaded
asset alone cannot prove that pixels reached the screen.

Acceptance includes a six-color face fixture, PNG/JPEG selection, UV scale
changes, invalid asset fallback, rain off/on and intensity changes, save/reopen,
and remote revision application. Assert field round trips and event values,
then inspect live rendered output. Keep visual acceptance open until observed.

### Command-first extension design

Extend `mapeditor env_set` with `skybox_scale_x`, `skybox_scale_y`,
`skybox_offset_x`, `skybox_offset_y`, `rain_intensity`, `rain_speed`,
`rain_wind_x`, `rain_wind_y` and `rain_streak_length`. Scale defaults to 1,
offset and wind to 0, and intensity to 1 when enabled. Use positive scale and
speed, intensity in [0, 1], and positive streak length. Reject nonfinite values
before changing the working revision. Define final speed, wind and particle
budgets against the existing rain system before binding controls.

`skybox_folder` selects six faces named right, left, top, bottom, front and back.
Resolve project-relative assets through the project store. Select PNG or JPEG
per face, require matching square dimensions, and preserve the previous sky
when decoding fails. UV scale tiles within each face. Offset is measured in
texture widths and heights. A future per-face override can inherit these values.

For each field, assert command acceptance, effective owner values, save/reopen
and GUI action parity. For rain, record enabled state and submitted streak count.
For sky, record decoded face size and draw submission, then inspect the image.
At intensity zero no streaks are submitted. A rejected command leaves the
previous revision and rendered settings unchanged.

Decision log 2026-12-20 — ctx-5fa470ed735e, issue-434565e7bf99.
Prioritize command-owned behavior and shared GUI bindings so each control can
be exercised independently. The exact cause of the black sky remains open.

### Custom sky authoring and regression sequence

Use the existing environment command and map configuration owners. The current
source exposes shared sky UV scale and offset. Extend it with optional
per-face values that inherit the shared values when absent. Face coordinates
run from 0 to 1 across each decoded image. Scale repeats the image within a
face and offset shifts it in image widths and heights.

The file picker should select PNG, JPG or JPEG for each face. Import selected
files into the active project assets and persist project-relative paths. Keep
the six-face folder preset as a shortcut. Validate every face before replacing
the active cubemap. Show the failing face and reason on rejection.

Prove each stage in order.

1. Set each face and UV through the command owner. Assert the reported values,
   decoded dimensions and successful cubemap upload. Reject a missing or
   mismatched face without changing the last valid sky.
2. Save and reopen the project. Assert paths and UV values round trip. Repeat
   on a remote editor revision.
3. Bind the picker and UV controls to that same command owner. Assert the GUI
   action changes the same revision and values as the command.
4. Render a six-color fixture and a tiled checker image. Inspect the view for
   correct face orientation, visible pixels and UV changes. Upload events
   alone cannot establish visual success.

The existing editor environment scenario covers shared UV and rain settings.
Per-face import, GUI parity and image inspection remain open under
`issue-434565e7bf99`.

### Per-world skybox motion and stretch controls

The map environment also owns the existing global skybox animation settings
currently read from `config/skybox.json`:

- `skybox_rotation_speed`: global Y rotation speed, in degrees per second.
- `skybox_rainbow_speed`: global hue shift speed, in hue cycles per second.
- The existing `skybox_scale_x` and `skybox_scale_y` values are labelled
  **Stretch X/Y** in the Map Editor. They are positive global face UV stretch
  factors, matching the existing `global_scale_x` and `global_scale_y`
  interpretation in the skybox shader. Values greater than 1 repeat the image
  more often across the face.

The Map Editor Environment > Skybox panel and `mapeditor env_set` command MUST
edit the same fields. Edits preview through the existing `Skybox` owner and are
saved, versioned, hashed, and replicated as part of the map's existing
environment block. Per-face skybox animation in `config/skybox.json` remains
available as the shipped base behavior; authored global fields override the
matching global values only. Maps without an authored environment continue to
use the shipped skybox configuration. Older map documents that omit these
fields receive compatible effective defaults (rotation 1 degree/second, hue
0.1 cycles/second, stretch X 1, stretch Y 1), preserving the existing authored
environment behavior. Maps with no authored environment continue using the
full shipped configuration, including its global stretch X value.

Clamp rotation speed to [-360, 360] degrees/second, hue speed to [-4, 4]
cycles/second, and each stretch factor to [0.01, 32]. Reject non-finite command
values without changing the working revision. Include all four fields in
environment hashing and `env.runtime.applied` diagnostics. GUI and command
changes must update the working environment and undo history through the
existing field-edit path.

Existing owners/reuse map: `MapEnvironmentConfig` in
`src/gamemode/map-config.h` and its serializer/parser/hash in
`src/gamemode/map-config.cpp` own the project data; `MapEditor::environmentSetField`
and `MapEditor::renderEnvironmentPanel` in `src/mapeditor/map-editor.cpp` own
command validation and controls; `EnvironmentRuntime` in
`src/render/environment-runtime.cpp` binds authored fields; and `Skybox` in
`src/render/skybox.h`/`.cpp` owns animation and shader uniforms. No parallel
renderer or separate world override document is introduced.

Acceptance: set the fields through both the command and panel, save and reopen
two projects with different values, verify backward-compatible defaults for a
map without these keys, and inspect `env.runtime.applied` for the effective
values. In a pinned live editor/playtest, inspect rotation, hue cycling, and
stretch on screen. Runtime event values establish application but do not by
themselves establish visible pixels.

Decision log (2026-12-23, issue `issue-acfbf8bbf281`, context
`ctx-43228c328149`): put the four global skybox controls in the existing
per-map environment block and route UI, command, persistence, and rendering
through their current owners. This preserves each world's appearance and
avoids making a project depend on mutable global `config/skybox.json` values.
Rejected a global-only editor because it would affect unrelated projects and
would not travel with a world project. Falsifier: save/reopen or project switch
loses or shares one of the values, or a live run's runtime event/render does not
reflect them.
