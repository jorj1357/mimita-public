# AI game-operation implementation plan and proof

Date: 2026-12-31
Umbrella: `issue-82831e7535e5`
Evidence: `issue-e69e3db5d882`
Operator: `issue-d5ea6b6b7baf`
Latest observed generation: 1760 (`build/game/current.json`, after the primitive actor slice)
Runtime proof generation: 1752 (pinned DLL `d0284707...` build artifact)

## What shipped and what is proven

- `devscripts/dev_loop/evidence_packet.py` and `devscripts/agent-evidence.py`
  extract a read-only stage ledger from the existing client/dev-loop journals.
  Stages are requested, delivered, consumed, state changed, visible and
  persisted. Missing required evidence names the first missing stage; stages
  without a declared expectation stay unchecked. The extractor bounds
  expected events to the action's own command window, so an older state event
  cannot satisfy a later action.
- `devscripts/dev_loop/operator.py` and `devscripts/agent-operator.py` execute
  a declared plan through the existing dev-loop command path. They never
  inject input directly, wait for owner/state evidence, check final movement
  displacement, save bounded screenshots and stop on the first missing stage.
  Retry is opt-in only for safe idempotent request/delivery failures.
- The existing dashboard Client windows view now carries a read-only evidence
  strip: current run/action, six stages, first failure, recent verdicts, raw
  journal location, latest screenshot thumbnail and Open run/image/clip
  buttons. It reuses the existing hosted client and screenshot sidecars.
  `docs/specs/dev-loop/dashboard.md` carries `R-AGENT-EVIDENCE-01`.
- `devscripts/agent-clip.py` assembles bounded framebuffer frame samples into
  an MP4 plus manifest (source PNG hashes, ticks, output hash). It is frame
  sampling, not desktop capture or human visual acceptance.

## Runtime evidence

- Positive operator run `20261231_180945`, generation 1752: 10/10 steps
  evidenced through real pointer context menu, Add Object, Block, shape
  cycle, save, Play Test, 29.31 m movement over ticks 1095-1184, jump and
  return to editor. Evidence:
  `logs/2026-12-31/20261231_180945/evidence/operator.json` and `.md`,
  screenshots under `client-01/screenshots/`, clips
  `evidence/clips/move_forward.mp4` and `play.mp4`.
- Viewer evidence: `logs/2026-12-31/20261231_180945/evidence/viewer-live.png`
  shows the selected client hosted in the existing dashboard beside the
  read-only evidence strip. The run is intentionally left online for the
  user to watch.
- Negative operator run `20261231_175125`: clicking tracked
  `mapeditor_play_button` delivered, but that control is editor pause/play,
  not Play Test. The operator stopped at `consumed` with no Play Test event.
  Play Test was then performed through the existing `mapeditor playtest`
  command in later runs. The missing tracked Play Test control is a gap for
  real-pointer-only operation, not hidden by the operator.
- Hosted live-client limitation: run `20261231_180749` had its client
  selected while the operator launched the editor project; the client
  process exited before the first screenshot, so the operator stopped at
  `visible`. The completed-run client in run `20261231_180945` hosts and
  updates normally. Do not claim uninterrupted live hosting across editor
  transition until this is reproduced and fixed.

## Ordered remaining plan

1. Stabilize hosted-client lifetime during editor project launch; add a
   dashboard-side liveness indicator and regression proof (owner:
   `issue-f0b932e4c206`, linked to `issue-82831e7535e5`).
2. Expose Play Test as a tracked, addressable real UI action if it has a
   visible control; otherwise remove the misleading visible path and make the
   command the documented owner. No duplicate play-test action.
3. Expand operator assertions for jump/landing, stale client and a missing
   widget negative run; record bounded retry evidence without mutating twice.
4. Primitive-part actor MVP was completed through the existing game-authoring
   owner (`issue-e449b56a4e8b`, generation 1760): one Part-assembled editable
   actor, Luau named-part animation with continuity evidence, Play Test reuse
   as NPC, two-client observation and save/reopen — runs `20261231_190242`
   (PASS 27/27) and `20261231_190212` (errors=[]); evidence
   `docs/evidence/primitive-actor/20261231-primitive-actor-playtest-and-two-client.md`.
   Remaining actor gaps (group/Model, `collision=false`, >6 parts, GLB-bound
   runtime scale/skinning, `editor.request` authoring, human visual review) stay
   with `issue-e449b56a4e8b` / `issue-95ed539d592d` and the game-authoring plan.
