# Server creation and join crash handoff

## Identity and goal

- 2026-12-20, `server-join-crash-fix`, checkout `C:\mimita-v9`, branch `codex/creative-studio`.
- Issue `issue-84b3d602c5ba`. The user wants a real dev-loop server creation and client join regression to pass.
- Continuation requested from `build_observer`. Check the coordination board before editing shared files.

## State and evidence

- The `server-join-regression` profile runs vehicle match on `rl_arena` through the isolated dev-loop controller. It requires server ready, map receipt, spawn assignment, client acceptance, map readiness, spawn application and snapshot application. It rejects crashes and early process exits.
- Controller checks and existing network trace checks passed in the earlier session. Live success remains **unproven**.
- Run `20261220_195518`, generation 1434, failed with `0xC0000374`. Run `20261220_204141`, generation 1435, EXE SHA-256 `8a0293611889bc1e34e0a5418c0ccf9b00a3b4c402efdb6e255d2278e8c58f9d`, failed with `0xC0000005` before logger startup. Run `20261220_204511` also failed with `0xC0000374` using an older EXE. Journals and crash reports are in `logs/2026-12-20/<run>/`.
- Generation 1434 symbols showed `AuthoredBlock` destruction and `MapObjectiveConfig` move from different header snapshots. This strongly suggests stale mixed layouts. The exact corrupting write is unknown. The 1435 crash stack resolved to `StructuredLogger::writeEvent` via `hostLogWorkerMain` in the EXE. Investigate separately if it survives a coherent rebuild.
- `devscripts/game_build_worker.py` records per-object header signatures and invalidates missing or mismatched identities. `docs/specs/dev-loop/build-time-observability.md` records `R-BUILD-HEADER-IDENTITY-01`. Legacy objects require recompilation once. The focused header identity tests passed. The full snapshot test suite had one Windows junction permission error in the sandbox.
- The active approved request is `build-request-a69005b4769b`, attempt `game-dll-20261220T201101458206Z-e73e59`. Published generation is still 1435. No successful new DLL or join proof yet.

## Why the build is slow

At 20:47 UTC, 133 of 789 translation units had completed in 2,189.6 seconds, about 17%. The worker was using one job, with a peak of two. At the same rate, total time would be about 216 minutes. This is a rough extrapolation because translation units vary in cost. The driver has a 3,600-second attempt ceiling. Expect a timeout unless capacity changes substantially. Completed objects may be reusable on the next approved attempt. Verify their sidecars and the postmortem.
- `devscripts/dev_loop/build_resource_sampler.py:207` calculates `max(1, floor((available_MiB - 1536) / 768))`, capped by logical CPUs minus one and 10. With 12 logical CPUs, 2 jobs need at least 2,304 MiB available, 3 need 3,072 MiB, 4 need 3,840 MiB. `--jobs` caps capacity and cannot force a higher minimum.
- At 20:47:31 UTC the host had about 2,236 MiB available and 86.9% CPU usage. At 20:43:53 UTC it had 1,122 MiB available and 97.2% CPU usage. The compiler was contending with other applications. The resource journal is `.dev/build-timings/game-dll-20261220T201101458206Z-e73e59.resource.jsonl`.
- For faster builds, free memory and CPU by voluntarily closing heavy applications, then check sustained headroom. Forcing a higher minimum can cause paging or out-of-memory failures. A better long-term change would measure compiler peak memory and adjust the budget from evidence, with a safety reserve and a regression test. Treat that as separate build-policy work requiring its own spec and approval.

## Next steps

1. Observe the existing attempt to terminal through the coordination workflow. Do not start a second build or stop other people's applications. Read `.dev/build-timings/<attempt>.json` and its postmortem, including completed objects and failure reason.
2. If it timed out, verify reusable signed objects and source coherence. Request the next build through `agent-coord.py build request --auto` and the approved root dev-loop path. Do not invoke compilers or workers directly. Read each postmortem. Avoid weakening header identity checks to make the build faster.
3. Once a coherent DLL is published, pin its generation and the intended EXE. Run `python devscripts/dev-loop.py --start-test-run --test-headless --test-profile server-join-regression --test-launch-mode 83 --test-game-generation <generation>`.
4. Inspect `logs/2026-12-20/<run>/run.json` and `dev-loop/events.jsonl`. Require all join integrity events and both processes alive. Stop only the test run you own with `--stop-test-run <run>`. If it fails, symbolize the crash and trace the first incorrect step. A new EXE may be necessary if the host logger remains implicated.
5. Update the regression record and issue with the pinned runtime proof. Finish the session changelog and validate it with `python devscripts/changelog.py --validate <path>`.

## Ownership and limits

This session changed `devscripts/dev_loop/parallel_test_runs.py`, `devscripts/dev-profiles/server-join-regression.json`, `devscripts/game_build_worker.py`, `devscripts/quality/test_game_build_snapshot.py`, `src/gamemode/map-config.cpp`, the related networking/build specs and regression record. Preserve unrelated changes in the shared tree. Check `agent-coord.py sync` and `board` for active leases. No object cache was quarantined. The build has not proved a successful join. The apparent mixed-layout cause remains an inference until a coherent build and live run pass.
