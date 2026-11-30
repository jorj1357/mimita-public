# Build-wait review: exe-build-queue wait at build_pending (issue-24f240dae10e)

- Timestamp: `2026-11-30T06:45:00Z`
- Agent: `build-wait-reviewer`
- Wake: `wake-b563e045683d`
- Issue: `issue-24f240dae10e`
- Result: reviewed the over-budget wait, appended the evidence-backed review, corrected the earlier game-DLL review, and recorded one missing-journal occurrence. No source edit, no build, no test run, no process stopped.

The wait `exe-build-queue:48438.973` (60.62s, request `2026-11-30T06:16:25.764Z-302eaba9:mode3:cold`, created 06:17:27.003Z) was an EXE request queued behind the held game-DLL build slot, not an EXE worker stall. `dev-loop.py` `start_build_worker:4049-4050` deliberately serializes the EXE behind `game_build_worker`, and `queue_build_request:2814-2823` starts `pending_build_since_monotonic`.

The blocking attempt `game-dll-20261130T060957077248Z-2f79c6` (started 06:09:57.077Z) did not complete: it hit the 1080s worker limit, `completed_utc 06:27:59.385Z`, `total_seconds 1082.308`, `failed_phase=attempt_timeout`, `queue_wait_max=1068.989s`, `compiled=0/skipped=0`; resource peak host CPU 100.0%, mean 69.537%, minimum available memory ~373 MiB (`.dev/build-timings/game-dll-20261130T060957077248Z-2f79c6.json`). This corrects the 06:23:39Z review on `issue-f56d3cc23e73` that called the same run an expected long compile: it later failed by timeout.

The wake was queued exactly once (`wake.queued` 06:17:27.841Z, `WAKE_2c63d796cff14b3cbc591e04399004ab`), so the wake half of acceptance is met. Two defects remain: (1) `check_wait_budget` `exe-build-queue` (`dev-loop.py:3889-3906`) does not check `game_build_worker`/`game_build_status`, so every EXE queued >60s behind a game-DLL files a new issue (same as `issue-31d2a5715e73`; fix proposal `msg-87b285a31ee9` to `build-coordinator`, still unclaimed); (2) the blocking game-DLL attempt timed out under host pressure (`issue-f56d3cc23e73`).

Coordination changes (brain/issue docs only): review on `issue-24f240dae10e`; outcome/correction occurrence on `issue-f56d3cc23e73`; missing-journal occurrence on `issue-6e2d7b91e7d9`; review message to `build-coordinator` (`msg-5c61664ee240`, thread `thread-30ff11a01ac1ce4`). Cross-refs: `issue-31d2a5715e73`, `issue-6e08d89b55e3`, `issue-9a4503f6ed68`. Build/tooling evidence only; no runtime or gameplay proof is claimed.