5. Movement, constraints, ladders, runtime object access, Luau authority,
   mode catalog and TDM remain with their existing owners listed in
   `docs/handoffs/2026-12-30-game-authoring-implementation-plan.md`.

## Limits

Human visual acceptance is still separate. Framebuffer clips prove only the
sampled frames. The operator has not been used yet to edit source or drive a
two-client actor scenario; those are later demonstrations.

## 2026-12-31 bounded operator + primitive actor integration (done)

- Operator plan `devscripts/operator-plans/primitive_actor_operator_v1.json`
  completed **35/35 evidenced** on run `20261231_221119`, generation 1775:
  real Add Object search/Part Actor click, Explorer hierarchy, typed UI edits
  (size_x, color_r, collision toggle) with negative `size_y=0` rejection,
  Add/Open Script, Luau buffer replace/save/sync, save/reopen with source
  preserved, tracked Play Test button, rig/claim/pose events, 29.358 m move,
  44 screenshots and sampled clip `observe_playtest_actor.mp4`.
- Two-client saved-project run `20261231_221858` complete: both clients bound
  `primitive_actor` part_count 6, 96 shared pose source ticks, example quaternion
  diff ≤0.0355°, translation diff 0.00142 m, clean max 371.71/311.83 deg/s,
  synchronized screenshots from both clients.
- Operator/evidence now support multi-client steps, incremental rotation-aware
  journal cache, `--resume`, sealed `events-*.jsonl` segments, new widget owner
  mappings and `agent-clip --client`.
- Durable evidence: `docs/evidence/primitive-actor/20261231-bounded-operator-primitive-actor-proof.md`;
  changelog `docs/changelog/2026-12-31/20261231_222500-game-authoring-operator-primitive-actor.md`.
- Remaining limits: Play Test NPC x/y drift during limb rotation, collision=false
  runtime consumption, >6 parts, shared ragdoll fallback `issue-c3e55bcb26e8`,
  `avatar.cache.pending-or-failed` log spam/rotation, human visual acceptance.
  Items 2 and 3 above are now partially addressed (tracked Play Test button,
  operator negative/rotation/resume evidence); hosted live-client lifetime and
  stale-client retry remain open.


## 2027-01-01 playable primitive character, Explorer scripts, authored Tool, two-client proof

- Generation 1779 added AuthoredActor.player_character, Map Editor toggle,
  player local/remote primitive rig binding and no NPC duplicate; generation
  1780 moved server attack counter reset to publish end so Luau on_attack
  works. Evidence: docs/evidence/playable-character/20270101-playable-primitive-character-proof.md,
  changelog docs/changelog/2027-01-01/20270101_010500-game-authoring-playable-primitive-character.md.
- Single-client run 20270101_003028 38/38 evidenced: Explorer selection of
  ActorParts/anim_script/Model/Tool/Scripts, animation edited via Open Script,
  Play Test primitive character bind, 98 pose events, tool wound/heal events
  100->60->85, 55 screenshots and clips.
- Two-client run 20270101_004053 11/11 evidenced: both clients bound
  player_character 6 parts, rendered Tool HUD, authoritative tool wound/heal
  for both players, synchronized screenshots and per-client move clips.
- Open investigations recorded on issue-55883d1dde58 (crash stack/string
  assign; replay 20270101_002626 did not reproduce in 18s) and e449
  (collision=false ignored by primitive rig, server part sampling, Play Test
  NPC x/y drift, residual avatar hair cosmetic on primitive bind).
- Next: Luau GUI slice (existing LuauAppUi/guis: real pointer navigation + live
  edit + action binding) and integrated TDM acceptance from normal menu launch
  with two clients, full round, map switch, live script edit and replication;
  fix collision=false and rerun primitive character after cosmetic clear.

## 2027-01-01 playable primitive actor correctness slice (mimita-continuation)

