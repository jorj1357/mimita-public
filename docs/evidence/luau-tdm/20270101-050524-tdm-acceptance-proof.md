# Integrated TDM acceptance proof — 2027-01-01

Issue: `issue-734b62c71cd1`. Rules: `R-TDM-LUAU-HOST-01`,
`R-TDM-LUAU-LIFECYCLE-01`, `R-TDM-LUAU-HUD-01`.

## Identity

- Game generation **1790** (`build/game/generation-1790/game-g1790.dll`),
  build request `build-request-e768f31d39ce`, attempt
  `game-dll-20270101T042520049000Z-49373b` (compiled 2 TUs, total 212.139 s,
  slowest `src/luau/luau-script-host.cpp` 119.256 s, link 28.707 s).
- Isolated run **`20270101_050524`** (`tdm-validation`, launch mode 41,
  client-01 + client-02), world project root isolated to
  `C:\mimita-v9\.dev\tdm-acceptance-worldprojects-v2` containing authored
  fixture project `creator_tdm_map_proof_v1` (copied from the validated local
  project). No shared/default WorldProjects working scripts were modified.
- TDM server script hash
  `9d05d1a4487be3f4ac45f22ead3b27db65856741fab9e9ed64abead22bd2a2d3`
  (`scripts/modes/tdm/init.luau`; includes `game.project_maps` candidate
  enumeration and the expired-vote phase fix in shared tree).
- TDM client baseline hash
  `b0670ca6e30789272f6d2e2a2fbe62ad7d7e022c24672f7653cee738f2f0a41f`;
  live-edited working script hash
  `44068bee4d91eac9c51a9da4ce2b95e82e6c640ea3df57319523883257a7cff4`.
- Autonomous operator report: **17/17 steps evidenced, 0 failed**
  (`operator.json`, plan `devscripts/operator-plans/tdm_acceptance_run2_stageD_v1.json`).

## 1. Normal-menu TDM launch

In the isolated run, the existing `mainmenu` developer fixture command was used
to put client-01 on the main menu (explicit fixture, not UI input), then the
operator used **real pointer clicks** on the normal menus:

1. Main Menu `Play` at (350,406).
2. Play menu `Community Servers` at (517,490).
3. Community menu Playstyle dropdown at (811,270), then
   `Competitive++` at (811,348) (`community.preset.selected`).
4. Server preset dropdown at (811,316), then `Team Deathmatch` at (811,445)
   (`community.preset.selected {preset_id=tdm_1, mode=tdm, map=dust2cyberiav4}`).
5. `START SELECTED PRESET` at (752,412).

Journal events on client-01:

- `community.preset.launch_requested {preset_id=tdm_1, mode=tdm,
  map=dust2cyberiav4}` at `2027-01-01T05:06:29.476Z`.
- `network.gui-server.launch {selected_port=1357, server_pid=11652}` at
  `05:06:29.486Z`; GUI server journal
  `logs/2027-01-01/20270101_050524/server-gui-43307791/events.jsonl`.
- `network.gui-server.local-gameplay-ready` at `05:06:32.178Z`.
- Client-01 `network.mode.active {mode=tdm, map=dust2cyberiav4,
  phase=active, participant_count=10}` at `05:06:41.239Z`.
- Operator screenshots: `screenshots/client-01-menu_scan_main-tdm_main_menu_scan.png`,
  `...menu_click_play...`, `...menu_click_community...`,
  `...menu_select_competitive_plus...`, `...menu_select_tdm_preset...`,
  `...menu_launch_tdm_preset...`, `...menu_wait_hosted_tdm_active...`.

## 2. Two-client match, HUD, scoreboard and results

- Client-02 was connected to the GUI-hosted TDM server using the existing
  `agent.join 127.0.0.1:1357` terminal fixture at `05:06:56.292Z`
  (`helper_join_client02.json`); `network.connection-state.changed
  {to=Connected, server_address=127.0.0.1:1357}` at `05:06:56.330Z`, and
  `network.mode.active {mode=tdm, map=dust2cyberiav4, phase=active,
  participant_count=11}` at `05:06:56.563Z`.
- Both clients received the Luau TDM HUD continuously: `tdm.hud.state`
  script events client-01 **1745**, client-02 **1678**.
- Real Tab input on client-01 emitted `tdm.scoreboard.toggled {open=true,
  row_count=11, phase=active, round=1}` at `05:08:12.611Z` and
  `{open=false}` at `05:08:25.051Z`; captured again on the project map at
  `05:16:21.431Z` (`open=true row_count=10`). Clips `scoreboard-host/remote`,
  `project_scoreboard-host/remote`; screenshots in `screenshots/`.
- Results overlays were shown on both clients (`tdm.results.shown` with
  matching round/scores/winner fields; 4 captured events each); the
  results watcher captured round 6 `{winner_team=1, winner_text="BLUE WINS",
  red_score=12, blue_score=26, goal=30, remaining_seconds=5}` on both
  clients at `05:20:31.790Z` / `05:20:31.796Z`, with 5 synchronized frames
  per client (`results_watcher.json`; clips `results-host/remote`).
