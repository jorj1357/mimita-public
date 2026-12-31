# Luau-authored TDM — weapons, NPC combat, map voting and two-client proof

Issue: `issue-734b62c71cd1`
Spec: `docs/specs/gamemodes/luau-authored-teamdeathmatch.md`
Date: 2026-12-28

## Published build

- Build request: `build-request-386f5dc17fb5` (approved by lua-tdm-734b for
  integration-owner)
- Build attempt: `game-dll-20261228T215545176911Z-d4bfd9`
- Published generation: `1706`
- DLL: `build/game/generation-1706/game-g1706.dll`
- DLL SHA-256: `fbaa099339f1937e152ec367cb374c68255fce2d838b8602d7f31b386cae1d82`
- Build time 1368.625 s (compile 1314.8 s, link 8.547 s, object scan 21.16 s,
  publish 2.359 s); postmortem
  `.dev/build-timings/game-dll-20261228T215545176911Z-d4bfd9.json`.
  Largest measured cause: header fanout (62 dependents for
  `network/server-player.h`, 60 for `combat/weapon-registry.h`, 33 for
  `network/server-gamemode.h`) with max queue wait 1291 s under host CPU 100%
  and 730 MB minimum free memory. Post-build dashboard launch verification
  failed on a `check-dashboard-launch.py` JSONDecodeError, not compilation or
  publish.

Included changes:
- `installApi` binds namespaces by name (generation 1705 had
  `luau.script.failed` for TDM server/client scripts because non-contiguous
  `kApiFunctions` entries overwrote `log.info` and others).
- Luau-authored weapon definitions: `weapon.define` / `weapon.clear`,
  validated `WeaponRegistry` + `WeaponConfig` overlays, hash-addressed
  `LUAU_SNAPSHOT` kind 8 replication.
- Luau NPC combat decisions: `npc.set_combat` bounded target/fire intent,
  native target-selection/fire-gate override, `npc.combat-input.applied` and
  `npc.combat-input.outcome` events.
- TDM script definitions for revolver, shotgun and rocket launcher plus
  TDM loadout assignment and map vote rotation over live-swappable maps.

## Run `20261228_224057` — clean two-client lifecycle/map-vote/pose/weapon proof

- Pinned generation 1706; profile `tdm-validation`, launch mode 41, headless,
  startup map `atdm`, gamemode `tdm`, 10 roster actors + 2 human clients.
- EXE build: `2026-12-27T19:28:18.986367Z:96df71e6d7c91deafc7d13e43603116b4b7b6df92c63e77c143836e1243b9aec`.
- Server/client journals:
  `logs/2026-12-28/20261228_224057/server-01/events.jsonl` and
  `client-01/events.jsonl`, `client-02/events.jsonl`.
- Scripts: server `scripts/modes/tdm/init.luau` hash
  `501b2afd04df19ca15f7ba5d13b30a54a232aa2dc37a73a609e238ec60ad791c`
  (this run predates the respawn-loadout follow-up), client
  `scripts/modes/tdm/client.luau` hash
  `69e0332842ba5bbd0019c6f2e57afd1cf91685ea1bb681758c4ee8eeef881b87`.
- Launcher result: `start-test-run ... --test-headless` online; second client
  `--start-test-client` online; no server crash and no `luau.script.failed`.

Server lifecycle/scoring:
- Luau `luau.game.match_commit`: intermission 0-0 -> countdown tick 600 ->
  go 781 -> active 826; Luau scores reached red 27, blue 30; results at tick
  3757 (`winner_team=1`, `match_over=true`); intermission tick 4058; countdown
  tick 4658; go tick 4839; active tick 4884.
- Team capacity/assignment fields present in commit: `team_capacity={red=5,
  blue=5}`, `team_assignment_count=1` at initial commit; full assignment map
  was committed every tick from the script.

Map voting/selection:
- `luau.game.map_vote_opened` once (initial pre-match intermission stays on
  startup map; first vote opens after round 1).
