# Final integrated TDM acceptance — 2027-01-01

Issues: `issue-734b62c71cd1` (TDM Luau HUD/map vote), `issue-968b4a30abcf`
(Luau snapshot reassembly), `issue-eb1310e3795e` (bounded terminal command
evidence), `issue-3eb6fc359e3d` (atomic world-project script replacement).
Rule: `R-TDM-LUAU-HUD-01`.
Status: **PASS** on pinned generation **1793**, run **`20270101_081122`**;
human visual acceptance remains open.

## Identity and pinned artifacts

- Game generation **1793** (`build/game/generation-1793/game-g1793.dll`,
  SHA-256 `f476efdf0e4220384057d23e6e8b42af1e5bc5b6c26e82d7a8e02f3fdde147c7`),
  build request `build-request-06051b536f14` by `mimita-continuation` (carries
  forward the fixes first published in generations 1791 [snapshot/terminal]
  and 1792 [world-project atomic replacement]).
- Isolated root dev-loop run `20270101_081122`, profile `tdm-validation`,
  launch mode `30` (`atdm` bootstrap), visible two-client run; executable
  artifact `2026-12-31T07-40-12.041170Z` (`mimita.exe` SHA-256
  `d0284707dd94b823377769dcf112c5eb173de01b7491ebbfb2bc5f740dd4556c`).
- Generation pinning: `server-01`, `client-01`, and `client-02` all report
  `run.started game_generation=1793` with zero `game.generation.swap_begin`
  and zero `network.hotswap.suspend` events. Client-02 received the pinned
  DLL/private ready manifest through the `issue-1540e405a223` workaround
  (`MIMITA_GAME_DLL`, `MIMITA_GAME_READY=<run>/game-ready.json`).
- Isolated world-project root
  `C:\mimita-v9\.dev\tdm-final-acceptance-worldprojects` with authored fixture
  `creator_tdm_map_proof_v1` (map-only project; empty scripts) and the seeded
  default `tdm-luau` runtime project. Repo defaults were **not** modified.
  Baseline server hash `9d05d1a4487be3f4ac45f22ead3b27db65856741fab9e9ed64abead22bd2a2d3`
  (`scripts/modes/tdm/init.luau`); baseline client hash
  `b0670ca6e30789272f6d2e2a2fbe62ad7d7e022c24672f7653cee738f2f0a41f`
  (`scripts/modes/tdm/client.luau`).
- Autonomous operator report: **34/34 steps evidenced, 0 failed**
  (`docs/evidence/luau-tdm/20270101_081122-operator.json` / `.md`).

## Default timings (no fixture tuning)

The round used the repo default TDM timings:

- active phase `time_limit_seconds=180`, `goal=30` on both clients;
- default `results_seconds=5` (`tdm.results.shown` `remaining_seconds=5`);
- default map vote duration `8.0` seconds (`luau.game.map_vote_opened
  duration_seconds=8.0`, candidates `["dust2cyberiav4", "mimita-verticaltdm",
  "funworld3", "project:creator_tdm_map_proof_v1"]`).

## Observed flow and proof

### 1. Normal menu launch (operator pointer input)

Operator steps `tdm_menu_observe` through `tdm_preset_launch` clicked
Main Menu `Play` -> `Community Servers` -> `Competitive++` ->
`Team Deathmatch` -> `START SELECTED PRESET`. Client-01 emitted
`community.preset.launch_requested {preset_id=tdm_1, mode=tdm,
map=dust2cyberiav4, category=Competitive++}` at `2027-01-01T08:12:06.512Z`
and `network.gui-server.launch {selected_port=1357, server_pid=26716,
server_instance_id=server-gui-54444826}` at `08:12:06.524Z`. The GUI TDM server
loaded the default bundled scripts (`luau.tdm.project_loaded
script_hash=9d05d1a4...`, `client_script_hash=b0670ca6...` at
`08:12:08.928Z`). Client-01 joined and loaded the Luau HUD; operator
`tdm_client02_join` (`agent.join 127.0.0.1:1357`) joined client-02.

### 2. Two-client HUD and scoreboard

