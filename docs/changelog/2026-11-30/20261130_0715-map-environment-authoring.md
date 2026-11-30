# Map environment authoring (skybox / fog / rain / ambient / day-night)

**Date:** 2026-11-30
**Agent:** map-environment-editor
**Issue:** `issue-1e01f275c858`
**Spec:** `docs/specs/visuals/map-environment-authoring.md`

## Why

The user asked for per-map environment editing in the in-game Map Editor:
skybox selection and enable/disable, fog enable/color/distance/density, rain
enable/disable, ambient light color/intensity, and a day/night cycle. Settings
must be map/project-specific, persist through the existing save/reopen path, and
drive the actual renderer. The user also chose multiplayer replication of the
day/night cycle and environment.

## What changed

- `MapEnvironmentConfig` added to the authored map document
  (`src/gamemode/map-config.*`): skybox enabled/folder, fog enabled/color/
  start/end/density/density-mode, rain enabled, ambient color/intensity,
  day/night enabled/start hour/cycle seconds/day and night intensity. The block
  parses, clamps, serializes, versions with the project, and is removed on reset.
- New `src/render/environment-runtime.*`: resolves the authored profile once per
  rendered frame and binds it to the existing `Skybox`, `LightingConfig`, and
  `RainSystem` owners. No new draw/sound path, no file I/O, no allocation.
  Emits `env.runtime.applied`, `env.time.applied`, and `env.asset.missing`.
- `Skybox` gained a map folder/enable override that reuses the existing cubemap
  loader and falls back to `config/skybox.json` on a missing folder.
- `LightingConfig` gained an authored override layer; world shading and the
  shadow pass now read the same ambient/sun/fog values. New `uAmbientColor`
  uniform (default neutral) makes authored ambient color real.
- `shaders/basic.frag` uses `uAmbientColor * uAmbientStrength`; world and player
  preview paths set a neutral default so maps without an authored environment
  look unchanged.
- `engine-tick-render.cpp` resolves the environment each frame and lets a
  map-authored rain answer replace the Zombie Tower gate.
- Map Editor "Environment" panel (toggle next to Animation): skybox
  enable/folder cycle/shipped, fog enable/color/start/end/density/density mode,
  rain, ambient color/intensity, day/night enable/start hour/cycle/day/night
  intensity, live time-of-day readout, Save/Reload/Reset/Close.
- `mapeditor env`, `env_set <field> <value...>`, and `env_panel <0|1>` share one
  mutation service with the panel. `env.state.reported` and post-change
  `env.edit.applied` give durable journal evidence.
- Replication reuses the existing authoritative map config snapshot: an
  environment-only revision is applied without a geometry rebuild, and the
  server broadcasts a saved environment change through the same reliable
  chunked path. Remote clients hold a server snapshot and are read-only.
- The day/night phase is a pure function of `(start hour, cycle seconds, world
  tick)`; a session that reports an authoritative server tick uses it, so the
  same authored values and tick resolve the same sun/ambient on every client.
  The local editor/playtest uses monotonic render time and restarts at the
  authored start hour when a map is reopened.

## Build identity

- Final artifact: **generation 937**, `build/game/generation-937/game-g937.dll`.
- Attempt: `game-dll-20261130T065038980058Z-9adf57`, success, 101.3 s, 5 TUs
  compiled (map-editor 42.8 s, map-editor-commands 20.1 s,
  environment-runtime 9.3 s), code hash
  `b05c26b8c109308f469915930a1a54e8bc8f791826f133e03317d4e084504cae`.
- Build notes attached: `0e5fe668e6fb` (environment final) and a second agent's
  note; postmortem `why` recorded.
- Earlier artifact: generation 935 (`build/game/generation-935/game-g935.dll`,
  first complete environment build).
- Shared-tree repair recorded on the issue: the previous attempt failed at
  `packet_registry_codegen.py`; running the official generator updated
  `src/host/generated/packet-registry-v1.h` (1 line) and
  `config/hot-reload/packet-ledger.json`. No hand edits.

## Runtime evidence (pinned)

- Run `20261130_070132`, client-01 loaded `build\game\generation-937\game-g937.dll`
  (`game.host.probe.started`).
- `mapeditor env` on that client emitted `env.state.reported` with
  `map=funworld3`, `authored=false`, `remote_snapshot=false`, and the default
  values (fog off, shipped skybox, ambient 1.0, day/night off). This proves the
  shared command surface and the authored-data report on the final artifact.
- Run `20261130_063444_01`, project `envproof-a`:
  - `map-editor.create.applied` loaded
    `%LOCALAPPDATA%\Mimita\WorldProjects\envproof-a\working\map.json` and
    activated the editor.
  - Every field was set through `mapeditor env_set`; the project working JSON
    contained the full block: skybox `blue`, fog `enabled`, color
    `(0.2, 0.35, 0.5)`, start `5`, end `40`, density `0.02`, rain `on`,
    ambient `(1.0, 0.6, 0.35)` intensity `1.5`, day/night `on`, start hour `6`,
    cycle `240`, day `1.2`, night `0.2`.
  - `env.runtime.applied` resolved those values (fog on, skybox blue,
    ambient strength `0.72 * 1.5`, sun blend, time of day) and
    `env.time.applied` advanced from 20.78 h to 20.98 h over 120 ticks.
  - `env.edit.applied` events carried the field and revision. The first version
    emitted pre-change values; the final build emits post-change values.