- `luau.game.map_vote_result`: selected `dust2cyberiav4` at tick 4537.
- `luau.game.request_map`: accepted `dust2cyberiav4` at tick 4538.
- Server `map.server-load-start`/`map.server-load-success` for
  `assets/maps/dust2cyberiav4.glb`; `network.mode.start` map
  `dust2cyberiav4` at tick 4658.
- `client-01` `network.mode.active`: tick 942 map `atdm`, tick 4884 map
  `dust2cyberiav4`. `client-02`: tick 1722 `atdm`, tick 4884
  `dust2cyberiav4`. Both clients received 17/20 `luau.map_vote.received`
  snapshots (active and selected result replicated).

Luau weapon definitions and replication:
- Server `luau.weapon.define` (3): revolver hash
  `77e8c2401bf1415411aadcc2636c7f45042e8601223cebb1550ca0e82c54dfda`
  (revision 3), shotgun hash
  `807956b05154faee6b5556db9de63757e9b47ef6ef25871d9aabd7c8635ca281`
  (revision 2), rocket_launcher hash
  `0375e93cf32d3eb04006a948cad700544e843e8fd93f86ec9101f3afe3af0f54`
  (revision 1).
- Both clients received `luau.weapon.definition_received` with the same three
  ids and hashes (client-01 2 events, client-02 3 events across joins).
- Native execution: 1453 `server.damage.applied` / `luau.combat.hit` rows, 65
  `luau.reward.kill` rows, 136 `weapon.action.start` rows, 23
  `server.projectile.terminal` rows including `weapon=rocket_launcher`.

NPC combat/loadout (this run):
- 11 `luau.npc.loadout` rows (3 weapons, starting `revolver`), 8874
  `luau.world.npc_combat_input` accepted rows, 8864
  `npc.combat-input.applied` and 8853 `npc.combat-input.outcome` rows; 101
  `npc.respawn` rows.
- Finding: native `respawnServerNpc` re-applied the mode default weapon set
  after respawn, so many NPCs fell back to `swordsword`/`chainsaw` despite the
  Luau loadout. Follow-up script change tracks `actor.spawn_generation` and
  re-applies the Luau loadout per life; it is outside this run's script hash
  and is validated in the follow-up run below.

Replicated Luau poses:
- `client-01`: 595 `luau.pose.received`, actors `1` (59), `2` (49),
  `1004` (1), `200000`-`200009` (58/58/58/58/58/58/58/21/21/38).
- `client-02`: 809 `luau.pose.received`, actors `1` (78), `2` (79),
  `200000`-`200009` (78/78/78/78/78/78/78/28/28/50).

## Run `20261228_225104` — respawn-aware Luau loadout and all-three-weapon execution

- Pinned generation 1706; profile `tdm-validation`, launch mode 41, headless,
  startup map `atdm`, gamemode `tdm`, server started 22:51:04Z; client-01
  online and client-02 added with `--start-test-client --run-id
  20261228_225104 --test-client-name Handoff2`; both active on `atdm`
  (client-01 tick 948; client-02 ticks 1890 and 3756).
- Journals: `logs/2026-12-28/20261228_225104/server-01/events.jsonl`,
  `client-01/events.jsonl`, `client-02/events.jsonl`.
- Scripts: server `scripts/modes/tdm/init.luau` hash
  `fb689ebf51656083d32a31b75bbc470312435695f563826e7652fcb2c4979b06`;
  client `scripts/modes/tdm/client.luau` hash
  `69e0332842ba5bbd0019c6f2e57afd1cf91685ea1bb681758c4ee8eeef881b87`.
- No server crash and zero `luau.script.failed` rows.
- Respawn-aware loadout follow-up: 24 `luau.npc.loadout` rows (3-weapon
  revolver/shotgun/rocket_launcher, starting revolver) across 14 `npc.respawn`
  rows, including the initial roster and post-respawn lives. The script now
  keys its loadout application on `actor.spawn_generation`, so native
  `respawnServerNpc` no longer leaves NPCs on sword/chainsaw defaults.