- Issue `issue-e449b56a4e8b` / `issue-95ed539d592d`. Generation **1783** DLL
  `build/game/generation-1783/game-g1783.dll` SHA-256
  `d224a040159e942e285520c9eaeab779889d9fe435efd55304ab420e54273196`
  (attempt `game-dll-20270101T011857641495Z-83ba16`, request
  `build-request-da494288a22a`). Generation **1784**
  (`94777eebbe2ffc69a3e0a71e9f7eeb8cbd03397fb159ed72f179c34301ebf164`,
  attempt `game-dll-20270101T012909419917Z-dbd295`) includes this slice plus
  concurrent editor/settings fixes. Generation **1785** (`fdf3577a9588cb8c0f53fde3c7bd755bff114f68084d8b823ec75430c3f74140`,
  attempt `game-dll-20270101T014944672524Z-1d5867`, request
  `build-request-8ba68a6788e2`) fixed the degrees->radians conversion for
  server primitive hitbox root yaw and is the cited two-client proof build.
- Implemented: collision=false runtime exclusion while visible; server
  playable-character hitboxes from authored parts+pose+rewound root
  (`map-editor.actor.primitive.server_boxes`); shared authored primitive rig
  order/hash for server player claims and `rig_info` (fixes wrong
  slot-to-part mapping); up to 16-part mode-5 Luau rig replication by chunking
  existing `RagdollStatePacket` via `header.reserved` (no packet schema/protocol
  change, six-part wire unchanged; `src/entities/luau-rig-replication.*`);
  clear legacy cosmetics on primitive bind.
- Proof: single run `20270101_013103` gen 1783 operator **42/42** (8-part
  `antenna,ghost_hat,head,leftArm,leftLeg,rightArm,rightLeg,torso`, claim
  node_count=8 rig_hash `8aac5c082f0f5687`, 55 extended pose events correct
  named channels, cosmetics stop before bind, tool wound/heal 100→60→85,
  position stable 15 s during limb swing; only 0.16 m recoil at attack ticks).
  Two-client run `20270101_020804` gen 1785 operator **11/11** (host Play Test
  used fallback port 24567 because another run owned 1357; client-02 joined
  24567; both clients bind/pose 8 parts, 51 matched server ticks max 0.036° /
  0.0 m; server boxes box_count=7 excluding collision=false `ghost_hat` and
  including `antenna`; tool wound/heal 4 events both players, HUD 31/24). Evidence:
  `docs/evidence/playable-character/20270101-actor-correctness-proof.md`,
  `20270101-actor-correctness-metrics.json`, operator JSONs and clips
  `20270101-013103-8part-pose.mp4`,
  `20270101-020804-two-client-tool-a.mp4`,
  `20270101-020804-two-client-move-b.mp4`; changelog
  `docs/changelog/2027-01-01/20270101_014800-game-authoring-playable-actor-correctness.md`.
  Proof task `actor-primitive-correctness-v1` verified proven
  (`task-proof-bf89dc365842`).
- Postmortem gen 1783: compile 520.0s dominated by parse/preprocess in
  `melee-client.cpp` 93.2s / `weapon-rocket-launcher.cpp` 85.4s /
  `weapon-fire-raycast.cpp` 83.8s; peak CPU 100%, min free RAM 400 MB;
  recorded in issue e449. Suggestion: centralize future collision guards in a
  small shared helper instead of one-line edits across many heavy combat TUs.
- Notes: first two two-client attempts failed at join because pinned run 1783
  while `--start-test-client` loaded current published 1784 and exited; pin
  matching current generation for both. `entity-editor.md` append proposed via
  `edit propose` (proposal `proposal-9317f588aea6`, region
  `primitive-actor-correctness-2027-01-01`) while plan-parts-live held the
  lease; apply after release if not auto-applied.
- Remaining: human visual acceptance; dedicated primitive-NPC drift run;
  dedicated client raycast exclusion event for collision=false part; host
  crash `issue-55883d1dde58`; Luau GUI migration; integrated TDM acceptance;
  entity-editor spec append.

## 2027-01-01 server raycast parity, locked primitive-NPC drift, host stale-peer soak (mimita-continuation)

- Source/docs changed: `src/tools/aim-tool-runtime.cpp` (AimTools
  `actorBodyBoxes` uses shared `ActorParts::buildPlayerCharacterPoseBoxes` for
  players; player yaw/forward fallbacks convert degrees→radians; NPC yaw stays
  radians); `docs/specs/entity-editor/entity-editor.md` proof state update;
  changelog
  `docs/changelog/2027-01-01/20270101_035200-game-authoring-raycast-parity-npc-drift-crash-soak.md`.
