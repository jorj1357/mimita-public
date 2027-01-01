# Normal-menu TDM two-client acceptance — 2027-01-01

Issue: `issue-734b62c71cd1`. Rule: `R-TDM-LUAU-HUD-01`.

## Identity

- Generation **1788**, pinned isolated run `20270101_052233` (visible), profile `tdm-validation` launch mode `30` bootstrap, map `atdm`; DLL `C:\mimita-v9\build\game\generation-1788\game-g1788.dll` SHA-256 `3f3101cfb71a6547cf7ff75f0e08d6120ae5baf9770798e526895142588aa68a`.
- Normal-menu path via autonomous operator: Play -> Community Servers -> Competitive++ -> preset `tdm_1` (mode `tdm`, map `dust2cyberiav4`). GUI-launched server `server-gui-44354885` pid 27388 on port `1357`.
- Operator report: `docs/evidence/luau-tdm/20270101_052233-operator.json` — status `complete`, steps 20/20 evidenced, full packet steps 20.
- Baseline client script hash `b0670ca6e30789272f6d2e2a2fbe62ad7d7e022c24672f7653cee738f2f0a41f`; live-edited hash `46408448f2964049278b28cae261a1084fec5941de4611a84e046cbb436dff3d`; baseline server script hash `9d05d1a4487be3f4ac45f22ead3b27db65856741fab9e9ed64abead22bd2a2d3`; isolated tuned server hash `a86449a525b1b63d6004e169c7eb2f7cff1b4074b0e309c483cb8ec2bd1e5adb`.

## Isolated fixture tuning (explicit)

- The isolated `.dev` world project working `tdm-main` was seeded with `time_limit_seconds=60.0`, `results_seconds=40.0`, `map_vote_seconds=45.0` instead of repo defaults 180/5/8, to keep the round/capture deterministic under a heavily loaded shared host. Repo scripts/config were not modified. The GUI server project load reports the tuned hash `a86449a525b1b63d6004e169c7eb2f7cff1b4074b0e309c483cb8ec2bd1e5adb`.

## Observed flow and evidence

