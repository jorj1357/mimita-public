# TDM source movement preset and crash investigation

- Session: codex-tdm-source-20261231
- Agent: tdm-source-movement
- Context: ctx-79ff0a020728
- Status: movement selection verified in isolated run; crash cause unresolved

## Decision record

The TDM script supplied `mode = "mimita"` and its own movement values. The
requested preset already exists in `config/movement/movement-source.json`.
Copying its values into Luau was rejected because edits to the JSON would
diverge. Select the existing mode preset and clear the competing script
policy. This preserves the existing movement loader and replication paths.
The falsifiable check is a TDM client profile event with `preset=source`
and source speed matching the JSON. Roll back the specific edits below if
that check fails. The durable decision is in
`docs/specs/gamemodes/luau-authored-teamdeathmatch.md` under
`R-TDM-LUAU-MOVEMENT-01`.

## Exact changes

- `config/gamemodes/tdm.json:254` and the live project's
  `WorldProjects/tdm-luau/working/mode.json:240`
  changed `"movement_preset": ""` to `"movement_preset": "source"`.
- `scripts/modes/tdm/init.luau:2-5,303-308,797-800` and the live project's
  `working/scripts/tdm.luau` received the same edits. The capability
  `motion.set_policy` became `motion.clear_policy`. The following block was
  removed from `CONFIG` and the movement values now come from the preset.

```lua
    movement = {
        mode = "mimita",
        ground_speed = 18.0,
        ground_acceleration = 140.0,
        ground_deceleration = 90.0,
        friction = 0.25,
        air_control = 0.35,
        air_acceleration = 55.0,
        jump_velocity = 19.5,
        gravity = -58.0,
        max_fall_speed = 400.0,
        crouch_speed = 9.0,
        dash = true,
        down_dash = true,
    },
```

The former call `mimita.motion.set_policy({ movement = CONFIG.movement })`
was replaced by `mimita.motion.clear_policy()` guarded by
`movementPolicyCleared`. The ready log now says
`movement_preset=source` instead of `policy_revision=` and a revision.
The source header now says `TDM selects the source movement preset in mode.json.`
- `docs/specs/gamemodes/luau-authored-teamdeathmatch.md:74-92` changed
  `The TDM Luau project owns the movement tuning applied to players and NPCs`
  to `TDM selects the existing source movement preset through the mode's
  movement_preset setting`, with proof requirements and a decision log.
- New issue `issue-cf822be7f4c9` records the crash and its evidence. No prior
  text existed in the issue file.

## Evidence

Run `20261231_192409`, generation 1760, EXE
`d0284707dd94b823377769dcf112c5eb173de01b7491ebbfb2bc5f740dd4556c`:
client journal `logs/2026-12-31/20261231_192409/client-01/events.jsonl`
reported TDM active and `client.movement.profile.applied` with
`preset=source`, ground speed 20 and jump velocity 23.1. The server journal
reported `bloodtest.movement.profile.applied` with source and
`luau.motion.policy_cleared` with cleared=false on startup. The run was
stopped through the dev-loop after inspection. JSON parsing with comments
and script checks passed. Effective displacement and human feel remain
unverified. No native code changed, so no compile was requested.

The reported client crash was PID 3780 in run `20261231_191530`. Its
`process.crash` event records access violation 0xc0000005 at
`game-g1760.dll+0x184578`. The matching generation map places this in
unique_ptr move assignment within audio voice vector erase, called by
`audioUpdate`. The cause of the invalid access remains unknown. Report
and dump are in `.dev/crashes/20261231_191530/`. Issue
`issue-cf822be7f4c9` tracks further investigation.

## Remaining

A running server may retain its mode definition until TDM is started again.
The observer did not establish that the user's remaining client had applied
the new preset. No visual or human acceptance was performed. The crash
has not been fixed or reproduced.
