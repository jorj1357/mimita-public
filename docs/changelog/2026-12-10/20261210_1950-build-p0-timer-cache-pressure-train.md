# Build P0: end-to-end timer, pre-link assertion, pressure guard, train CLI

# Task

- Task ID: work-b89a83c9a389
- Session ID: work-b89a83c9a389
- Owner: build-p0-train
- Focus: P0 build-friction fixes from `issue-141261659b8e`
- Summary: Added seal→published timing to build summaries/postmortems, a pre-link object/COFF assertion, paging-aware RAM admission with measured per-job memory, and a coordination build-train CLI. No game-DLL compile was needed for these Python changes.
- Status: Timer, pre-link assertion, pressure guard, and train coordination CLI implemented and locally tested. Dev-loop train-build integration, the daemon restart needed to load the new timer, the live after-measurement, and the `map-editor-commands.cpp` split remain.
- Date, time, timezone: 2026-12-10T19:50:00+00:00
- Branch: codex/creative-studio
- Base commit: efe18126ccb1e4bc3b987a2cda47040166220a5d
- Final commit: efe18126ccb1e4bc3b987a2cda47040166220a5d (uncommitted working tree)

# Pre-existing changes

- Shared tree with other agents' work; unrelated changes preserved.
- `issue-141261659b8e` and the train/conflict/performance specs are the contract.

# Requested behavior

Add the end-to-end build timer, the pre-link/cache assertion, the build train, and the paging/RAM admission guard; measure seal→activated before and after; then split `map-editor-commands.cpp`.

# Decision record

## Change: end-to-end timer

- Problem: reports used overlapping stages (queue 653 s, one TU 607 s, build 1038 s) and could not answer “seal to running build.”
- Options: (1) keep stage metrics only (rejected: no single number); (2) add `seal → build start → published` to every summary/postmortem and a top-level event (chosen).
- Why: one wall-clock number is the acceptance metric; stages explain it.
- Falsifiable check: a build summary/postmortem contains `end_to_end` with non-null `seal_to_published_seconds`; activation is measured separately from the run journal.
- Rollback: remove `end_to_end` fields.

## Change: pre-link object assertion

- Problem: a link failed on undefined `ScenarioRecorder::instance()` / `PauseMenu::isOpen()` while the TUs were skipped; 288-byte empty object stubs caused retries.
- Options: (1) rely on the cache marker (rejected: it already passed); (2) verify every link input exists, is non-empty, and has a valid COFF machine before link (chosen).
- Why: fails in seconds with the exact path instead of a long link and a repair cycle.
- Falsifiable check: a missing/0-byte/288-byte-zero object is rejected with `object_verify_failed` naming it; a valid build is unaffected.
- Rollback: remove the pre-link check.

## Change: paging-aware admission and measured jobs

- Problem: 279–343 MB free, 9→1 jobs, 532 s queue wait, 1080 s timeouts.
- Options: (1) remove the job cap (rejected: more jobs with no RAM is slower); (2) 2048 MB floor, pagefile/paging guard, 1536 MB reserve and 768 MB per job, 10 hard max (chosen).
- Why: protect the one number (seal→activated) by preventing thrash; 4–6 jobs on 16 GB is the practical target.
- Falsifiable check: admission stays queued while paging/free-RAM pressure exists and starts after healthy samples; job capacity drops instead of thrashing.
- Rollback: restore 1024/384 constants.

## Change: build train CLI

- Problem: agents filed separate builds and waited behind each other; a train needs one shared readiness/conflict record.
- Options: (1) per-agent build requests (rejected); (2) coordination train with join/ready/resolve/seal that files one integration request (chosen for P0).
- Why: removes duplicate per-agent builds and makes conflicts explicit without changing the compiler.
- Falsifiable check: two agents join one train with overlapping paths; a conflict is reported; resolving it and marking both ready seals one request with the union paths; no second request is filed.
- Rollback: stop using `agent-train.py`; the existing per-agent queue remains.
- Gap: `train-build` does not yet enforce the sealed manifest in the dev-loop snapshot; the seal records hashes and one request, and dev-loop enforcement is the next task.

# Exact implementation changes

- `devscripts/dev_loop/game_build.py`: `_end_to_end_timing`, `end_to_end` in the attempt summary.
- `devscripts/dev_loop/build_postmortem.py`: `end_to_end` in the postmortem.
- `devscripts/dev-loop.py`: `end_to_end` in `dev-loop.game-generation.ready`.
- `devscripts/game_build_worker.py`: `verify_link_object_inputs` and `link.input_verify` before link; rejects missing/empty/invalid-COFF objects.
- `devscripts/dev_loop/build_resource_sampler.py`: 2048 MB RAM floor, pagefile/paging guard (`swap_percent`, `swap_free_mb`), 1536/768 jobs constants.
- `devscripts/agent-train.py`: open/join/ready/resolve/status/seal; seal writes a manifest and files one `agent-coord build request --auto` with the union paths.
- Docs: `agent-build-queue.md`, `build-performance-budget.md` updated for the 2048/1536/768/paging policy.