- Build identity: generation **1788** DLL
  `3f3101cfb71a6547cf7ff75f0e08d6120ae5baf9770798e526895142588aa68a`
  (`game-dll-20270101T025726724659Z-cdd22b`, request
  `build-request-5e7646a649b1`, note `650fdf1969c2`; included our change;
  compile 1624.8s + queue wait max 1609.1s, total 1999.4s, header fanout 83,
  no compile error). Latest tree build at handoff is **1789**
  (`game-dll-20270101T034115947790Z-12e5bc`) which includes this change.
- Server raycast proof run `20270101_033637` (gen 1788): copied fixture
  project `actor_raycast_probe_v1` (copy of `game_authoring_actor_correctness_v1`;
  `anim_script` replaced by probe script sha256
  `c2ee2107462f2442b8b2fc9190772243b00db67178b27d1b784ef9dfead029ec`), host
  Play Test via real button on port 24567, client-02 joined 24567. Target
  root (12.1608,-12,2.31), yaw -90°:
  `ghost_hat` (collision=false) ray z+2.10 → 0 actor hits;
  `antenna` (collision=true) ray z+1.75 → 1 hit at 4.875 m (antenna entry;
  enum reports torso);
  z+0.40 torso row → leftArm hit at 4.10 m. Evidence
  `docs/evidence/playable-character/20270101_033637-raycast-probe.json` +
  operator JSON/screenshots; proof task `actor-raycast-parity-v1`
  `task-proof-72aff261100a` result `proven`.
  First attempt run `20270101_033208` failed fixture blob CRLF integrity;
  fixed LF bytes+sha, excluded.
- Locked primitive-NPC drift probe run `20270101_034326` (gen 1788): project
  `actor_npc_drift_v4`, NPC locked with `npc.set_move_input(0,0,5s)` every 60
  ticks during 6-part limb swing; 53 samples over 26.106s all at (6,0,2.31),
  1 distinct position; claim rig hash `0183bd70f8d31821`. No root drift; earlier
  unlocked wander was AI navigation. Evidence
  `docs/evidence/playable-character/20270101_034326-npc-drift-probe.json` +
  operator JSON/screenshot; proof task `actor-primitive-npc-drift-v1`
  `task-proof-91cdd5399090` result `proven`.
- Host stale-peer soak run `20270101_034542` on latest gen **1789**
  (`creator_item_beacon_proof_v3`, host pid 25764, Play Test port 1357,
  client-02 pid 17796 forcibly stopped after join): host logged
  `network.server.timeout.stale` at t=124.765 (03:47:48Z) and hard-timeout lost
  peer health at t=132.261 (03:47:55Z), stayed alive 15.26s after kill, no
  `process.crash`; verdict `no_crash_observed`. Evidence
  `docs/evidence/crashes/20270101_034542-host-stale-soak-gen1789.json`; issue
  `issue-55883d1dde58` updated. Original crash remains intermittent/open;
  previous gen 1783 soak `20270101_012920` also no crash.
- Remaining: human visual acceptance unclaimed; no dedicated client-aim UI
  event against `collision=false` (client weapon raycasts covered by
  triangle-empty guards + server box/raycast proof); host crash
  `issue-55883d1dde58` open without root cause; Luau Settings GUI already
  proven on gen 1784 (`issue-abf78ac324d9`) and TDM HUD/Luau integration owned
  by `creator-authoring` on `issue-734b62c71cd1`; integrated TDM acceptance
  still requires end-to-end two-client normal-menu proof by its owner.


## 2027-01-01 live Parts gap closure, Luau Settings durability and integrated TDM observation (plan-parts-live)