- Visual capture: `logs/2026-11-30/20261130_063444_01/client-01/env-a-panel-visible.bmp`
  shows the Environment panel and the editor. It is a **window/desktop capture**,
  not framebuffer proof; the game window was small and the world was at night.

## Not yet proven / blockers

The following acceptance steps are **not yet proven** and must not be reported as
passing:

1. Save, close, and reopen the same map/project with the panel visually showing
   the persisted values; reopen a second map and confirm isolation.
2. Multiplayer `env.snapshot.applied` with `geometry_rebuild=false` and matching
   `env.time.applied` on host and remote at the same tick.
3. Unobstructed visual evidence for skybox, fog, rain, ambient tint, and two
   day/night times.

Blockers observed on 2026-11-30:

- The isolated test-run path refused the new DLL because cold EXE compiler
  inputs are dirty: `src/network/server.cpp` (peer `server-tick-phase1`) and the
  regenerated `src/host/generated/packet-registry-v1.h`. A cold EXE rebuild is
  an owner/human seal action under the build gate.
- The shared primary run repeatedly failed `client_reconciliation` because other
  agents' MiMITA processes stayed alive after cleanup. Concurrent builds also
  hot-reloaded the client mid-proof, which reloaded the project state at an
  arbitrary point.
- The shipped maps used for the multiplayer attempt were not modified; the
  backups matched (`funworld3.json` and `dust2cyberiav4.json` unchanged).

## Files

`src/gamemode/map-config.{h,cpp}`, `src/render/environment-runtime.{h,cpp}`,
`src/render/lighting-config.{h,cpp}`, `src/render/skybox.{h,cpp}`,
`src/render/render-world-mesh.cpp`, `src/render/world-shader.cpp`,
`shaders/basic.frag`, `src/engine/engine-tick-render.cpp`,
`src/mapeditor/map-editor.{h,cpp}`, `src/mapeditor/map-editor-commands.cpp`,
`src/gui/gui-main.cpp`, `src/network/multiplayer-context.{h,cpp}`,
`src/network/server-gamemode.{h,cpp}`,
`docs/specs/visuals/map-environment-authoring.md`.

## Acceptance evidence (final)

Artifacts: generation **937** (replication + reopen-phase code) and generation
**940** (readable panel; only `src/mapeditor/map-editor.cpp` changed from 937).

- **Persistence / reopen:** run `20261130_072103` (client loaded
  `build\game\generation-940\game-g940.dll`). Project `envproof-a2` was created,
  all 16 fields set, saved, and reopened; `env.state.reported` after the reopen
  returned skybox `blue`/enabled, fog enabled with `(0.2,0.35,0.5)` start `5`
  end `40` density `0.02`, rain enabled, ambient `(1,0.8,0.6)` intensity `1.2`,
  day/night enabled start `12` cycle `240` day `1.2` night `0.2`.
- **Map isolation:** project `envproof-b2` was created and set to skybox off,
  fog off, rain off, ambient `(0.4,0.6,1.0)` intensity `0.6`, day/night off and
  saved. Reopening A returned A's values; reopening B returned B's values
  (`env.state.reported` at 07:22:17/18/20).
- **Multiplayer replication:** run `20261130_071323`, host client-01 and remote
  client-02 on `dust2cyberiav4`. The host saved skybox `blue`, fog
  `(0.15,0.3,0.45)` start `10` end `80`, rain on, ambient `(1,0.5,0.3)`
  intensity `1.3`, day/night on start `8` cycle `300`. The server emitted
  `env.snapshot.broadcast` (environment hash `6766816334563226889`,
  config revision 9); client-02 emitted `env.snapshot.applied` with
  `geometry_rebuild=false`, the same hash, and `env.runtime.applied` with the
  same resolved values (`skybox_applied=true`). Host and remote
  `env.time.applied` values agree at equal ticks (e.g. host tick 3482
  `12.6427h`, remote tick 3476 `12.6347h`; delta is exactly the 6-tick phase
  difference).
- **Visual:** `logs/2026-11-30/20261130_072103/client-01/world-env-day.bmp`
  shows the warm authored ambient tint and blue distance fog;
  `world-env-night.bmp` shows the darkened night phase. These are window
  captures (desktop copy), not framebuffer proof. The environment panel
  screenshot (`20261130_071850/.../env-a2-panel.bmp`) is hard to read because
  the 1024x768 window scales the editor UI; the values are proven by
  `env.state.reported` and the working JSON.
- Shipped maps `funworld3.json` and `dust2cyberiav4.json` were backed up and
  restored; hashes match the backups. The temporary `config/maps/envproof-a.json`
  artifact was removed.

## Remaining gaps (spec-recorded)

Per-zone overrides and inheritance display; dedicated environment revision
packet (the existing map config revision/content hash is used); the skybox is
static under day/night (lighting/ambient/fog cycle); rain audio is not authored;
human visual acceptance remains separate.
