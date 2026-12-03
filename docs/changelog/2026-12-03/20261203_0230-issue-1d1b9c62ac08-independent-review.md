# 2026-12-03T02:30Z — issue-1d1b9c62ac08 independent review

Agent: issue-review-sweeper (wake-9bbea20d2b20)
Task: one bounded, read-only independent review of issue-1d1b9c62ac08.

## What changed

- Appended review 745 to `issue-1d1b9c62ac08` (verdict `unverified`).
- Appended one evidence-backed process proposal to `issue-91e3384b219b`:
  materialize a repeated top discriminating check as one claimable task.
- Updated `docs/issues/README.md` (generated issue index).

No source, build, test run, issue close, or fix was performed.

## Evidence used

- Readiness: ready=true, score 8/8, missing=[], state `in_review`; one open task `payload-arcade-npc-grounding` (owner payload-arcade-collision-fix). `proof list --issue issue-1d1b9c62ac08` returned `[]`.
- Published generation advanced 949 -> 976 (`build/game/current.json`): dll `build\game\generation-976\game-g976.dll`, code_hash `de582050cf558b7e...`, generated 2026-12-02T15:41:06.331Z, source_root `.dev/build-snapshots/game-dll-20261202T154041365737Z-1a6ed6/source`.
- Collision delta vs the 2026-12-01 review: `physics-collision-glb-main.cpp` unchanged (`91b8d4ee2ec44b40...`); `server-npcs.cpp` changed `a73291512acb4762` -> `bd860b1c816f9d30` (+79 lines: roster-adoption amortization + `ground_clamp_ms` timer); `physics-collision-glb-sweep-slide.cpp` changed `a6a1c27c32acd192` -> `4195cb241d72be09` (instrumentation: `initial_candidates`, `broadphase_ms`, `sweep_ms`, `body_samples`). Below-map guard logic unchanged at `src/network/server-npcs.cpp:3236-3267`.
- New current-generation failure evidence: `logs/2026-12-02/20261202_154124` (game_generation=976, game_dll_sha256=`de582050...`, launch mode 44 juggernaut horde, dust2cyberiav4, ~180 s) has 27 `npc.below-map.respawned` across 25 actors, 91 `npc.spawn.resolved`, 2984 `npc.collision.fall-sample`, 447 `collision.capsule-world.solve` with `arcade_mode=true`.
- Exact scenario still unrun: scan of every retained `run.json` under `logs/` shows 0 with `launch_mode` 57, no `map=funworld3`+`gamemode=payload` journal, and no current-generation (>=949) payload journal. Only funworld3 run is `20261202_063837` (`funworld3nothing`, gen 953, failed).

## Next step

Owner runs launch mode 57 (`--test-profile npc-navigation --test-launch-mode 57 --test-game-generation 976`) with a real mode start, then classifies each below-map actor using both `npc.collision.fall-sample` and the new `collision.capsule-world.solve` fields (gather vs sweep vs unauthored void). Do not reuse dust2/juggernaut/payload1/mimita-pipes numbers as funworld3 proof.

## Pre-existing changes

`devscripts/blender-ai`, `devscripts/dev_loop/gui.py`, `docs/specs/dev-loop/dashboard.md`, the rocket-league issue doc, and the new dashboard issue doc were already modified/untracked before this session and were not touched by it.
