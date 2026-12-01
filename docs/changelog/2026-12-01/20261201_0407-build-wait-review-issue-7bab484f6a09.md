# Build-wait review: game-dll-build wait at game_build (issue-7bab484f6a09)

- Timestamp: `2026-12-01T04:07:00Z`
- Agent: `build-wait-reviewer`
- Wake: `wake-c2a4be16cd30`
- Issue: `issue-7bab484f6a09`
- Result: reviewed the over-budget wait and appended the evidence-backed review. No source edit, no build, no test run, no process stopped, no file claimed.

The wait `game-dll-build:2026-12-01T03:29:39.208Z` (kind `game-dll-build`, stage `game_build`, elapsed 62.213s vs 60.0s budget) was truthful: attempt `game-dll-20261201T032939278356Z-399534` ran 2026-12-01T03:29:39.278Z -> 03:39:35.194Z, total 595.917s, success, generation 946. The 62.2s wait fired ~534s before completion. Compile was 531.4s for 24 TUs at jobs=1 with per-TU queue_wait mean 297.4s / max 511.8s; changed `src/video/frame-pacer.h` fanned one header into 24 compiles. Direct host samples: mean CPU 65.35%, peak 96.0%, minimum free memory ~370.7 MiB (`.dev/build-timings/game-dll-20261201T032939278356Z-399534.json`).

Detector acceptance half passed: one `dev-loop.wait.over_budget` + one `dev-loop.wait.reviewer-wake`, issue created 03:30:41.545Z, one wake request `wake-c2a4be16cd30` queued 03:30:42.028Z. The `build/run IDs` half did NOT: `evidence.build_id` = `2026-11-30T06:53:14.724296Z` (the dev-loop's last successful build / `self.latest_build`), not the waited-on attempt; `evidence.generation` = null (in-progress generation 946 appears only in the reason tail). `evidence.reason` is the last 240 chars of the raw `[GAME_STAGE]` JSON (`26.472,"build_attempt_id":…`), not a readable message. Root causes: `dev-loop.py:3919-3921` uses `self.latest_build` / `self.game_build_generation` (set only on completion at `dev-loop.py:3277`), and `_record_game_build_output:3129-3160` stores `line[-240:]` as `game_build_detail`.

Wake dispatch latency recurred: `wake-c2a4be16cd30` was first launched to `codex` at 03:30:49.9 (pid 29960) with no reviewer progress, recovered as stale at 03:57:49.490Z, retried to `opencode`, and actually launched the reviewer at 03:57:50.959Z (~27m 9s after queue).

Coordination changes (issue discussions only): review on `issue-7bab484f6a09`; reason-field recurrence on `issue-6e08d89b55e3`; build_id/generation + 60s-budget noise evidence on umbrella `issue-9a4503f6ed68`; dispatch-latency recurrence on `issue-84c584957e65`; one new `gap_key build-resource-sampling:game-dll-20261201T032939278356Z-399534` on `issue-136d4553ff92`. Build/tooling evidence only; no runtime or gameplay proof claimed.