Both clients reached active TDM on `dust2cyberiav4` and emitted
`tdm.hud.state`. Operator captures `tdm_hud_active_both`,
`tdm_scoreboard_open_a`/`scan_a`/`close_a` (client-01 Tab) and
`tdm_scoreboard_open_b`/`close_b` (client-02 Tab) are evidenced with
screenshots and synchronized clips (`two-client-host-active`,
`two-client-remote-active`, `scoreboard-*`).

### 3. Atomic replacement failure preservation and live edits

- **Forced replace failure (`issue-3eb6fc359e3d`)**: with the readable
  `working/scripts/tdm-client.luau` held open by the driver, a 25,197-byte
  `worldproject script-save` attempt (request `parallel-969716ff45f8451b`)
  was rejected at `code_editor.script.save_rejected {phase=validate,
  source_hash=ce17f9b9..., rollback_result=true}` at
  `2027-01-01T08:12:31.297Z`. Readable hash before/after remained baseline
  `b0670ca6...`, `scripts.json` bytes were unchanged, and no temp leftovers
  remained. (Observed diagnostic detail: the rejection reason string reports
  `atomic replace failed (win32=0)` because the existing shared owner reads
  `GetLastError` after temp cleanup; preservation behavior is correct.)
- **Valid live edit**: operator step `tdm_live_edit_valid` sent the same
  25,197-byte `worldproject script-save` command (edited title
  `TEAM DEATHMATCH FINAL ACCEPT`, hash `e3415588...`). Both
  `terminal.command.received` and `terminal.command.resolved` carry the
  bounded argument summary `<omitted 25128 bytes fnv1a64=9937a565e236a716>`
  under correlation `parallel-ccc2cacd20f948fb`, and both clients loaded the
  edited script (`luau.script.loaded source_hash=e3415588...`) at
  `08:12:31.751Z` (client-02) and `08:12:31.767Z` (client-01). Both HUD states
  then carried `title=TEAM DEATHMATCH FINAL ACCEPT`. Captured in `live-edit-*`
  clips/screenshots.
- **Invalid edit retention**: operator step `tdm_live_edit_invalid` saved a
  deliberately broken script; both clients emitted `luau.script.failed
  phase=compile reason=compile_error` at `08:12:36.093Z`/`.100Z` with
  `active_hash=e3415588...`, retaining the last valid VM. Captured in
  `invalid-retained-*`.
- **Restore valid edited**: operator step `tdm_restore_edited_after_invalid`
  restored valid edited working source (`working_has_edited_hash=true`,
  readable hash `e3415588...`).

### 4. Results, authored-project vote, and map switch

- Results phase on both clients at `2027-01-01T08:15:18.200Z` (client-02) and
  `08:15:18.206Z` (client-01): `tdm.results.shown {round=1, red_score=18,
  blue_score=23, goal=30, winner_team=1, winner_text="BLUE WINS",
  remaining_seconds=5}`. Captured in `results-host/remote`.
- Vote window rendered at `08:15:23.230Z` (`gui.rendered
  widget_id=tdm_vote_window`). Operator step `tdm_vote_authored_project`
  executed a real pointer `agent.gui_button
  tdm-client:tdm-hud:tdm_vote_4 click` (step evidenced, `gui.button.clicked`
  consumed). Client-01 emitted `tdm.vote.requested {map="project:creator_tdm_map_proof_v1",
  candidate_index=4, sent=true}` at `08:15:23.766Z`; server-gui emitted
  `luau.game.map_vote_cast {map="project:creator_tdm_map_proof_v1",
  player_id=1, total_votes=1}` at `08:15:23.775Z` (within the default 8s
  window; no rejection). Captured in `vote-project-host/remote`.
- Vote result `luau.game.map_vote_result {selected_map="project:creator_tdm_map_proof_v1",
  reason=plurality, total_votes=1}` and accepted `luau.game.request_map` at
  `08:15:31.210Z`; `map.swap.applied {map="project:creator_tdm_map_proof_v1",
  project_id=creator_tdm_map_proof_v1, spawn_points=3, map_version=1}` at
  `08:15:31.441Z`. Both clients reached `network.mode.active` on the authored
  project map at `08:15:32.227Z` (client-01) and `08:15:32.228Z` (client-02),
  with HUD state `map=project:creator_tdm_map_proof_v1`. Captured in
  `project-map-host/remote` and `project-scoreboard-host/remote`.

