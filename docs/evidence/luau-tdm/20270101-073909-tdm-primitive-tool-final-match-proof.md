# Final two-client TDM match — playable primitive character + authored Primitive Pulse Tool — 2027-01-01

Issues: `issue-734b62c71cd1`, `issue-e449b56a4e8b`,
`issue-1540e405a223` (new: isolated-run generation pinning / hot-swap defect),
`issue-55883d1dde58` (host crash), `issue-968b4a30abcf` (late-join snapshot).
Rules: `R-TDM-LUAU-HOST-01`, `R-TDM-LUAU-LIFECYCLE-01`, `R-TDM-LUAU-HUD-01`,
`R-MAP-EDITOR-AUTHORED-ACTOR-01`, `R-MAP-EDITOR-ITEM-01`.

## Identity and fixture

- Baseline generation **1790** (`build/game/generation-1790/game-g1790.dll`,
  sha256 `000b45fe0d600b8e06c1811513a33e5261e3a544ad02293b163ee28f19b59a20`),
  executable build `2026-12-31T07:40:12.041170Z:d0284707dd94b823377769dcf112c5eb173de01b7491ebbfb2bc5f740dd4556c`.
  Prior integrated TDM baseline proof remains
  `docs/evidence/luau-tdm/20270101-050524-tdm-acceptance-proof.md`.
- Isolated run **`20270101_073909`** (`tdm-validation`, launch mode 41,
  server-01 + client-01 + client-02), sandbox WorldProjects root
  `C:\mimita-v9\.dev\tdm-final-worldprojects` via `MIMITA_WORLD_PROJECTS`.
  No shared/default WorldProjects or repository source was modified for the
  fixture.
- Sandbox `tdm-luau` working project:
  - `map.json` replaced by the 8-part playable primitive character
    (`player_character`) plus authored Tool fixture from
    `game_authoring_actor_correctness_v1` (`character_tool_model` attachment,
    `player_character_inventory_1` revolver slot 1).
  - Sandbox-only `tdm-main` tuning hash
    `d406fe415da4677c365bb37b601db14d3a941d1273a8e9dbfc8953ec6545e979`:
    `time_limit_seconds=60`, `results_seconds=15`, `beam.enabled=false`
    (so the authored Tool slot is usable instead of TDM beam auto-equip),
    `maps={"project:tdm-luau"}`. Native TDM roster still produced 10
    participants (2 humans + 8 NPCs).
  - `tdm-client` hash
    `b0670ca6e30789272f6d2e2a2fbe62ad7d7e022c24672f7653cee738f2f0a41f`
    (baseline); `attach_tool_script_client` hash
    `e16b397f5b16c72e1195f8723eca6fa37f210d2606602c0ce0472337831a7625`;
    server attachments `attach_anim_script` hash
    `cd81a231bbd8aa3ac09e43a1c9f77e359810cb57ead449330509fcb2c3981989` and
    `attach_tool_script_server` hash
    `cbda6f7b805741843a3ca17a451db36295a7db359911a2abb35c59dd80557060`.

## Generation 1790 pinning (critical caveat)

Pinned runs `20270101_065944` and `20270101_072049` did **not** stay on
generation 1790: `--start-test-run` copies the global `build/game/ready.json`
(latest published generation) into the run-private `game-ready.json`, and
`--start-test-client` omits `MIMITA_GAME_DLL`/`MIMITA_GAME_READY`, so server,
client-01 and client-02 hot-swapped to generations 1791/1792 mid-run. In
`20270101_072049`, client-02 swapped 1791→1792 at `07:23:48.068Z` and stopped
`tdm-client`/`attach_tool_script_client` at `07:23:48.077Z` without reloading
them; its HUD reverted to native fallback. Details:
`20270101-072049-065944-hotswap-defect.json`; new issue
`issue-1540e405a223`.

Run `20270101_073909` used a documented workaround: the launcher overwrote the
run-private `game-ready.json` with a pinned gen-1790 manifest before the host
watcher started, and client-02 received `MIMITA_GAME_DLL=...generation-1790...`
plus `MIMITA_GAME_READY=<run>/game-ready.json` through the environment inherited
by `--start-test-client`. Result (`generation_pinning.json`):

- server-01, client-01, client-02 `run.started` all report
  `game_generation=1790`, `game_dll=...game-g1790.dll`; all report
  `module.host.started module_set_hash=10602386045715094454 modules=8`.
- Zero `game.generation.swap_begin`/`old_shutdown` events in all three journals
  for the entire run (`07:39:10Z`–`07:46:37Z`), despite newer published
  generations on disk.
- The debug overlay line `GEN: 1792` in the captured frames is
  `perf-accounting`'s `publishedGeneration` (newest `build/game/current.json`),
  not the active loaded module; active logs above prove gen 1790 stayed loaded.

## Pre-match verification of remaining crash/network issues

