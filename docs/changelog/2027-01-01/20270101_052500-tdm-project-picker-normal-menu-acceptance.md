# Integrated TDM acceptance — authored-project map picker, normal-menu two-client match, live edit and project map switch

- Date: 2027-01-01 UTC
- Agent: plan-parts-live
- Issues: `issue-734b62c71cd1`, `issue-abf78ac324d9`
- Status: runtime proven on generation 1790; human visual acceptance remains open

## Task

Finish the authored-project map picker and Luau TDM HUD/scoreboard/results
milestone, and prove normal-menu launch, two-client match, live script editing
and map switching through the autonomous operator with synchronized clips and
events. Keep unresolved crash evidence tracked separately.

## Changes

- `src/luau/luau-script-host.cpp`: added server-only read capability
  `game.project_maps()` enumerating readable authored WorldProjects excluding
  internal runtime projects (`tdm-luau`, `settings-ui-runtime`,
  `updater-ui-runtime`), returning `{id, map_id="project:<id>", title}`.
- `config/luau/capabilities.json`, `config/luau/mimita-api.luau`,
  `docs/specs/mods/luau-api-reference.md`: registered/documented
  `game.project_maps` and regenerated via `devscripts/luau-api-docs.py`.
- `scripts/modes/tdm/init.luau`: `buildVoteCandidates()` appends authored
  project map IDs to `CONFIG.maps` (deduplicated, capped at 8); vote open log
  includes candidates; fallback/rotation uses the same candidate list.
- `scripts/modes/tdm/client.luau`: vote UI and log label project candidates as
  `AUTHORED PROJECT: <id>` through the existing `game.vote_map()` owner.
- Shared working-tree fix (authored concurrently by `mimita-continuation` in
  `scripts/modes/tdm/init.luau`, hash `9d05d1a4…`): removed the
  intermission-only phase gate from `updateMapVote()` so an expired 8-second
  vote outliving the 5-second intermission still resolves with
  `finish_map_vote`, `request_map` and map swap. Verified by this run.
- `config/hot-reload/packet-ledger.json`: refreshed via
  `packet_registry_codegen.py` before the build.
- `docs/specs/gamemodes/luau-authored-teamdeathmatch.md`: decision logs for
  authored-project candidate enumeration and expired-vote phase resolution;
  Slice 5 status updated with proof references and open human review.
- Operator plans and evidence: `devscripts/operator-plans/tdm_acceptance_normal_menu_stage1_v1.json`,
  `tdm_acceptance_run2_stageB_v1.json`, `tdm_acceptance_run2_stageC_v1.json`,
  `tdm_acceptance_run2_stageD_v1.json`,
  `docs/evidence/luau-tdm/20270101-050524-tdm-acceptance-proof.md` and
  `docs/evidence/luau-tdm/20270101-050524/` (operator report, watcher summaries,
  synchronized MP4 clips, 28 PNG frames/screenshots).

## Evidence

- **Build**: generation **1790** (`build-request-e768f31d39ce`, attempt
  `game-dll-20270101T042520049000Z-49373b`, compiled 2 TUs, total 212.139 s,
  slowest `luau-script-host.cpp` 119.256 s, link 28.707 s, no compile errors).