- Live Parts gaps on generation **1788** (run `20270101_033423`): shutdown ordering fixed (no spawn between `network-shutdown` and `listen-server-stop` resets); late-joining client deferred Boolean authored spawn then rebuilt mirror after map config snapshot (`local_triangles=28`, `persistence_id=authored-block:boolean_d303...`). Generation **1787** run `20270101_023641`: dynamic `world.transform` during Play Test updated same runtime body id with mass 320->1080; tuned spring passed (216 samples, 73 reversals, settled range 0.0321 m). Evidence `docs/evidence/live-parts/20270101-033423-*` and `20270101-023641-targeted-measure.json`.
- Luau Settings durability on generation **1789** (runs `20270101_035745` / `20270101_040128`, issue `issue-abf78ac324d9`): `settingsUiTick` preserves live-edited `scripts/settings.luau` across relaunch (`settings.ui.working_script preserved=true`); edited hash `db51a36b...` reloaded and persisted; fresh process loaded same hash and real Escape → pause pointer click opened persisted Luau UI (`docs/evidence/luau-settings/20270101-040128-durable-settings.png`). Working settings project restored to shipped default after proof. Limit: syntactically invalid body with valid header may fail compile next start.
- Integrated TDM observation on generation **1787** (run `20270101_025207`, issue `issue-734b62c71cd1`): round 2 timeout→results→round 3 active, map vote opened twice, 3 Luau weapons defined, both clients TDM active participant_count 10, pose receipts 5047/4380, zero failures/crashes. Clips/evidence `docs/evidence/luau-tdm/20270101-025207-*`. Remaining: project map picker/catalog selection, live edit in same run, normal-menu pointer path and human visual review.
- Remaining on live Parts: Boolean/profile late-join now covered by deferred retry; test only Boolean runtime, profile deferred path same code. All owned test runs stopped; no human session touched.

## 2027-01-01 TDM Luau HUD/scoreboard/results and integrated two-client acceptance (mimita-continuation)

- HUD slice existing proof (creator-authoring, gen 1788): `docs/evidence/luau-tdm/20270101-042113-tdm-hud-proof.md` (real Tab scoreboard, results both clients, pointer vote button, valid/invalid live edit retention, restart persistence hash `a8f37038...`).
- Ran full two-client TDM run `20270101_045547` on gen 1790 in isolated sandbox world-project root `.dev/tdm-integrated-worldprojects` (`MIMITA_WORLD_PROJECTS`), profile `tdm-validation` launch 41, map `dust2cyberiav4`, project scripts server `9d73a254...` client `b0670ca6...`: both clients HUD 349/302 states; 6/6 phase-final states agree (results 30–26 `RED WINS` matching server commit); real Tab scoreboard open/close both clients row_count 11; both clients cast real digit-4 vote for `project:creator_tdm_map_proof_v1`.
- Defect found: `updateMapVote()` returned unless `match.phase == "intermission"`; 8 s map vote opened in 5 s intermission and expired during countdown, so `finish_map_vote`/`request_map` never ran and no map switch occurred (`luau.game.map_vote_result`/`map.swap.applied` absent).
- Fix (script-only, no DLL rebuild): `scripts/modes/tdm/init.luau` `updateMapVote()` now polls active vote in any phase until expiry while `ensureMapVote()` still opens only in intermission. Lease committed hash `9d05d1a4487be3f4ac45f22ead3b27db65856741fab9e9ed64abead22bd2a2d3`. Spec update proposed `proposal-32bdae831157` (file leased by creator-authoring).
- Post-fix run `20270101_050102` (gen 1790, fixed script hash loaded): both clients results 30–28 `RED WINS` matching server commit; real digit-4 votes both players -> `map_vote_result selected project:creator_tdm_map_proof_v1`; `map.swap.applied` base arena1 spawn_points 3; both clients `map.load-success arena1` and `network.mode.active` map `project:creator_tdm_map_proof_v1` mode tdm round 3 active (server ticks 10843/10828); zero script failures/API denials/crashes. Live results/vote/mapsw/round frames + clips in `docs/evidence/luau-tdm/20270101_050102-tdm-hud-proof.json` and `docs/evidence/luau-tdm/20270101-050102-integrated-tdm-proof.md`; controls run evidence `20270101_045547-tdm-hud-proof.json`.
- Notes: operator phase1 in 050102 failed one `tdm_client_b_move` requested-stage evidence under host load though both clients had `agent.move.applied` start/end; run 045547 phase1 operator completed including both moves. Sandbox root and launch-41 profile used (normal-menu pointer path and human visual acceptance remain separate). No native weapon shots in these runs (slot 1 reported `nothing`; beam tool/weapons covered by prior 025207/20261228 evidence). All own test runs stopped.


## 2027-01-01 integrated TDM acceptance: authored-project picker, normal-menu launch, live edit and project map switch (plan-parts-live)

