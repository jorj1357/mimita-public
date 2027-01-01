# Integrated two-client TDM observation — 2027-01-01

Issue: `issue-734b62c71cd1`. Rule: `R-TDM-LUAU-LIFECYCLE-01`,
`R-TDM-LUAU-NPC-01`, `R-TDM-LUAU-WEAPON-01`.

## Identity

- Generation **1787**, DLL `build/game/generation-1787/game-g1787.dll`
  (SHA-256 `8F16E32379EFBAD2F34805A70AB84E8E8CB2CED4173816E9DB0721E98C425D2B`).
- Isolated visible run `20270101_025207`, profile `tdm-validation`, launch
  mode 41, map `dust2cyberiav4`, two clients (`client-01`, `client-02` added
  with `--start-test-client`). Client-02 joined the running TDM match.
- TDM server scripts loaded: `scripts/tdm.luau` (`tdm-main`, source hash
  `d5b0c28c...`), client script `scripts/tdm-client.luau` (`tdm-client`,
  `40a4b670...`); `luau.tdm.project_loaded` result `ok`.

## Observed match lifecycle and connected systems

Server journal (`logs/2027-01-01/20270101_025207/server-01/events*.jsonl`):

- Round 1 `intermission` tick 0 (600 ticks) → round 2 `countdown` tick 302 →
  `go` tick 483 → `active` tick 528 (10800 ticks = 180 s).
- Round 2 completed by **timeout** into `results` tick 10599 (300 ticks), then
  `intermission` tick 10900 (300), `countdown` round 3 tick 11201, `go` tick
  11382, `active` tick 11426. This proves the automated round timeout,
  results phase and next-round transition with no human input.
- `luau.game.map_vote_opened` emitted twice with candidates
  `["dust2cyberiav4","mimita-verticaltdm","funworld3"]`, duration 8 s.
- `luau.game.match_commit` during active round reported red/blue score updates
  (for example round 2 blue 16, round 3 active red 8 / blue 10) and
  `goal_value=30`, `match_over=false`.
- `luau.weapon.define` occurred 3 times for `rocket_launcher`, `shotgun`,
  `revolver`.
- Both clients emitted `network.mode.active` for mode `tdm`, map
  `dust2cyberiav4`, phase `active`, participant_count 10 (client-02 observed
  11 at join moment then 10).
- Client-01 received **5047** `luau.pose.received` events and client-02
  received **4380** during the same run; no `process.crash`,
  `luau.script.failed`, `luau.api.denied`, or round failure events occurred.

## Operator screenshots and clips

`docs/evidence/luau-tdm/20270101-025207-operator.json` — operator status
complete. Real UI capture during the active round:

- `logs/2027-01-01/20270101_025207/client-01/screenshots/tdm_both_clients_view_b-tdm_both_clients_b.png`
  and matching `client-02` screenshot.
- `logs/2027-01-01/20270101_025207/client-02/screenshots/tdm_client_b_view_b-tdm_client_b_b.png`
- Clips assembled from 10 sampled framebuffer frames each:
  `docs/evidence/luau-tdm/20270101-025207-two-client-host.mp4` and
  `docs/evidence/luau-tdm/20270101-025207-two-client-remote.mp4` (manifests
  alongside).
- Machine summary: `docs/evidence/luau-tdm/20270101-025207-measure.json`.

## Limits

- This run used the `tdm-validation` launch profile rather than a recorded
  main-menu pointer path; the TDM HUD/menu entry path remains to be
  pointer-proven in a follow-up.
- Live script edit during this exact run was not performed; live reload is
  covered by earlier TDM/pose and menu proof records. One unified run with
  simultaneous live edit, project map picker selection and all weapon firing
  remains open.
- Human visual acceptance of HUD/models/animations is separate and open.