- Client-01 joined the GUI TDM server (`luau.script.event` map `dust2cyberiav4` phase `intermission` source `b0670ca6e30789272f6d2e2a2fbe62ad7d7e022c24672f7653cee738f2f0a41f`).
- Client-02 joined the GUI TDM server at `2027-01-01T05:24:05.005Z`; remote project received `2027-01-01T05:24:04.732Z`; HUD state map `dust2cyberiav4` phase `intermission`.
- Actual GUI-server active HUD state on both clients: client-01 `{'wall_time': '2027-01-01T05:24:10.247Z', 'tick': 3086, 'local_player_id': 1, 'red_score': 0, 'blue_score': 0, 'phase_timer_seconds': 60}`; client-02 `{'wall_time': '2027-01-01T05:24:10.250Z', 'tick': 3133, 'local_player_id': 2, 'red_score': 0, 'blue_score': 0, 'phase_timer_seconds': 60}`.
- Correction note: raw operator report `active_state.client02` matched the bootstrap server's stale `atdm` active event at 2027-01-01T05:24:03.141Z because that wait predicate did not filter map; the GUI journal events above and the `tdm_hud_active_both` screenshots/clips prove both clients active on `dust2cyberiav4`.
- Operator `tdm_menu_observe`: `evidenced`, images 1, frames 0.
- Operator `tdm_menu_play`: `evidenced`, images 1, frames 4.
- Operator `tdm_play_menu_observe`: `evidenced`, images 1, frames 0.
- Operator `tdm_community_click`: `evidenced`, images 1, frames 6.
- Operator `tdm_preset_category_open`: `evidenced`, images 1, frames 2.
- Operator `tdm_preset_category_competitive`: `evidenced`, images 1, frames 2.
- Operator `tdm_preset_dropdown_open`: `evidenced`, images 1, frames 2.
- Operator `tdm_preset_select_tdm`: `evidenced`, images 1, frames 2.
- Operator `tdm_preset_launch`: `evidenced`, images 1, frames 0.
- Operator `tdm_hud_active_both`: `evidenced`, images 2, frames 8.
- Operator `tdm_scoreboard_open_a`: `evidenced`, images 2, frames 6.
- Operator `tdm_scoreboard_scan_a`: `evidenced`, images 2, frames 0.
- Operator `tdm_scoreboard_close_a`: `evidenced`, images 2, frames 1.
- Operator `tdm_scoreboard_open_b`: `evidenced`, images 1, frames 2.
- Operator `tdm_scoreboard_close_b`: `evidenced`, images 1, frames 1.
- Operator `tdm_results_both`: `evidenced`, images 2, frames 4.
- Operator `tdm_vote_unlock_cursor`: `evidenced`, images 1, frames 2.
- Operator `tdm_vote_click_1`: `evidenced`, images 2, frames 4.
- Operator `tdm_live_edit_capture`: `evidenced`, images 2, frames 8.
- Operator `tdm_invalid_retained_capture`: `evidenced`, images 2, frames 6.
- Results overlay shown on both clients at `2027-01-01T05:25:10.262Z` / `2027-01-01T05:25:10.263Z`: round 1, winner_text `STALEMATE`, score 4-4, remaining 40s.
- Tab scoreboard on client-01 and client-02 via operator `agent.input key TAB down/up`; screenshots/clips captured.
- Map vote pointer click after real `L` key: client `gui.button.clicked` widget `tdm_vote_1` opened `1` map `dust2cyberiav4` sent `True`; server `luau.game.map_vote_cast` accepted (`player_id` 1, total_votes 1), rejected event `None`.
- Valid live edit: save completed; client-01 `luau.script.loaded` hash `46408448f2964049278b28cae261a1084fec5941de4611a84e046cbb436dff3d`; client-02 `luau.script.loaded` hash `46408448f2964049278b28cae261a1084fec5941de4611a84e046cbb436dff3d`; HUD title `TEAM DEATHMATCH LIVE 2` on both.
- Invalid live edit rejected on both clients: `luau.script.failed` / `luau.script.failed` active hash `46408448f2964049278b28cae261a1084fec5941de4611a84e046cbb436dff3d`, error `scripts/tdm-client.luau:464:1: Incomplete statement: expected assignment or a function call`.
- Valid edited script remains after rejected edit: working hash `46408448f2964049278b28cae261a1084fec5941de4611a84e046cbb436dff3d`, retained title `TEAM DEATHMATCH LIVE 2`.
- Baseline client script restored after acceptance: save completed; client-01 reload hash `b0670ca6e30789272f6d2e2a2fbe62ad7d7e022c24672f7653cee738f2f0a41f`.

## Clips (docs/evidence/luau-tdm/)

- `20270101_052233-invalid-retained-host.mp4`
- `20270101_052233-invalid-retained-remote.mp4`
- `20270101_052233-live-edit-host.mp4`
- `20270101_052233-live-edit-remote.mp4`
- `20270101_052233-menu-community.mp4`
- `20270101_052233-menu-play.mp4`
- `20270101_052233-results-host.mp4`
- `20270101_052233-results-remote.mp4`
- `20270101_052233-scoreboard-host.mp4`
- `20270101_052233-scoreboard-remote-view.mp4`
- `20270101_052233-two-client-host-active.mp4`
- `20270101_052233-two-client-remote-active.mp4`
- `20270101_052233-vote-host.mp4`
- `20270101_052233-vote-remote.mp4`

## Screenshots

- 28 final operator screenshots copied under `docs/evidence/luau-tdm/20270101_052233/`.
- Full frame sampling + sidecars and journals remain in the run directory `logs/2027-01-01/20270101_052233/` (client-01, client-02, server-01, server-gui-44354885, evidence).

## Limits

- Isolated acceptance used the documented fixture tuning above; repo TDM config remains default 180/5/8.
- No human visual acceptance claim; frames are sampled framebuffers, not desktop capture.
- Host resource pressure caused transient client stalls in earlier attempts; the widened results/vote windows and client-responsiveness gate made this run deterministic.