- **Run `20270101_050524` (generation 1790, isolated sandbox WorldProjects
  `.dev/tdm-acceptance-worldprojects-v2`, fixed `tdm-main` hash `9d05d1a4…`):**
  - Normal-menu TDM launch by real pointer input: Main Menu → Play → Community
    Servers → Competitive++ → Team Deathmatch → START SELECTED PRESET at
    `05:06:29.476Z` (`community.preset.launch_requested tdm_1`, GUI server
    port 1357 pid 11652, local gameplay ready `05:06:32.178Z`, client-01
    active on dust2 `05:06:41.239Z`).
  - Client-02 joined via `agent.join 127.0.0.1:1357` terminal fixture at
    `05:06:56.292Z`; both clients active on dust2 (`05:06:56.563Z`, 11
    participants).
  - Luau HUD state events: client-01 1745, client-02 1678. Real Tab input on
    client-01 toggled `tdm.scoreboard.toggled` open/closed (row_count 11).
  - Results overlay captured on both clients (`tdm.results.shown` round 6
    BLUE WINS 26–12, 5 synchronized frames per client at `05:20:31.79Z`).
  - Live edit via `worldproject script-save` changed working client script
    `b0670ca6… → 44068bee…`; both clients reloaded at `05:08:47.355/378Z` and
    emitted HUD title `TEAM DEATHMATCH LIVE 1790` (1467/1431 events).
  - Vote at `05:14:33.319Z` offered
    `project:creator_tdm_map_proof_v1`; real pointer click on
    `tdm_vote_4` at `05:14:33.470Z` (`text="4. AUTHORED PROJECT: creator_tdm_map_proof_v1  [0 votes]"`)
    cast the vote at `05:14:33.493Z`; vote resolved `project:creator_tdm_map_proof_v1`
    at `05:14:41.981Z`, `request_map` accepted=true, `map.swap.applied`
    (`base_world=arena1`, `spawn_points=3`) at `05:14:43.974Z`; both clients
    reached `network.mode.active` on `project:creator_tdm_map_proof_v1` at
    `05:14:44.865/873Z`.
  - Earlier zero-vote rotation in the same run resolved `mimita-verticaltdm`
    at `05:09:54.243Z` and swapped at `05:09:58.167Z`.
  - Operator report: 17/17 steps evidenced, 0 failed; 14 synchronized clips
    (`active_hud`, `scoreboard`, `live_edit`, `vote_project`, `project_map`,
    `project_scoreboard`, `results` × host/remote) plus 28 PNGs.
  - No `luau.script.failed`, `luau.api.denied` or crash directory entries.
- **Earlier generation 1788 HUD proof** (`20270101_042113`/`042611`,
  `docs/evidence/luau-tdm/20270101-042113-tdm-hud-proof.md`): invalid edit
  retention, restart persistence and results/scoreboard screenshots remain
  valid for the same client script baseline.

## Decision record

- **Problem and evidence.** TDM vote candidates were hardcoded to registered
  maps (`CONFIG.maps`), so saved authored projects were not selectable despite
  the `project:<id>` loader already existing. In gen 1790 run
  `20270101_044634` the candidate list included
  `project:creator_tdm_map_proof_v1` and a real pointer vote cast succeeded,
  but the 8-second vote outlived the 5-second intermission while
  `updateMapVote()` returned outside `intermission`, so the vote never
  resolved and no map switched (confirmed also on earlier gen 1788
  `20270101_043128`).
- **Alternatives rejected.** Hardcoding project IDs into `CONFIG.maps` was
  rejected because authored projects are dynamic user data; letting the client
  read the host filesystem was rejected as wrong authority; adding a second
  vote or map-load owner was rejected because native/authoritative vote and
  `game.request_map` owners already exist; shortening `map_vote_seconds` below
  human vote time or extending the documented five-second intermission was
  rejected as pacing changes; approving the operator's own vote through a
  timer was rejected because event-driven resolution is needed inside the
  8-second window.
- **Chosen option.** Add read-only `game.project_maps()` over the existing
  `WorldProjectStore::listProjects/readWorking` owner; have the TDM server
  script append those `project:<id>` candidates to the vote list and the
  client script label them `AUTHORED PROJECT: <id>`; remove the
  intermission-only gate in `updateMapVote()` so the script closes an expired
  vote in whatever phase it expires and requests/applies the selected map;
  drive the cross-menu and vote pointer inputs through the autonomous
  operator/client command path on a pinned generation and capture synchronized
  frames.
- **Why chosen.** Reuses existing project store, map loader, vote owner and
  `game.request_map`; keeps client read-only and server authoritative; changes
  no native DLL beyond the capability entry and preserves documented round
  pacing while fixing the real lifecycle defect.
- **Falsifiable check.** On generation 1790 with a saved authored project:
  `luau.game.map_vote_opened` contains `project:<id>`, a real pointer click on
  the project vote button emits `gui.button.clicked input=pointer` and
  `luau.game.map_vote_cast map=project:<id>`, the expired vote emits
  `luau.game.map_vote_result`, accepted `request_map` and `map.swap.applied`,
  and both clients reach `network.mode.active` on the project map; normal-menu
  launch emits `community.preset.launch_requested` + `network.gui-server.launch`
  without CLI server/client mode args; a live script-save reloads both clients
  and changes rendered HUD state. All observed true in run `20270101_050524`;
  remaining limits (human visual review, test fixtures for mainmenu/join/script-save,
  time-critical vote click sent by watcher via operator queue) are documented
  in the evidence proof.