### 5. Client-02 reconnects (project map and baseline)

- **Reconnect 1 (edited project script on project map)**: operator
  `tdm_reconnect1_leave` (`agent.leave`), client-02 disconnect sent
  `08:15:48.118Z`, operator `tdm_reconnect1_join` joined at `08:15:50.084Z`,
  `luau.remote_project.received {project_id=tdm-luau, applied=true}` at
  `08:15:50.073Z`, and HUD state at `08:15:50.294Z` carried
  `source_hash=e3415588...`, `map=project:creator_tdm_map_proof_v1`,
  `title=TEAM DEATHMATCH FINAL ACCEPT`. Captured in `reconnect1-*` and
  `reconnect2-*`.
- **Baseline restore**: operator long save `tdm_restore_baseline` restored
  repo baseline `b0670ca6...`; both clients reloaded it at
  `08:15:59.868Z`/`.875Z`; captured in `baseline-restored-*`.
- **Reconnect 2 (baseline script on project map)**: client-02 disconnected at
  `08:16:05.592Z`, rejoined at `08:16:07.544Z`, received remote project at
  `08:16:07.537Z`, and HUD state at `08:16:07.798Z` carried
  `source_hash=b0670ca6...`, `map=project:creator_tdm_map_proof_v1`,
  `title=TEAM DEATHMATCH`. Captured in `reconnect2-*`.
  (Rejoining with the same active script hash reuses the active script; HUD
  state hash/title is the active-version proof, so no duplicate
  `luau.script.loaded` event is required.)

### 6. Audits

- Luau snapshot assembly: `luau.snapshot.rejected=0` and
  `luau.snapshot.superseded=0` on both clients; `luau.remote_project.received`
  7 (client-01) and 11 (client-02), including late join and both reconnects.
- Temporary-file adoption: `code_editor.external_file.detected` events for
  temp/hidden files on server-gui = **0**.
- Long-command evidence: bounded args on received/resolved verified for the
  operator live-edit request correlation; operator packet step
  `tdm_live_edit_valid` is evidenced (requested/delivered/consumed present).
- Generation pin: all three processes started on 1793 with zero swap/hotswap
  suspend events; `crashes/` directory empty.

## Evidence artifacts

- `docs/evidence/luau-tdm/20270101_081122-final-integrated-acceptance.json` —
  full driver report (verdict `pass`).
- `docs/evidence/luau-tdm/20270101_081122-operator.json` / `.md` — 34/34
  evidenced autonomous operator packet (menu, joins, HUD/scoreboard, live
  edits, restore, results, vote, project map, reconnects, baseline restore).
- `docs/evidence/luau-tdm/20270101_081122-driver.py`,
  `20270101_081122-plan-menu.json` — acceptance driver and menu plan.
- `docs/evidence/luau-tdm/20270101_081122-package.json` — screenshot/clip
  manifest: 26 synchronized MP4 clips + per-clip JSON sidecars and 42 copied
  final screenshots under `20270101_081122/`.
- Raw journals: `logs/2027-01-01/20270101_081122/` (`client-01`,
  `client-02`, `server-01`, `server-gui-54444826`, `dev-loop`, `evidence`).

## Limits and follow-ups

- Human visual acceptance of the HUD, vote window, results overlay, and
  project map remains for user review; these are sampled framebuffer
  screenshots/frames, not human desktop review.
- `issue-1540e405a223` remains open as the root test-run pinning fix in
  `devscripts/dev_loop/parallel_test_runs.py`; this run used the pinned
  client-02 environment workaround and verified zero swaps.
- Host Play Test crash `issue-55883d1dde58` remains open and tracked
  separately; this run observed no crash (`crashes/` empty) and makes no crash
  fix claim.
- Forced-lock rejection reason string `win32=0` is a diagnostic gap in
  `MimitaPaths::writeTextAtomic` (error captured after temp cleanup); file
  preservation and later successful save are proven.