- Invalid live-edit retention and restart persistence were proven on
  generation 1788 in run `20270101_042113`/`042611`
  (`docs/evidence/luau-tdm/20270101-042113-tdm-hud-proof.md`), still valid for
  the same client script baseline.

## 3. Live script editing

- Client-01 terminal fixture `worldproject script-save tdm-luau tdm-client
  scripts/tdm-client.luau -- ...` replaced the working client script with
  baseline plus `local HUD_TITLE = "TEAM DEATHMATCH LIVE 1790"` and a
  one-line `mimita.ui.notify("TDM vote open ...")` marker for the vote-open
  watcher (`helper_live_edit.json`).
- Both clients reloaded the edited script
  `b0670ca6... → 44068bee...`: client-01 `luau.script.reloaded` at
  `05:08:47.378Z`, client-02 at `05:08:47.355Z`.
- Both clients emitted `tdm.hud.state` with `title=TEAM DEATHMATCH LIVE 1790`
  (client-01 1467 events, client-02 1431 events). Operator step
  `tdm_live_edit_capture` captured both framebuffers; clips
  `live_edit-host/remote`.

## 4. Authored-project map picker, vote and project map switch

- Server `luau.game.map_vote_opened` at `05:14:33.319Z` listed
  `candidates=["dust2cyberiav4","mimita-verticaltdm","funworld3",
  "project:creator_tdm_map_proof_v1"]`; client-01 vote-open presentation
  marker fired at `05:14:33.330Z`.
- The vote watcher immediately sent the existing operator client command
  `agent.gui_button tdm-client:tdm-hud:tdm_vote_4 click` (sent
  `05:14:33.441Z`). Client-01 emitted real pointer
  `gui.button.clicked {widget_id=tdm_vote_4, input=pointer,
  text="4. AUTHORED PROJECT: creator_tdm_map_proof_v1  [0 votes]"}` at
  `05:14:33.470Z`.
- Server `luau.game.map_vote_cast {map="project:creator_tdm_map_proof_v1",
  player_id=1, total_votes=1}` at `05:14:33.493Z`.
- Expired vote resolved: `luau.game.map_vote_result
  {selected_map="project:creator_tdm_map_proof_v1", reason=plurality}` at
  `05:14:41.981Z`; `luau.game.request_map {map=project:creator_tdm_map_proof_v1,
  accepted=true, round=5}` same timestamp; `map.swap.applied {map=
  "project:creator_tdm_map_proof_v1", base_world=arena1, project_id=
  creator_tdm_map_proof_v1, spawn_points=3, map_version=3}` at
  `05:14:43.974Z`.
- Both clients reached `network.mode.active {mode=tdm,
  map="project:creator_tdm_map_proof_v1", phase=active,
  participant_count=10|11}` at `05:14:44.865Z` (client-01) and
  `05:14:44.873Z` (client-02). HUD state then carried the project map
  (client-01 191 events, client-02 196 events).
- Earlier in the same run, a zero-vote vote resolved to
  `mimita-verticaltdm` at `05:09:54.243Z`, `request_map` accepted and
  `map.swap.applied mimita-verticaltdm` at `05:09:58.167Z`, confirming the
  expired-vote fix for rotation too.
- Clips `vote_project-host/remote` (real pointer vote + tally) and
  `project_map-host/remote` (both clients active on the authored project map).

## Evidence artifacts

- Published under `docs/evidence/luau-tdm/20270101-050524/`:
  `operator.json`, `acceptance_summary.json`, `vote_watcher_final.json`,
  `results_watcher.json`, `helper_join_client02.json`,
  `helper_live_edit.json`, `screenshot-copies.json`, synchronized MP4 clips
  (`active_hud`, `scoreboard`, `live_edit`, `vote_project`, `project_map`,
  `project_scoreboard`, `results` for host/remote), and `screenshots/` PNGs.
- Raw run journals remain under
  `logs/2027-01-01/20270101_050524/` (server-01, client-01, client-02,
  server-gui-43307791).
- No `luau.script.failed`, `luau.api.denied` or crash directory entries were
  observed in this run; `crashes/` is empty.

## Limits

- Human visual acceptance remains open; these are sampled framebuffer
  screenshots/frames, not human desktop review.
- Test-harness command fixtures were used: `mainmenu` to reach the main menu,
  `agent.join` for client-02, and `worldproject script-save` for the live
  edit. All menu selection, Tab scoreboard, and vote-button actions were real
  pointer/key input through the shared input owner.
- The time-critical vote click was sent by the vote watcher through the same
  operator client command queue (`parallel_test_runs.queue_parallel_command`,
  same path `agent-operator.py` uses) because rebuilding the full operator
  report between steps exceeded the 8-second vote window; the operator CLI
  still produced the 17/17 report for all other plan steps. Evidence is split
  honestly between `operator.json` and `vote_watcher_final.json`.
- Unresolved intermittent Play Test host crash remains tracked separately on
  `issue-55883d1dde58`; this run made no crash claim.
