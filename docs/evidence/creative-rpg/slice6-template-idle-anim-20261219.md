# Authored NPC templates and idle animation evidence — 2026-12-19

## Identity

- Generation: `1399`, `build/game/generation-1399/game-g1399.dll`,
  sha256 `c9bf38a67577189fc12cc986899d674df7a3578afedc957467e60ce21c2a7a22`.
- Executable artifact pinned for isolated runs:
  `.dev/builds/2026-12-17T19-21-56.702508Z/mimita.exe`, sha256
  `f6f5e1f9d7f69d1917fe7fa200e67431abfd52b392f2b4d6648ad5d0f9fbe06f`
  (known-good EXE; gen-1399 game DLL loaded on client/server).
- Creation/update run: `20261219_192359`, scenario
  `rpg_creator_slice6_template_idle_anim_v1` — **PASS 23/23**, result
  `logs/2026-12-19/20261219_192359/scenario-results/...-9ce98262.json`.
- Fresh-process reopen run: `20261219_192443`, scenario
  `rpg_creator_slice6_template_reopen_v1` — **PASS 14/14**, result
  `logs/2026-12-19/20261219_192443/scenario-results/...-fe09bd65.json`.
- Measured reports:
  `docs/evidence/creative-rpg/measure-20261219_192359.md`,
  `docs/evidence/creative-rpg/measure-20261219_192443.md`.

## Authored assets authored/used by this slice

- Template in saved working map (and saved version):
  `%LOCALAPPDATA%\Mimita\WorldProjects\rpg_template_probe\working\map.json`
  contains `npc_presets: [{"id":"village_guide_tpl","role_id":"counter_terrorist",
  "appearance":"abusiveboy","animation":"mimita_sizing_6_idle_003",
  "update_mode":"future","revision":5,"enabled":true,...}]`.
- Authored idle override written via existing animation editor command pipeline:
  `config/animations/overrides/abusiveboy/mimita_sizing_6_idle_003.json`
  sha256 `3898140e6a57c9b8aefa7d4306ff3676cbf1a4dc4b165561263a19d677acf3f8`
  (base clip sha256 `8de0d59ad5d7ff2d1920c3d4f5412a967a211de7d5d6be3d378d786edc73d1c2`).
- Project script `working/scripts/main.luau` calls
  `mimita.actor.spawn({template="village_guide_tpl", name=..., x=..., y=0, z=0.5,
  behavior="idle"})` for Guide A (x=3), Guide B (x=-3), and after activating
  tag `guide_a` spawns Guide C (x=0) while announcing
  `Guide A: Welcome to our village!`.

## Observed good events (run 20261219_192359)

- Template authoring:
  - `npc.template.created` `{template:"village_guide_tpl", revision:1,
    avatar:"abusiveboy", animation:"mimita_sizing_6_idle_003"}`.
  - `npc.template.updated` update_mode `existing` at revision 2;
    appearance `goblin` at revision 3; update_mode `future` at revision 4;
    appearance `abusiveboy` at revision 5.
  - `anim.editor.override.saved` for `abusiveboy`/`mimita_sizing_6_idle_003`.
- Spawns and binding:
  - `npc.template.spawned` + `luau.actor.spawn` actor 100 Guide A at (3,0,0.5)
    revision 2 avatar `abusiveboy` behavior `idle` animation
    `mimita_sizing_6_idle_003`.
  - same for actor 101 Guide B at (-3,0,0.5) revision 2; third spawn actor 102
    Guide C at (0,0,0.5) revision 5.
  - Distinct actor IDs 100/101/102 share the same template ID.
- Live template updates:
  - Existing mode revision 3 emitted `npc.template.applied` for actor 101 then
    100 with `avatar_before:"abusiveboy"`, `avatar:"goblin"`,
    `from_revision:2`, `revision:3`, `mode:"existing"`, actor IDs unchanged.
  - Future mode revision 4/5: old actors remained pinned at revision 3 while
    new spawn actor 102 got `template_revision:5`, avatar `abusiveboy`.
- Idle animation:
  - `anim.override.applied` with `clip:"mimita_sizing_6_idle_003"` observed
    82 times in the creation run (local player + contact actor proxies).
  - `anim.npc.ticklocked` with `clip:"mimita_sizing_6_idle_003"` and avatar
    `abusiveboy` observed 54 times (actors `contact_actor_100`/`101`/`102`),
    e.g. tick 251 contact_actor_100 speed 0.0 clip_tick 49; tick 1097
    contact_actor_102 speed 0.0 clip_tick 184. (Early ticks 1..159 contain
    spawn/landing/walk transients before settling; idle samples begin tick 251
    and stay at speed ~0.)
- Dialogue + return:
  - `luau.interaction.activate` + `vehicle.ui.announce` (Guide A welcome text)
    on the interaction fire.
  - `map-editor.returned` with `editor_active:true`; no `luau.api.denied`,
    `luau.authority.attempt`, or `process.crash`.

## Fresh-process reopen (run 20261219_192443)

- New client/server process opened `rpg_template_probe` from saved project.
- `map-editor.playtest.started` then `npc.template.spawned` ×3 and
  `luau.actor.spawn` ×3 with template `village_guide_tpl`,
  `template_revision:5`, avatar `abusiveboy`, behavior `idle`.
- `anim.override.loaded` for `abusiveboy`/`mimita_sizing_6_idle_003` (fresh
  process disk load); `anim.override.applied` 43 times;
  `anim.npc.ticklocked` 41 times including 21 idle-clip events
  (`contact_actor_101` tick 254..; `contact_actor_102` last tick 632 speed 0.0
  clip_tick 85).
- Interaction activation + Guide A announce; clean return with
  `editor_active:true`; no denied/authority/crash events.

## Defect iterations and separate claims

- Earlier generation attempts and pinned runs that drove fixes (all retained
  in journals/scenario-results): `20261219_171918` (adoption overwrote template
  avatar/behavior), `20261219_172719` (mode profile sync overwrote idle to
  nervousbad), `20261219_184820` (gen 1397; 21/23, missing idle clip because
  hot NPC behavior module forced Patrol), `20261219_190734` (gen 1398; 22/23,
  state Idle but no ticklocked because contact actor pose `isNpcActor=false`),
  and final `20261219_192359`/`192443` on gen 1399 PASS.
- Source/build: gen 1399 build attempt
  `game-dll-20261219T192024986153Z-38d077` (137.875 s) compiled
  `server-physical-contact-actors.cpp`, `server-npcs.cpp`,
  `npc-behavior-module.cpp`, and `luau-script-host.cpp` per postmortem; build
  manifest and postmortem remain separate from runtime evidence.
- Visual/human acceptance: not claimed (visible-window isolated runs; no human
  screenshots/review).
- Unrelated dirty changes and other agents' runs were preserved; only the two
  probe project directories were cleaned before reruns.
