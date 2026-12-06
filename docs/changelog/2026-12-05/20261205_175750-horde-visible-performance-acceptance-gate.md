# Horde visible performance acceptance gate

- Date: 2026-12-05
- Session ID: session-439fd5e6b201
- Owner: `juggernaut-horde-performance`
- Issue: `issue-8bfc1ca56222`
- Branch/base: `codex/creative-studio` / `a8c06f537021f34d0bb5af0a99d67b5b8013906c`
- Status: in progress; no behavior or release gate is accepted.

## Changes

- Added `devscripts/perf-goal-gate.py`. It audits pinned run manifests and client/server JSONL for raw frame and tick samples, common-clock coverage, uncapped/focused execution, visible window observations, server rate/drift/drop data, and Horde spawn/movement/pursuit/combat events. It reports frame percentiles and frame-time range separately from display refresh.
- Added a read-only Win32 window query for recording visible/non-minimized client window observations. It does not focus, move, or control the game.
- Appended measured gate status and the continuing build/runtime next step to `docs/issues/bug/20261120-juggernaut-67-npc-runtime-misses-60-hz-and-240-f-issue-8bfc1ca56222.md`.

## Validation

- `python -m py_compile devscripts/perf-goal-gate.py` — passed.
- `python devscripts/perf-goal-gate.py --self-test` — passed; 15 injected failures were rejected: over-budget frame, overflow, late tick, dropped tick, low Hz, frame sequence gap, headless launch, minimized window, lost focus, frame cap, missing drift, tick count mismatch, missing NPC combat, rate-window gap, and coverage gap.
- Read-only Win32 API smoke check against the current Python process — passed; it returned no windows and did not change desktop focus.
- `python devscripts/perf-goal-gate.py 20261205_165613` — failed acceptance. This run has 0.000 seconds of common-clock raw frame/tick/rate coverage and no paired visibility observations. The report does not infer an FPS value from the missing samples.
- No game build or new game run was started in this session.

## Pinned evidence and remaining gates

- Diagnostic run: `20261205_165613`, Juggernaut Horde, `dust2cyberiav4`, one player and 99 NPCs; EXE build `2026-12-04T23:02:41.343781Z`, SHA `a1d0757fd664182576b6f7b6f3b15949f7200247c297084e1b07aeb18cab016a`; DLL generation 1045, SHA `bba6695f73452aa2ce33d489df4d53c06b9817f1ea71d54254016afc124e48a7`.
- Shared DLL attempt `game-dll-20261205T172742023693Z-e5457c` published generation 1047, code hash `fa13a20b79597029c838eee9202088c80ada2791decfc77e685c66d36202824a`; 136.157 seconds total, 106.25 compile, 9.75 link, 5.047 object scan, 0.547 publish; measured CPU peaked at 100%, minimum available memory 817.2 MB. It did not refresh the resident EXE.
- The root dev-loop still reports `published_stale`; the only live game process found is the preserved user-owned Vehicle Freeplay server, not a Horde test. Dirty `src/network/server.cpp` contains raw tick timing changes not present in the pinned EXE. A bounded owner signal was broadcast at 17:53:04 UTC; no response was present at the last inbox check.
- Next: resolve source ownership/readiness, request and seal the approved cold EXE build through the root dev-loop, then run a visible uncapped pinned Horde client and authoritative server with paired window observations. Continue until performance, gameplay, regression, and release-ready gates pass or a specific human decision is required.