- Generation **1790** (build-request-e768f31d39ce, attempt game-dll-20270101T042520049000Z-49373b, 212.139 s, no compile errors) adds read-only `game.project_maps` over WorldProjectStore; TDM server script appends `project:<id>` vote candidates; client vote UI labels `AUTHORED PROJECT: <id>`.
- Shared fix by `mimita-continuation` in `scripts/modes/tdm/init.luau` (hash `9d05d1a4...`): removed intermission-only gate in `updateMapVote`, fixing the real bug where 8s vote outlived 5s intermission and never resolved (seen in gen 1790 run `20270101_044634`: candidates included project, cast recorded, no result/swap).
- Final proof run **`20270101_050524`** (gen 1790, sandbox `MIMITA_WORLD_PROJECTS=.dev/tdm-acceptance-worldprojects-v2`, operator report **17/17 evidenced**, 14 clips, 28 PNGs):
  - Normal-menu TDM launch by real pointer clicks Main Menu -> Play -> Community Servers -> Competitive++ -> Team Deathmatch -> START SELECTED PRESET: `community.preset.launch_requested` 05:06:29.476Z, GUI server pid 11652 port 1357, client-01 active dust2 05:06:41.239Z; client-02 joined via `agent.join` fixture 05:06:56.292Z active 05:06:56.563Z (11 participants).
  - HUD/scoreboard/results: HUD states 1745/1678; real Tab `tdm.scoreboard.toggled` open/closed row_count 11; results overlay round 6 BLUE WINS 26-12 captured both clients 05:20:31.79Z.
  - Live edit: `worldproject script-save` reloaded both clients `b0670ca6... -> 44068bee...` at 05:08:47.355/378Z; HUD title `TEAM DEATHMATCH LIVE 1790` (1467/1431 events).
  - Authored-project vote: `map_vote_opened` 05:14:33.319Z included `project:creator_tdm_map_proof_v1`; real pointer `gui.button.clicked tdm_vote_4` text `4. AUTHORED PROJECT: creator_tdm_map_proof_v1 [0 votes]` 05:14:33.470Z; server cast project 05:14:33.493Z; result/request_map accepted 05:14:41.981Z; `map.swap.applied` arena1 `project:creator_tdm_map_proof_v1` spawn_points 3 05:14:43.974Z; both clients `network.mode.active` project map 05:14:44.865/873Z. Earlier zero-vote rotation to `mimita-verticaltdm` resolved 05:09:54.243Z swapped 05:09:58.167Z.
  - Evidence `docs/evidence/luau-tdm/20270101-050524-tdm-acceptance-proof.md` + `20270101-050524/`; changelog `docs/changelog/2027-01-01/20270101_052500-tdm-project-picker-normal-menu-acceptance.md`; spec decision log updated in `docs/specs/gamemodes/luau-authored-teamdeathmatch.md`.
- Limits: human visual acceptance remains open; `mainmenu`, `agent.join`, `worldproject script-save` were labeled test fixtures; time-critical vote click sent by watcher via the operator client command queue (same queue `agent-operator.py` uses) because full operator report rebuild exceeded 8s vote window; no crash claim; `issue-55883d1dde58` remains separate.

## 2027-01-01 final continuation results (mimita-continuation)

