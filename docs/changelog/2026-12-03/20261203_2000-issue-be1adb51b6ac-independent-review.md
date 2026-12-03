# 2026-12-03T20:00Z — issue-be1adb51b6ac independent review

Agent: issue-review-sweeper (wake wake-34daf8f20972)
Task: one bounded, read-only independent review of issue-be1adb51b6ac.

## What changed

- Appended review 30 to `issue-be1adb51b6ac` (verdict `evidence`).
- Appended one evidence-backed process proposal to `issue-91e3384b219b`
  (reinforcing the existing "materialize a repeated top discriminating check
  as one claimable task" proposal for the FCS current-generation run).
- Updated `docs/issues/README.md` (generated issue index).

No source, build, test run, issue close, proof claim, or fix was performed.

## Evidence used

- Readiness: ready=true, score 8/8, missing=[], state `in_review`,
  owner=fcs-npc-speed-combat-investigation, 2 tasks (fcs-npc-regression-repro
  in_progress no proof; fcs-objective-correction open).
- Proof status: task-proof-3ff7fb066ff8 (fcs-objective-correction) stale
  ("source changed: src/npc/npc.cpp"); task-proof-19abbe522e81
  (fcs-npc-objective-gameplay) stale; issue-be1adb51b6ac /
  task-proof-afde941ae9a0 unproven ("journal event predicate not found"). The
  issue's 8 integration evidence rows stop at build_generation 478 and their
  2026-11-22 journals are pruned.
- Current build: `build/game/current.json` generation 993, status ok,
  generated 2026-12-03T19:45:13Z, changed `src/input/gamepad-input.cpp`;
  dev-loop --status: lifecycle=game_build_succeeded,
  build=published_stale (latest_source=19), game-build published gen 993,
  run=RUNNING 20261203_193622_01 (team_deathmatch), no FCS runtime.
- Journal search: `rg -l --max-count 1 -i funcounterstrike logs --glob
  **/server-*/events*.jsonl` returns only
  `logs/2026-12-02/20261202_061614_01/server-01` (4 segments, last mtime
  2026-12-02T07:08:29Z). No 2026-12-03 FCS journal; the gen900 journal
  (`logs/2026-11-29/20261129_204856`) cited by review 713 is gone; 2026-11-22,
  2026-11-26, and 2026-11-27 dated roots are absent. The 12-03 "counterstrike"
  runs are launch_mode 5 `--no-npcs` combat-funnel runs, not Fun Counter Strike.
- Independent recount of 20261202_061614_01 (354,782 lines, t 0..3134.34 s,
  last tick 72196, generations 953/954/957): round.start 13 (all
  mode=funcounterstrike), round.result 12, objective.plant-start 5, planted 2
  (site B op 100016 t=1743.557; site A op 100017 t=2881.874),
  plant-interrupted 3, exploded 2, objective.defuse-start 0,
  defuse-interrupted 0, defused 0, kill.reward 132, server.damage.applied
  1187, server.death.transition 3, npc.stuck-episode 4746,
  npc.movement-progress-failed 1270. performance.server-tick-window: 3032
  windows, mean 23.81 ticks/s, median 24, p90 32, max 51, min 1, 0/3032 >=59,
  77/3032 <=10.
- Source drift since the journal: `git diff --name-only 05299bdf..HEAD --`
  FCS owner paths lists config/behavior-profiles.json, server-npcs.cpp,
  npc-behavior.h, npc-nav-graph.cpp/.h, npc-navigator.cpp, npc.cpp; commits
  include cd40a4ca, f0dc4f7d, 1ab088e5, 43226345, 41b6b4e0. Current HEAD
  41b6b4e0.
- `brain_check.build_resource_gaps` had 3 new build-resource-sampling gap_keys
  for today's builds (missing matched_prebuild_resource_baseline,
  host_commit_charge_and_limit, journal-aligned live workload metrics). They
  are build-telemetry gaps unrelated to this issue's acceptance, so they were
  recorded in the review but not appended here as unrelated chatter.

## Next step

Owner runs one pinned current-generation (>=993) Fun Counter Strike /
dust2cyberiav4 run through the root dev-loop, retains and pins the journal (or
a persisted measure-events report), and records plant -> defuse-start ->
defused with both sites plus per-CT post-plant context, movement/stuck, and
server tick windows. Do not reuse the gen953-957 or pruned gen900 numbers as
current-gen proof.

## Pre-existing changes

`config/gamemodes/survive_disasters.json`, `config/maps/funworld3.json`,
`config/mode-packs/survive_disasters.json`, `devscripts/blender-ai`,
`src/gamemode/*`, `src/interaction/world-interaction-runtime.cpp`,
`src/network/packets.h`, and the other issue docs shown by `git status` were
already modified by other agents before this session and were not touched.