- NPC combat intent: 5104 `luau.world.npc_combat_input` rows, 5094
  `npc.combat-input.applied`, 5084 `npc.combat-input.outcome` (10 rejected at
  the roster transition).
- Authored weapon execution on the authoritative server path:
  - revolver: 168 `npc.shot` fired rows, 41 `hit_entity=true`, 9 `kill.reward`
    rows attributed to `revolver`;
  - shotgun: 101 fired rows, 34 `hit_entity=true`, 34
    `server.npc.pellet-entity-impact` rows, 4 `kill.reward` rows attributed to
    `shotgun`;
  - rocket_launcher: 68 fired rows, 68 `npc.projectile-created` rows, 64
    `world.destructible-explosion` rows, 1 `kill.reward` row attributed to
    `rocket_launcher`;
  - total 14 `kill.reward` and 14 `luau.reward.kill` rows; 4
    `server.damage.applied` / `luau.combat.hit` rows (`hitscan=3`,
    `rocket_explosion=1`).
- Weapon definition replication: server emitted 3 `luau.weapon.define` with
  hashes revolver `77e8c2401bf1415411aadcc2636c7f45042e8601223cebb1550ca0e82c54dfda`,
  shotgun `807956b05154faee6b5556db9de63757e9b47ef6ef25871d9aabd7c8635ca281`,
  rocket_launcher `0375e93cf32d3eb04006a948cad700544e843e8fd93f86ec9101f3afe3af0f54`.
  Both clients emitted `luau.weapon.definition_received` (2 events each)
  containing the same three id/hash pairs.
- Replicated Luau poses: client-01 emitted 1289 `luau.pose.received` rows
  across 12 actors (players 1/2, actor 1004, NPCs 200000-200008); client-02
  emitted 1672 rows across 11 actors (players 1/2, NPCs 200000-200008).
- Host contention: the shared host had concurrent MiMITA processes consuming
  thousands of CPU seconds; the server logged 57 `luau.tick.budget_exceeded`
  rows and the match stalled before the round timeout/results and map vote
  (only intermission/countdown/go commits were recorded). The run was stopped
  after capturing the loadout and all-three-weapon proof above. Round-1
  results/timeout, map vote and two-client map swap are proven separately by
  run `20261228_224057`. Durable extracted measurement:
  `docs/evidence/luau-tdm/20261228-225104-measure.json` (from
  `python devscripts/measure-events.py 20261228_225104 ... --out ...`).

## Other generation 1706 runs

- `20261228_222702`: partial earlier run before map candidate fix; both
  clients reached active `atdm`, pose rows 779/1727, weapon definitions
  received, 7540 `npc.combat-input.applied`, 7530 outcomes, 547 combat hits,
  49 weapon action starts, 20 kills; map vote selected `funworld` but native
  live map validation rejected it because `config/maps/funworld.json` does not
  exist (only `funworld3`), so map stayed `atdm`.
- `20261228_223131`: proved live swap to `dust2cyberiav4` applied on server
  and client-01 (active map `dust2cyberiav4`); late client-02 joined after the
  swap and launched with the stale manifest map `atdm`, so the launcher
  connection check failed. Fixed by keeping the startup map for the pre-match
  intermission and rotating after round 1.

## Remaining gaps

- Human visual observation of limb motion, weapon models/animations/effects
  and UI on the rendered client window (separate human visual claim); the
  proofs above are headless runtime journal evidence.
- Live-edit proof on this slice (script reload changes a round rule, NPC
  strategy, movement and limb pose at runtime with last-good retention).
- One unified full-duration two-client run that simultaneously completes a
  round timeout, rotates the map and exercises all three authored weapons is
  still desirable under lower host contention; the two proof runs here cover
  those slices separately on generation 1706.
- Native TDM fallback lifecycle/scoring code remains for non-Luau fallback,
  but is bypassed by the Luau-controlled early return while TDM is controlled.
- Issue `issue-734b62c71cd1` remains open until the human visual and live-edit
  acceptance requirements are met; this session does not mark it complete.
