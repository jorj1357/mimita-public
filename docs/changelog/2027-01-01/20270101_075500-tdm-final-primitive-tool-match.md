# Final two-client TDM match — playable primitive character + authored Primitive Pulse Tool on pinned generation 1790

- Date: 2027-01-01 UTC
- Agent: plan-parts-live
- Issues: `issue-734b62c71cd1`, `issue-e449b56a4e8b`,
  `issue-1540e405a223` (new: isolated-run generation pinning / hot-swap defect)
- Status: runtime proven on pinned generation 1790; human visual acceptance
  remains open

## Task

Use generation **1790** as the integrated TDM proof baseline, verify remaining
network and crash issues, then run a final two-client TDM match using the
playable primitive character and authored Primitive Pulse Tool together,
capture synchronized clips/evidence, and report remaining gaps precisely while
leaving human visual acceptance open.

## Changes

- No repository gameplay source was edited. Added durable evidence:
  `docs/evidence/luau-tdm/20270101-073909-tdm-primitive-tool-final-match-proof.md`
  and `docs/evidence/luau-tdm/20270101-073909/` (final summary, results watcher,
  pair sync timings, generation pinning record, hot-swap defect evidence, 10
  MP4 clips + manifests, 24 PNG/JSON screenshot files).
- Added issue `issue-1540e405a223` for the isolated test-run generation pinning
  and hot-swap defects discovered while producing the match.
- Updated `docs/specs/gamemodes/luau-authored-teamdeathmatch.md` Decision log
  and Slice 5 proof reference with this match and the pinning caveat.
- Sandbox fixture (not in repo): `.dev/tdm-final-worldprojects/tdm-luau`
  containing the 8-part `player_character` + authored Tool map from
  `game_authoring_actor_correctness_v1`, with sandbox-only `tdm-main` tuning
  (`time_limit_seconds=60`, `results_seconds=15`, `beam.enabled=false`,
  `maps={"project:tdm-luau"}`) and `attach_tool_script_client` added to the
  working scripts.

## Evidence

- **Build/baseline**: generation **1790**
  (`build/game/generation-1790/game-g1790.dll`, sha256
  `000b45fe0d600b8e06c1811513a33e5261e3a544ad02293b163ee28f19b59a20`).
- **Remaining issue verification**:
  - Crash soak run `20270101_063814` on gen 1790:
    `docs/evidence/crashes/20270101_063814-host-stale-soak-gen1790.json`
    verdict `no_crash_observed` (host stale at 2517 ms silence, lost at
    10002 ms silence, process alive >30 s after client kill, no
    `process.crash`, crash dir empty). `issue-55883d1dde58` remains open.
  - Network late-join snapshot check run `20270101_064043` on gen 1790:
    `docs/evidence/luau-tdm/20270101-064043-network-latejoin-verification.json`
    received `luau.remote_project.received {bytes=21001, script_count=2}` and
    loaded both map client scripts with no rejection in that attempt.
    `issue-968b4a30abcf` remains open intermittently.
- **Pinning caveat**: runs `20270101_065944` and `20270101_072049` were
  contaminated by automatic hot-swap from gen 1790 to gen 1791/1792
  (`20270101-072049-065944-hotswap-defect.json`); in `072049`, client-02
  swapped 1791→1792 at `07:23:48.068Z` and stopped `tdm-client` /
  `attach_tool_script_client` at `07:23:48.077Z` without reloading them
  (native fallback HUD). New issue `issue-1540e405a223`.
- **Final match run `20270101_073909` (all three processes verified gen 1790,
  zero `game.generation.swap_begin` events; `generation_pinning.json`):**
  - Map swap `luau.game.request_map` accepted and `map.swap.applied
    project:tdm-luau` at `07:40:51.175/615Z`; both clients active on
    `project:tdm-luau` TDM at `07:40:52.461/472Z`; server attached
    `attach_anim_script` + `attach_tool_script_server` at
    `07:40:51.651/652Z`.
  - Both clients bound the 8-part `player_character` locally and remotely
    (`client.player.primitive.bind` 3 events each; names antenna, ghost_hat,
    head, leftArm, leftLeg, rightArm, rightLeg, torso); server animation claims
    for players 1 and 2 had `node_count=8`.
  - Both clients loaded `tdm-client` (`b0670ca6…`) and
    `attach_tool_script_client` (`e16b397f…`), rendered Luau TDM HUD and Tool
    HUD (`primitive_tool.client_ui` 80/73 events; visible in clips/screenshots).
  - Both clients used the authored Tool in active round 4:
    `weapon.attack.received` at `07:44:09.099/132Z`;
    `primitive_tool.use` player 1 wound 40 health 100→60 at `07:44:09.105Z`
    and player 2 heal 25 health 3→28 at `07:44:09.136Z`; sidecar health and
    frames match.
  - Both clients moved (`agent.move 1 0 30`; positions y −1.07→−10.91 and
    −18.48→−28.67), opened/closed scoreboard on injected Tab
    (`tdm.scoreboard.toggled open=true/false round=4 row_count=10` at
    `07:44:12.6/14.0Z`), and showed all 5 matching results overlays.
  - Final round 5 results: server commit `07:46:17.238Z` BLUE WINS 30–18;
    both clients `tdm.results.shown` `07:46:17.266/267Z`; synchronized results
    pairs captured `07:46:17.79–21.76Z`.
  - Synchronized pairs: 20 frames across 5 steps, offsets **0–248 ms, mean
    85.8 ms** (`pair_sync_times.json`); 10 MP4 clips with manifests under
    `docs/evidence/luau-tdm/20270101-073909/`.
  - Zero `luau.script.failed`, zero `luau.api.denied`, zero `process.crash`,
    empty `crashes/`.

