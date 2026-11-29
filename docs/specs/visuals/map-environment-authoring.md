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
- `env.time.applied` — world tick, time of day, cycle enabled, paused state.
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
