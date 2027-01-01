# TDM Luau HUD two-client acceptance, map-vote expiry fix, and client raycast collision probe

## Task

Prove the Luau-authored TDM HUD/scoreboard/results and authored-project map
vote end to end on generation 1790 (`issue-734b62c71cd1`), fix the vote-expiry
defect that blocked the selected map swap, and separately close the dedicated
client-side raycast `collision=false` exclusion check for the primitive
playable actor (`issue-e449b56a4e8b`). Keep the intermittent host crash
`issue-55883d1dde58` separate and unclaimed.

## Changes

- `scripts/modes/tdm/init.luau`: removed the intermission-only phase gate from
  `updateMapVote()` so an active vote polls and resolves when it expires in any
  phase; `ensureMapVote()` still opens a vote only during intermission.
  Script-only runtime-loaded change, server hash
  `9d05d1a4487be3f4ac45f22ead3b27db65856741fab9e9ed64abead22bd2a2d3`; no DLL
  rebuild required. Shared-tree fix also verified by the independent normal-menu
  acceptance run `20270101_050524` (plan-parts-live) and recorded in the TDM
  spec decision log.
- Evidence records:
  - `docs/evidence/luau-tdm/20270101_045547-tdm-hud-proof.json` (pre-fix full
    two-client HUD/scoreboard/results/vote run; defect reproduction),
  - `docs/evidence/luau-tdm/20270101_050102-tdm-hud-proof.json` (post-fix
    results, vote, map swap, active round 3),
  - `docs/evidence/luau-tdm/20270101-050102-integrated-tdm-proof.md` (summary
    and honest limits),
  - live frames/sidecars and clips under `docs/evidence/luau-tdm/20270101_045547-*`
    and `20270101_050102-*`.
- `docs/specs/entity-editor/entity-editor.md`: updated playable primitive actor
  proof state with the generation-1790 client raycast result (collision=false
  `ghost_hat` 0 hits vs collision=true `antenna` hit) and its fixture method.
- `docs/evidence/playable-character/20270101_053933-client-raycast-probe.json`
  and `docs/evidence/playable-character/20270101-053933-client-raycast-proof.md`:
  final client raycast evidence. Negative attempts retained:
  `20270101_052613-client-raycast-probe.json` (exposed uninitialized CamForward
  direction) and `20270101_053316-client-raycast-probe.json` (revolver 2 m beam
  hit posed arm despite missing the default-layout ghost_hat box).
- Fixture-only probe project copy under
  `.dev/client-raycast-worldprojects/actor_client_raycast_probe_v1` (not repo
  source): server script claims only the host player (id 1) and poses
  `rightArm={0,-90,0}` so the muzzle clears the floor; `ghost_hat` local z was
  moved 2.05 -> 8.0 so it is isolated from the revolver's configured 2.0 m
  `beam_thickness` from other colliders; `teleport -20,0,2.31` fixture resets
  target client-02 to a stationary rest-pose target before each shot; one
  calibration shot measures the muzzle offset so camera aim is parallax
  corrected so the fired bullet ray crosses the probe box.
- New issue `issue-eb474eb43715`: `agent.aim` selects CamForward mode, whose
  `computeAim()` leaves `AimSolution.direction` uninitialized in
  `src/combat/weapon-fire-raycast.cpp`; observed in run `20270101_052613` as
  vertical fired direction despite a correct camera aim. Not fixed here
  (script-only session); tracked with repro evidence and suggested fix.

## Evidence

- Generation **1790** (`game-dll-20270101T042520049000Z-49373b`); no new C++
  build for this work.
- TDM pre-fix run `20270101_045547` (isolated sandbox world-project root
  `.dev/tdm-integrated-worldprojects`, profile `tdm-validation`, launch mode 41,
  two clients, map `dust2cyberiav4`, server hash `9d73a254...`, client hash
  `b0670ca6...`): HUD events 349/302; 6/6 common phase-final states matched;
  real Tab scoreboard open/close row_count 11 on both clients; results
  `tdm.results.shown` red 30 blue 26 winner 0 `RED WINS` matching server commit;
  map vote opened with `project:creator_tdm_map_proof_v1` candidate and both
  clients cast real digit-4 votes, but no `map_vote_result`, request or swap
  occurred because the 8 s vote expired during the 5 s intermission-to-countdown
  transition while `updateMapVote()` returned outside intermission.
- TDM post-fix run `20270101_050102` (same sandbox/profile, fixed server hash
  `9d05d1a4...` loaded, client unchanged): HUD 470/381 states; 6/6 phase-final
  states matched; results commit red 30 blue 28 goal 30 winner 0 `match_over`
  matching both clients' `tdm.results.shown`; real digit-4 votes on both clients;
  `luau.game.map_vote_result` selected `project:creator_tdm_map_proof_v1`
  (plurality, total_votes 2); `map.swap.applied` base_world `arena1`
  spawn_points 3; both clients reached `network.mode.active` on
  `project:creator_tdm_map_proof_v1`, mode `tdm`, round 3 active (server ticks
  10843/10828). Zero `luau.script.failed`, `luau.api.denied` or
  `process.crash` events.