- TDM cross-check: plan-parts-live's isolated gen 1790 normal-menu run `20270101_050524` independently proved our `scripts/modes/tdm/init.luau` hash `9d05d1a4487be3f4ac45f22ead3b27db65856741fab9e9ed64abead22bd2a2d3` map-vote expiry fix (real pointer vote on authored project, result/request/swap, both clients active on `project:creator_tdm_map_proof_v1`) and covered the normal-menu pointer path; evidence `docs/evidence/luau-tdm/20270101-050524-tdm-acceptance-proof.md`. Spec decision log already records the fix and plan-parts-live's run; our duplicate proposal `proposal-32bdae831157` was rejected as superseded. Our sandbox runs `20270101_045547` (pre-fix HUD/scoreboard/results + defect) and `20270101_050102` (post-fix results/vote/swap/round3) remain the independent evidence.
- Client raycast check **proven** on generation 1790: run `20270101_053933` (project fixture `actor_client_raycast_probe_v1` in sandbox `.dev/client-raycast-worldprojects`; host client-01, target client-02 teleported to `(-20,0,2.31)`). Fixture isolation: `ghost_hat` local z moved 2.05 -> 8.0 (outside revolver's 2.0 m beam_thickness), only host rightArm posed `{0,-90,0}` above floor, target left unclaimed rest; calibration shot measured muzzle local `[2.6183,-0.72,0.94]` and camera aim was parallax-corrected so the bullet ray crosses the probe box. Results: ray through `ghost_hat` (`collision=false`) box distance 0.00075 m / box entry 32.188 m -> claimed target 0, hit count 0, hit_remote false, no weapon_blocked; ray through `antenna` (`collision=true`) box distance 0.0141 m / entry 31.889 m -> claimed target 2, hit count 1, hit_remote true, damage 15, no weapon_blocked. Evidence `docs/evidence/playable-character/20270101_053933-client-raycast-probe.json` + `20270101-053933-client-raycast-proof.md`; proof task `task-proof-e88aeec5bb1d` (`actor-client-raycast-v1`) proven (`evidence-5f6e492f0e3c`); spec `docs/specs/entity-editor/entity-editor.md` updated.
- Negative client probe evidence retained: run `20270101_052613` exposed `agent.aim` CamForward firing uninitialized `AimSolution.direction` (filed `issue-eb474eb43715`); run `20270101_053316` showed revolver 2 m beam hitting posed arm despite missing default-layout ghost_hat box. Neither is a claimed fix; our final proof uses crosshair look inputs and isolated fixture.
- Changelog `docs/changelog/2027-01-01/20270101_053300-tdm-hud-mapvote-fix-and-client-raycast-probe.md` validated. All own test runs stopped; host crash `issue-55883d1dde58` remains separate; human visual acceptance unclaimed.

## 2027-01-01 R-AIM-DIRECTION-01 aim owner fix and operator proof (mimita-continuation)

- Issue `issue-eb474eb43715`: fixed existing aim owner in two parts. Generation **1791** (`game-dll-20270101T064429900417Z-2c6589`) compiled `computeAim` initialization/CamForward normalized direction and `agent.aim` rejection/requested-direction + server attack `aim_origin`/`aim_dir`/`muzzle_pos` fields. Negative proof run `20270101_073606` on gen 1791 exposed repeated `GamemodeRuntimeResolver::applyClient` mode-state packets clearing the `agent.aim` CamForward override before `agent.shoot` (fired direction dot 0.999566). Fixed in `src/gamemode/gamemode-runtime-resolver.cpp` via `applyGameplayAimPolicy` key gating (reset in `clearClient`), build note `978d5589f1fe`, approved request `build-request-06051b536f14`, generation **1793** (`game-dll-20270101T074413958939Z-06e50e`, DLL sha `f476efdf...`). Postmortem total 200.6 s (overrun 80.6 s; queue wait 42.4 s, compile 45.5 s, CPU 95%, min RAM 650.8 MB).
- Final operator proof run **`20270101_080318`** on generation 1793 (isolated `rpg-grasslands` client-01/server-01, operator `equipweapon revolver`, `npc_delete_all`, baseline, look `450 -60`/`-900 180` rotated camera, W moving case 69.807 m horizontal displacement, four syntax invalid aims, settled-camera at-camera rejection distance 4.77e-7 m, post-invalid shot): all 5 aims requested/camera_front dots >=0.99999998; all 5 shots accepted/miss matching claim 0; requested vs client fired/camera_forward/local_request and server received/result aim_dir dots >=0.99999994, fired_camera_forward_dot 1.0; all invalid inputs rejected expected reasons with zero applied events and zero applied events between valid aim and post-invalid shot. Analyzer `all_checks_ok: true`; evidence `docs/evidence/aim-direction/20270101_080318-aim-direction-proof.json` and `20270101-080318-aim-direction-proof.md`; 19 MP4 clips + PNG sidecars under `docs/evidence/aim-direction/20270101_080318-*`; operator reports `20270101_080318-operator-*.json`.
- Proof task `aim-direction-parity-v1` proof `task-proof-4cdb1b2a82a7` proven; issue evidence `evidence-895847c2fa0c` proven; issue `issue-eb474eb43715` updated with root trace/postmortem/proof. Specs `docs/specs/weapons/weapons.md` (`R-AIM-DIRECTION-01` + Decision log) and `docs/specs/dev-loop/dev-loop.md` updated. Changelog `docs/changelog/2027-01-01/20270101_081500-aim-direction-owner-fix-and-proof.md` validated.
- Limits: human visual acceptance unclaimed; final proof uses isolated single-client RPG with goblins deleted and accepted miss shots at fixed sky point (entity hit raycast separately proven by run `20270101_053933`); host crash `issue-55883d1dde58` remains separate/intermittent/unclaimed; final proof did not use map-editor Play Test host or second client. All own test runs stopped; edit leases released.
