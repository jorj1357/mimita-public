# Integrated two-client TDM acceptance — 2027-01-01

Issues: `issue-734b62c71cd1`, `issue-abf78ac324d9`.
Rules: `R-TDM-LUAU-HUD-01`, `R-TDM-LUAU-LIFECYCLE-01`, `R-TDM-LUAU-LIVE-EDIT-01`.
Generation: **1790** (`game-dll-20270101T042520049000Z-49373b`).
World-project root: isolated `.dev/tdm-integrated-worldprojects`
(`MIMITA_WORLD_PROJECTS`), containing the bundled `tdm-luau` project and
authored project `creator_tdm_map_proof_v1`.

## Runs

- `20270101_045547` — full HUD/scoreboard/results/two-client run before the
  map-vote finish fix. Profile `tdm-validation`, launch mode 41, map
  `dust2cyberiav4`, two visible clients (client-02 joined automatically after
  `--start-test-client`).
  - Loaded scripts: server `9d73a254598361c9ff703c8ef915b3ac4b913ab9b0a210426ae3fc62555dbe74`,
    client `b0670ca6e30789272f6d2e2a2fbe62ad7d7e022c24672f7653cee738f2f0a41f`.
  - `tdm.hud.state`: 349 client-01 / 302 client-02 events. Six common
    phase/round settled states matched (round 1 active ends 29–26; results
    30–26 winner 0 `RED WINS`; intermission 30–26; round 3 countdown/go/active
    0–0). Raw same-`server_tick` comparison matched 180/184; the four transient
    diffs are intermediate score updates sharing one snapshot server tick.
  - Real Tab input: client-01 open 77.56s→close 88.09s, client-02 open
    75.17s→close 78.43s, row_count 11; screenshots + clips
    `20270101_045547-tdm_active_both-client-01/02.mp4`,
    `...tdm_scoreboard_hold_a-client-01/02.mp4`.
  - Results: both clients emitted `tdm.results.shown` at wall
    `04:58:37.678Z`/`.686Z` with red 30, blue 26, goal 30, winner 0,
    `RED WINS`, matching server `luau.game.match_commit` phase=results.
  - Map vote opened with candidates
    `dust2cyberiav4, mimita-verticaltdm, funworld3, project:creator_tdm_map_proof_v1`;
    both players cast real digit-4 votes for
    `project:creator_tdm_map_proof_v1`. **Defect found:** no
    `luau.game.map_vote_result` or map swap occurred because
    `updateMapVote()` returned whenever `match.phase ~= "intermission"`;
    the 8s vote expired during the 5s-to-countdown transition and was never
    closed.
- `20270101_050102` — post-fix integrated run on the same generation/profile,
  fixed `scripts/modes/tdm/init.luau` server hash
  `9d05d1a4487be3f4ac45f22ead3b27db65856741fab9e9ed64abead22bd2a2d3` loaded
  (client hash `b0670ca6...` unchanged).
  - HUD: 470 client-01 / 381 client-02 states; 6/6 common phase-final states
    matched; zero `luau.script.failed`, `luau.api.denied`, `process.crash`.
  - Results: server results commit red 30, blue 28, goal 30, winner 0,
    match_over true; both clients emitted identical `tdm.results.shown`
    matching all fields; live frames `tdm_results_live-frame_00..02` and clips
    `20270101_050102-tdm_results_live-client-01/02.mp4`.
  - Vote: both clients pressed real digit 4; server `map_vote_cast` for player
    1 and 2; `map_vote_result` selected `project:creator_tdm_map_proof_v1`
    (`plurality`, total_votes 2); live vote frames + clips
    `...tdm_vote_live-client-01/02.mp4`.
  - Map switch: `map.swap.applied` map `project:creator_tdm_map_proof_v1`,
    base_world `arena1`, spawn_points 3; both clients loaded `arena1` and
    reached `network.mode.active` map `project:creator_tdm_map_proof_v1`, mode
    tdm, round 3 active (client-01 server_tick 10843, client-02 10828); live
    map-swap and round-3 frames/clips
    `...tdm_mapswap_live-client-01/02.mp4`,
    `...tdm_round3_live-client-01/02.mp4`.
  - Operator phase 1 reported one failed step `tdm_client_b_move`
    (`requested` missing) under host load; both clients still emitted
    `agent.move.applied` start/end (2 moves each), and run `045547` operator
    phase 1 completed with both moves. This does not weaken the map-vote/map
    switch assertions, which use the authoritative server and both client
    journals.

## Existing HUD live-edit proof

`docs/evidence/luau-tdm/20270101-042113-tdm-hud-proof.md` (creator-authoring,
gen 1788 runs `20270101_042113` + `20270101_042611`) proves real Tab
scoreboard, results overlays on both clients, pointer vote button,
valid live edit (`a8f37038...` title `TEAM DEATHMATCH LIVE 2` on both clients),
invalid edit rejection retaining last-good HUD, and restart persistence of the
edited working script.

## Root cause and fix

- Root cause: `updateMapVote()` had `if match.phase ~= "intermission" then
  return end`, but `CONFIG.match.map_vote_seconds = 8.0` vs intermission 300
  ticks = 5s. In run `045547`, vote opened at t=174.95 during intermission
  (ended t=180.19 countdown); its 8s expiry fell at ~t=182.95 in countdown, so
  update never executed and `finish_map_vote`/`request_map` were never called.
- Fix: removed the intermission phase gate from `updateMapVote()`; opening
  still gated to intermission by `ensureMapVote()`. Script-only change, no DLL
  rebuild required; fixed hash above is loaded at runtime via the existing TDM
  project bootstrap. Verified in run `050102` above.

## Artifacts

- `docs/evidence/luau-tdm/20270101_045547-tdm-hud-proof.json`
- `docs/evidence/luau-tdm/20270101_050102-tdm-hud-proof.json`
- copied screenshots/sidecars `docs/evidence/luau-tdm/20270101_045547-*` and
  `20270101_050102-*`
- clips listed above (all `client-01`/`client-02` pairs)
- spec decision log entry "An expired map vote resolves in whatever phase it
  expires" already added in `docs/specs/gamemodes/luau-authored-teamdeathmatch.md`
  by the shared-tree owner, verified by plan-parts-live run `20270101_050524`
  (including normal-menu pointer launch and authored-project picker click);
  proposal `proposal-32bdae831157` rejected as a duplicate

## Limits

- Uses sandbox world-project root isolated from the default user profile and
  the `tdm-validation` launch-41 path, not normal-menu pointer navigation.
- Human visual acceptance remains separate.
- Native weapon firing was not exercised in this run (slot 1 reported
  `nothing`; TDM Luau beam tool path); authored weapon definitions/NPC combat
  remain covered by `20270101_025207` and `20261228_*` evidence.
