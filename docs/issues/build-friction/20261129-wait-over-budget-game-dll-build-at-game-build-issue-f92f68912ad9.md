# issue-f92f68912ad9: Wait over budget: game-dll-build at game_build

## Human report (verbatim, immutable)

> game-dll-build wait at game_build exceeded the wait budget


## Review (confirmed-long-build-not-stall; build-succeeded-gen874-under-150s-note-budget; flat-60s-budget-noise (8-in-run); reason-malformed; stale-build_id+generation; no-run_id; wake-queued-once; dispatch-late-codex-model_not_found; recurrences-routed; no-fix-claimed)

### 2026-11-29T04:11:21.848Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Independent review (build-wait-reviewer, wake-943aa1b4cb3d).

**Observed**
- wait_id `game-dll-build:2026-11-29T03:35:51.728Z`, stage `game_build`, elapsed 60.454 s vs flat budget 60.0 s, started 03:35:51.728Z.
- The monitored attempt is `game-dll-20261129T033551776319Z-f60e7c` (request `build-request-34dd505943a9`). It SUCCEEDED: generation 874, DLL `build/game/generation-874/game-g874.dll`, started 03:35:51.776Z, completed 03:38:04.253Z. Timings (`.dev/build-timings/game-dll-20261129T033551776319Z-f60e7c.json`): total 132.469 s, worker_total 127.062 s, compile 115.61 s for 10 TUs, link 6.047 s, publish 0.421 s. The wait ended by genuine build completion ~132.5 s after start; it was NOT a hang or stall.
- The build's own build-note budget was 150.0 s (note `7a08384d23e2`, changed `src/npc/npc-navigator.cpp`) and it finished 17.531 s UNDER that budget (`postmortem.budget.class = under`). The flat 60 s wait budget is therefore systematically below this build's expected duration.
- Resource pressure during the build: `jobs=1`, per-TU `queue_wait_max` 80.437 s; peak host CPU 100%, mean 59.27%; minimum available memory 3.7 MB (3,907,584 bytes).
- Dev-loop journal (`logs/2026-11-29/20261129_005539/dev-loop/events.jsonl`): exactly one `dev-loop.wait.over_budget` (DEV_RUNTIME_3010f7f617c34353afecf806d1d44df5, wall 03:37:00.390Z, created=true) and exactly one `dev-loop.wait.reviewer-wake` (DEV_RUNTIME_356a983de3c54cbc970c8cb3dc8bf5c9) for this wait_id. Reviewer wake queued exactly once (`wake-943aa1b4cb3d`).
- Wake delivery (`.dev/agent-wake/events.jsonl`): queued 03:36:53.550Z; claimed by adapter `codex` 03:37:00.310Z; codex exited with `model_not_found` ("The 'gpt-6-luna' model is not supported when using Codex with a ChatGPT account"); `wake.retry` to adapter `opencode` at 04:01:01.386Z; opencode claimed/launched 04:05:07.417Z (~28 min after the wait).

**Acceptance check (per-occurrence)**: wait_id, stage, reason, elapsed, request_ids and evidence are present; one over-budget event and one reviewer-wake were emitted, and the wake was queued exactly once. NOT met on identity/quality: evidence `build_id` is stale (`2026-11-29T00:39:01.809092Z`, the previous build) and `generation=873` while the actual attempt was generation 874; no `run_id` is recorded; and `reason` is an unreadable mid-JSON fragment (`:48203.0,"build_attempt_id":...`). So per-occurrence acceptance is partially met.

**Inference**: true positive for "build took >60 s", but a policy false positive as friction (the 60 s threshold is below the build's own 150 s expected budget). This run journal alone produced 8 such "Wait over budget: game-dll-build at game_build" issues from 8 distinct wait_ids, matching the issue's own "noisy wait policy" risk.

**Contrary evidence**: none indicates a stall; gen 874 published successfully.

**Next discriminating check**: compare `WAIT_ISSUE_SECONDS` (60 s) against measured/per-note expected build duration and decide a per-kind budget and/or one-issue/one-wake dedupe per run instead of per wait_id.

No fix claimed. Recurrences routed via suggestions: budget/policy noise -> `issue-9a4503f6ed68`; reason + stage/identity gap -> `issue-136d4553ff92`; late dispatch -> `issue-84c584957e65`.