- **Crash soak on gen 1790** (`20270101_063814`,
  `docs/evidence/crashes/20270101_063814-host-stale-soak-gen1790.json`):
  host Play Test project open + client-02 join accepted `06:38:57.185Z`;
  client-02 killed `06:39:28.422Z`; host recorded stale at `06:39:31.201Z`
  (silence 2517 ms) and lost/hard-timeout at `06:39:38.686Z` (silence
  10002 ms); host process remained alive through `06:40:12.740Z` with 40891
  events, no `process.crash`, crash dir empty. Verdict
  `no_crash_observed`. Unresolved Play Test host crash remains open on
  `issue-55883d1dde58`.
- **Network late-join snapshot check on gen 1790** (`20270101_064043`,
  `docs/evidence/luau-tdm/20270101-064043-network-latejoin-verification.json`):
  client-02 received `luau.remote_project.received {bytes=21001,
  script_count=2}` at `06:41:32.315Z` and loaded
  `attach_tool_script_client` + `tdm-client` at `06:41:32.355/356Z` with no
  `luau.snapshot.rejected/superseded` or script failures in that single
  attempt. Intermittent snapshot assembly issue remains open on
  `issue-968b4a30abcf`; not fixed here.
- In final match run `20270101_073909`: zero `luau.script.failed`, zero
  `luau.api.denied`, zero `process.crash`, empty `crashes/` directory.

## Final match evidence (run `20270101_073909`)

1. **Project map swap and two-client adoption**
   - Server `luau.game.request_map {accepted=true, map="project:tdm-luau",
     world_id=tdm-luau, round=3, source_hash=d406fe41…}` at
     `07:40:51.175Z`; `map.swap.applied {map="project:tdm-luau",
     project_id=tdm-luau, base_world=arena1, spawn_points=3}` at
     `07:40:51.615Z`.
   - Server loaded attachments `attach_anim_script` on `player_character`
     and `attach_tool_script_server` on `character_tool_model` at
     `07:40:51.651/652Z`.
   - Both clients loaded `attach_tool_script_client` + `tdm-client` at
     `07:39:21.594Z` (client-01) / `07:39:49.870Z` (client-02) with the
     hashes above and reached `network.mode.active {map="project:tdm-luau",
     mode=tdm, stage=active}` at `07:40:52.461Z` (client-01) and
     `07:40:52.472Z` (client-02), again in rounds 3–5 through
     `07:45:14.108Z`.
2. **Playable primitive character on both clients**
   - Each client emitted `client.player.primitive.bind` 3 times: local
     `built=true parts=8 names=[antenna, ghost_hat, head, leftArm, leftLeg,
     rightArm, rightLeg, torso]` and remote `part_count=8`
     (`07:40:51.727–07:40:52.149Z` client-01; `07:40:51.730–07:40:52.107Z`
     client-02).
   - Server `attach_anim_script` logged `playable_character.anim.claim` for
     players 1 and 2 with `node_count=8` and the same 8 nodes
     (`events-0019.jsonl`); both clients logged thousands of
     `anim.primitive.pose.applied` / `anim.primitive.rig.pose.applied` events.
   - Visible in clips/screenshots `hud-host/remote`, `scoreboard-host/remote`,
     `results-host/remote`: blocky 8-part primitive character with antenna and
     ghost hat in both own view and remote view.
3. **Authored Primitive Pulse Tool on both clients**
   - Both clients loaded `attach_tool_script_client` and rendered the Tool HUD
     panel `"Primitive Pulse Tool - READY / Playable Character Tool:
     Primitive Pulse"` (`primitive_tool.client_ui`: client-01 80 events,
     client-02 73 events; visible in every clip frame).
   - Both clients also rendered the Luau TDM HUD (`TEAM DEATHMATCH - ROUND 4`
     etc., `tdm.hud.state`) and server `luau.game.match_commit` scores matched.
   - Both clients used the Tool in the same active round 4 via command
     fixtures `equipweapon revolver` + `agent.shoot` (injected into the live
     client input/attack owner):
     - Server `weapon.attack.received {slot=1, request_id=1,
       weapon_def_network_id=2}` at `07:44:09.099Z` (player 1) and
       `07:44:09.132Z` (player 2), plus
       `map-editor.actor.primitive.server_boxes` using the 8-part character's
       server boxes.
     - Server `primitive_tool.use`: player 1 `wound 40 health 100→60`
       at `07:44:09.105Z`; player 2 `heal 25 health 3→28` at
       `07:44:09.136Z` (`tool=primitive_pulse`).
     - Client-01 tool frame shows floating `40` wound and sidecar health
       `100→60`; client-02 tool frame shows heal and sidecar health `3→28`.
   - Both clients executed `agent.move 1 0 30`; sidecar positions moved
     forward between `move_before`/`move_after`: client-01 y `-1.07→-10.91`,
     client-02 y `-18.48→-28.67` (x `-11.24→-12.25`).