## Decision record

- **Problem and evidence.** The final match needed to stay on generation 1790
  while using both the 8-part primitive character and authored Tool in one
  live two-client TDM match, with truthful synchronized captures and separate
  network/crash checks. Pinned isolated runs silently hot-swapped: the private
  `game-ready.json` was copied from the global latest published manifest and
  client-02 was launched without `MIMITA_GAME_DLL`/`MIMITA_GAME_READY`; run
  `072049` swapped client-02 1791→1792 mid-match and lost its map Luau scripts
  (`tdm-client`, `attach_tool_script_client` stopped at `07:23:48.077Z`).
  TDM normally auto-equips beam and unequips weapons, blocking the authored
  Tool slot; and the 8-NPC roster plus burst screenshot queueing caused capture
  lag in an earlier attempt.
- **Alternatives rejected.** Treating `065944`/`072049` as gen-1790 proof was
  rejected because they ran 1791/1792 (contaminated baseline); patching
  `devscripts/dev_loop/parallel_test_runs.py` immediately was rejected for this
  task because it is shared build/test authority and the fix belongs in
  `issue-1540e405a223`; editing shared `build/game/current.json` to fake gen
  1790 was rejected as unsafe shared build state; using a second dev-loop or
  worktree was rejected by shared-checkout authority; leaving the debug
  overlay or mislabeling frames as perfectly synchronized was rejected as
  inaccurate evidence.
- **Chosen option.** Run the final match in the isolated sandbox WorldProjects
  fixture with gen 1790 pinned for all three processes via the documented
  workaround (overwrite run-private `game-ready.json` to gen 1790 before the
  host watcher starts; pass `MIMITA_GAME_DLL` + `MIMITA_GAME_READY` in the
  environment inherited by `--start-test-client`), disable beam only in the
  sandbox `tdm-main` so the authored Tool slot works, and capture paired
  frames by queueing one pair at a time and waiting for both framebuffer
  sidecars before the next pair. File the pinning/hot-swap defect separately
  and keep the crash/snapshot issues open.
- **Why chosen.** It proves the requested two-client primitive-character +
  authored-Tool TDM behavior on the actual gen-1790 DLL without modifying
  shared source, shared build state, or another owner's leases, while
  recording the tooling defect and workaround honestly for follow-up.
- **Falsifiable check.** On pinned gen 1790: all three processes log
  `run.started game_generation=1790` and zero `game.generation.swap_begin`
  events; both clients bind 8-part `player_character`, load
  `tdm-client` + `attach_tool_script_client`, show TDM + Tool HUD, emit
  server `primitive_tool.use` for player 1 (wound) and player 2 (heal), toggle
  the scoreboard on both, and show the same 5 results with synchronized
  paired offsets <300 ms; crash soak stays alive with no crash, and the
  late-join snapshot check receives the project snapshot. All observed true in
  run `20270101_073909` (and supporting runs `063814`/`064043`); remaining
  limits (hot-swap pinning bug, fixtures/command inputs, self-targeted Tool,
  paired not frame-locked captures, open crash/snapshot issues, human visual
  acceptance open) are documented in the proof.

## Limits

- Human visual acceptance remains open.
- `issue-1540e405a223` (pinning/hot-swap) is filed, not fixed; final match used
  the documented workaround. Earlier runs `065944`/`072049` are excluded from
  gen-1790 claims.
- Maps/Tool scripts live in the sandbox fixture; Tool use used `equipweapon
  revolver` + `agent.shoot` command fixtures (self-targeted `on_attack`
  wound/heal), movement/Tab/screenshot used terminal command fixtures, and
  sandbox beam auto-equip was disabled. The debug overlay `GEN:` value shows
  published generation, not the active DLL.
- `issue-55883d1dde58` (crash) and `issue-968b4a30abcf` (snapshot) remain open;
  `issue-eb474eb43715` (aim) was not touched.