# Evidence

Before (historical, computed with the new timer):
- Generation 1179: seal 17:09:20.409Z → start 17:09:34.185Z (13.776 s) → published 17:27:16.769Z (**1076.36 s**); no activation event for 1179 in the root run.
- Generation 1191: seal 18:53:17.368Z → start 18:53:27.028Z (9.660 s) → published 18:54:25.271Z (**67.903 s**) → activated 18:54:26.157Z (**68.789 s** seal→activated; 0.886 s publish→activate).

Tests:
- `python -m py_compile` on all changed Python files: pass.
- `python -m unittest devscripts.quality.test_build_coordinator -v`: 8/8 pass.
- `agent-train.py` open/join/conflict/ready/resolve/status: pass (test train removed).
- Pre-link helper: rejects 0-byte and 288-byte zero-machine objects, accepts a valid COFF header.

# Gaps and next steps

- Restart the dev-loop daemon so the new `game_build.py` timer is loaded; run one real build and record the **after** seal→activated number.
- Integrate the train seal with a dev-loop `train-build` action that consumes the sealed manifest (hash-checked snapshot), rather than only filing one request.
- Split `map-editor-commands.cpp` (607 s) after a compile-hotspot/header inventory; not started.
- Add paging samples to the summary and postmortem suggestions.

# Validation commands

- `python -m py_compile devscripts/dev_loop/game_build.py devscripts/dev_loop/build_postmortem.py devscripts/dev_loop/build_resource_sampler.py devscripts/game_build_worker.py devscripts/dev-loop.py devscripts/agent-train.py`
- `python -m unittest devscripts.quality.test_build_coordinator`
- `python devscripts/changelog.py --validate docs/changelog/2026-12-10/20261210_1950-build-p0-timer-cache-pressure-train.md`

# Human acceptance

Not claimed. The P0 code is locally tested; the live after-measurement and the TU split are still pending.

## Hotspot inventory (measured, no build)

Added `devscripts/compile-hotspots.py`; it reads existing build timings and
direct includes. Top measured TUs (max seconds, samples):

`map-editor-commands.cpp` 607.4 s (4x), `map-config.cpp` 504.3 s (1x),
`server-gamemode.cpp` 488.4 s (9x), `luau-script-host.cpp` 481.2 s (8x),
`engine-tick-camera.cpp` 476.6 s (4x), `server-policy-module.cpp` 475.8 s (2x),
`map-editor.cpp` 467.7 s (9x), `engine-tick-ui-game-hud.cpp` 448.2 s (9x).

Top project headers by direct include count: `debug/debug-log.h` 268,
`debug/structured-log.h` 216, `entities/player.h` 139, `devtools/terminal.h`
118, `world/world.h` 112, `camera.h` 96, `terminal/terminal-state.h` 93,
`npc/npc.h` 92.

The split order is therefore: `map-editor-commands.cpp` first, then
`server-gamemode.cpp` and `luau-script-host.cpp` (also reduces agent overlap),
then `map-config.cpp`/`map-editor.cpp`; header hygiene starts with
`debug-log.h`/`structured-log.h`/`player.h`/`terminal.h`. The split itself is
not done; this is the measured boundary input.

## Train-build and daemon restart (2026-12-10 22:30 UTC)

- Added `dev-loop.py --request train-build --train <id>`: it reads the sealed
  train JSON, verifies every sealed path hash against the current tree, rejects
  with `train.snapshot.mismatch` on any difference, and queues one build with
  the train id. `--train` and the `train-build` choice were added to the CLI.
- Restarted the checkout dev-loop to load the new Python: old daemon pid 24952 →
  new daemon pid 11460 (watchdog 22288, dashboard 22256). The restart stopped
  run `20261210_190953`; a replacement run `20261210_222528` (mode 60, rl_arena)
  was launched. This did not preserve the previous game pair; recorded honestly.
- The launch used the already-published artifact, so no new game-DLL attempt
  summary was created and the **after** seal→activated measurement is still
  pending. The host showed 1169 MB free, below the new 2048 MB admission floor,
  so a new train would intentionally queue until pressure clears.
- `map-editor-commands.cpp` split remains pending; the hotspot inventory gives
  the order and measured targets.

Validation: Python compile pass for `dev-loop.py`, `dev_loop/cli.py`,
`agent-train.py`; CLI exposes `train-build --train`. No new game DLL build ran.