4. **Scoreboard and results**
   - Both clients received injected Tab down/up through the live key input
     path: `tdm.scoreboard.toggled open=true round=4 row_count=10` at
     `07:44:12.600Z` (client-01) / `07:44:12.697Z` (client-02), and
     `open=false` at `07:44:14.038Z` / `07:44:14.104Z`. Synchronized frames
     show `TDM SCOREBOARD (HOLD TAB) ROUND 4 | RED 14 - 10 BLUE | ACTIVE`
     on both clients. Both humans (`NPC Dev` player 1, `TDM Primitive Client B`
     player 2) appear on RED in that round plus 3 RED NPCs and 5 BLUE NPCs.
   - Both clients showed `tdm.results.shown` for all 5 rounds, matching server
     `luau.game.match_commit phase=results` (round 1 BLUE 8–5, round 2 RED
     30–12, round 3 BLUE 19–17, round 4 RED 28–17, round 5 BLUE 30–18).
   - Final round 5: server results commit at `07:46:17.238Z` RED 18 – 30 BLUE
     (`winner_team=1`, BLUE WINS); clients emitted `tdm.results.shown` at
     `07:46:17.266Z` / `07:46:17.267Z`; synchronized pair captures
     `tdm_final2_results-frame_00..05` ran from `07:46:17.79Z` to
     `07:46:21.76Z` (within the 15 s results phase); both client clips and
     screenshots show `TDM MATCH RESULTS ROUND 5 COMPLETE BLUE WINS RED 18 - 30
     BLUE`.
5. **Synchronized capture integrity**
   - Every paired screenshot was queued to both clients and the next pair
     waited until both framebuffer sidecars existed. `pair_sync_times.json`:
     20 paired frames across `hud`, `tool`, `move`, `scoreboard`, `results`;
     pair offset **0–248 ms, mean 85.8 ms**; results pairs offset 43–169 ms.
   - 10 MP4 clips with manifests under
     `docs/evidence/luau-tdm/20270101-073909/`:
     `hud`, `tool`, `move`, `scoreboard`, `results` × `host`/`remote`.
   - 24 screenshot/sidecar files under `screenshots/` (`hud`, `tool`,
     `move_before`, `move_after`, `scoreboard`, `results` × host/remote).

## Evidence artifacts

- `docs/evidence/luau-tdm/20270101-073909-tdm-primitive-tool-final-match-proof.md`
  (this document).
- `docs/evidence/luau-tdm/20270101-073909/`: `final_summary.json`,
  `results_watcher.json`, `pair_sync_times.json`, `generation_pinning.json`,
  `20270101_072049-065944-hotswap-defect.json`, 10 MP4 clips + manifests,
  `screenshots/` 24 PNG/JSON files.
- Raw journals: `logs/2027-01-01/20270101_073909/` (server-01, client-01,
  client-02, run.json, game-ready.json).
- Supporting prior gen-1790 checks: `docs/evidence/crashes/20270101_063814-host-stale-soak-gen1790.json`,
  `docs/evidence/luau-tdm/20270101-064043-network-latejoin-verification.json`,
  `docs/evidence/luau-tdm/20270101-050524-tdm-acceptance-proof.md`.

## Remaining gaps and limits

- **Human visual acceptance remains open**; these are sampled framebuffer
  frames and automated journal evidence, not human desktop review.
- **Test-run pinning is not fixed**: `issue-1540e405a223` tracks the
  `--test-game-generation`/client-02 env/`game-ready.json` bug and the
  client-02 stale-HUD after hot-swap; the final match required the documented
  workaround. Earlier attempts `065944`/`072049` are contaminated and are not
  used as gen-1790 proof.
- **Fixture and command inputs**: map/Tool scripts live in the sandbox
  WorldProjects fixture, not shared projects; `equipweapon revolver`,
  `agent.shoot`, `agent.move`, injected Tab key, and direct screenshot queue
  are terminal/operator fixtures into live input owners, not human pointer or
  keyboard input. Tool use is the authored map script's self-targeted
  `on_attack` wound/heal; no opposing-player Tool hit was asserted. TDM beam
  auto-equip is disabled in the sandbox so the Tool slot is usable; default
  TDM beam + weapon-loadout path was not exercised here.
- **Synchronized frames are paired live framebuffers** (0–248 ms apart), not a
  single-clock frame lock; debug overlay is enabled by the dev test profile and
  its `GEN:` line shows published generation, not active DLL.
- **Open issues**: Play Test host crash `issue-55883d1dde58` remains open
  (no crash observed in gen-1790 soak/run); late-join snapshot
  `issue-968b4a30abcf` remains open intermittently (single gen-1790 check
  passed; final match had both clients load scripts with no rejection); aim
  issue `issue-eb474eb43715` is owned elsewhere and not claimed fixed.