- Independent normal-menu cross-check run `20270101_050524` (plan-parts-live,
  isolated sandbox root, same generation and fixed script hash): real pointer
  menu path Main Menu -> Play -> Community Servers -> Competitive++ ->
  Team Deathmatch -> START SELECTED PRESET, two-client HUD/scoreboard/results,
  live client script reload, real pointer vote on `tdm_vote_4` for
  `project:creator_tdm_map_proof_v1`, map swap and both clients active on that
  project map; evidence `docs/evidence/luau-tdm/20270101-050524-tdm-acceptance-proof.md`.
- TDM spec decision log: `docs/specs/gamemodes/luau-authored-teamdeathmatch.md`
  entry "An expired map vote resolves in whatever phase it expires", plus the
  Luau HUD/scoreboard/results `R-TDM-LUAU-HUD-01` requirements.
- Client raycast proof run `20270101_053933` (generation 1790, isolated
  sandbox project `actor_client_raycast_probe_v1`, client-01 host + client-02
  target at `(-20,0,2.31)`): host claimed 8-node rig hash
  `0702ec12f7f62921`. Calibration shot at high sky measured muzzle local offset
  `[2.6183,-0.72,0.94]` in root-yaw frame (claim 0). Two normal client
  `agent.shoot` shots produced `weapon.attack.local_request` and
  `weapon.attack.command` with no `anim.pose.weapon_blocked`:
  - ray through collision=false `ghost_hat` box (fixture center
    `(-20,0,10.31)`, half `[0.4,0.4,0.125]`): ray-center distance 0.00075 m,
    ray box entry 32.188 m; `claimed_target_id=0`, `claimed_hit_count=0`,
    `hit_remote=false`, primary damage 0.
  - ray through collision=true `antenna` box (center `(-20,0,4.06)`, half
    `[0.125,0.125,0.25]`): ray-center distance 0.0141 m, box entry 31.889 m;
    `claimed_target_id=2`, `claimed_hit_count=1`, `hit_remote=true`, primary
    damage 15, primary_body_part=2 (client claim non-head/leg bucket; trace hit
    part `antenna`).
  Proof task `task-proof-e88aeec5bb1d` (`actor-client-raycast-v1`) verified
  `proven`, evidence `evidence-5f6e492f0e3c`.

# Decision record

- Problem and observed evidence: `updateMapVote()` returned unless
  `match.phase == "intermission"`, but `CONFIG.match.map_vote_seconds` is 8 s
  while the intermission is 5 s. In run `20270101_045547` the vote opened at
  t=174.95 during intermission (ended t=180.19) and expired at ~t=182.95 during
  countdown; `finish_map_vote`/`request_map` never ran despite two real votes.
  The same defect was independently reproduced by plan-parts-live in run
  `20270101_044634`.
- Options considered:
  (a) Shorten `map_vote_seconds` below the 5 s intermission — rejected because
      it shrinks the human vote window and contradicts the 8 s configuration.
  (b) Lengthen intermission to cover the vote — rejected because it changes
      match pacing and other phase timing tests.
  (c) Close the vote on the intermission end edge — rejected because it would
      cut off voters before the configured vote window expires.
  (d) Keep opening the vote in intermission via `ensureMapVote()`, but let
      `updateMapVote()` poll an active vote until expiry in whatever phase it is
      now in — chosen.
- Chosen option: remove the phase return from `updateMapVote()` only; leave the
  opening gate in `ensureMapVote()` unchanged. Why: smallest script-only change,
  no DLL rebuild, preserves the 8 s vote window and 5 s intermission, and
  resolves the vote with the already-verified `finish_map_vote`/`request_map`
  owner.
- Falsifiable check: with an 8 s vote that expires after intermission ends, the
  server must emit `luau.game.map_vote_result`, an accepted
  `luau.game.request_map` and `map.swap.applied`, and both clients must reach
  `network.mode.active` on the selected map. If the gate remains, none of those
  events follow the cast. Observed in runs `20270101_050102` and
  `20270101_050524`; if a future run expires a vote without result/swap, the
  fix regressed.

## Remaining

- Human visual acceptance of the TDM HUD/scoreboard/results remains unclaimed.
- Our own TDM proof used the isolated sandbox world-project root and
  `tdm-validation` launch-41 path; normal-menu pointer acceptance is covered by
  the separate cross-checked run `20270101_050524`, not by our sandbox run.
- The TDM runs did not exercise native weapon firing (slot 1 reported `nothing`);
  authored weapon definitions/NPC combat remain covered by prior
  `20270101_025207` and `20261228_*` evidence.
- Host crash `issue-55883d1dde58` remains intermittent/open with no confirmed
  root cause.
- Client raycast proof is the client local trace/claim path; server damage
  acceptance and server `combat.raycast` parity remain separate evidence
  (`20270101_033637`). The ghost_hat box was fixture-moved to z=8.0 solely to
  isolate it from the revolver 2.0 m beam thickness; default layout remains the
  original z=2.05 and server proof uses that layout.
- The `agent.aim` CamForward uninitialized-direction defect observed in run
  `20270101_052613` is tracked in `issue-eb474eb43715` and remains unfixed
  (no C++ build requested in this script-only work).
