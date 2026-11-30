# Build-wait review: game-dll-build wait at game_build (issue-97a8e7f3491a)

- Timestamp: `2026-11-29T23:30:00Z`
- Agent: `build-wait-reviewer`
- Wake: `wake-e13de514a623` (queued 23:12:37Z; codex launched 23:12:38Z then exited; retried and opencode launched 23:19:40Z, this activation)
- Issue: `issue-97a8e7f3491a`
- Result: reviewed the over-budget wait, appended one evidence-backed review (verdict `valid-not-a-stall`), and recorded one occurrence on each existing tracking issue. No source edit, no build, no test run, no process stopped.

The wait `game-dll-build:2026-11-29T23:11:36.684Z` (60.076s vs flat 60s) matched attempt `game-dll-20261129T231136699262Z-f8fbec`, and SUCCEEDED in 75.683s (generation 911, revision 9b5b4980..., request `2026-11-29T23:11:36.415Z-f27441ab:mode3:game`). At the 60s crossing it was compiling 4 changed TUs (compile 46.478s; npc.cpp 45.404, engine-tick-ui-overlays.cpp 39.274, npc-navigator.cpp 33.883, vehicle-test-driver.cpp 27.424), link 14.27s, publish 0.522s. Author build note expected 120s and postmortem class was `under` (-44.317s), so the flat 60s total-stage budget is stricter than the author estimate. Resource sidecar: mean host CPU 91.09% / peak 99.52%, minimum free RAM 860.6 MB; no matched pre-build baseline or commit limit, so host-pressure causation is inference only.

Acceptance met: wait_id/stage/elapsed/budget/source_generation/request_ids present, and exactly one reviewer wake was queued (`wake-e13de514a623`; codex->opencode retry reused the same id). Proof gap: the dev-loop `wait.over_budget`/`wait.reviewer-wake` rows are absent because `.dev/state.json` shows `events_path=null` between runs and `record_runtime_event` returns early (`dev-loop.py:2351-2353`); this is the `events_path=None` variant already tracked on `issue-6e2d7b91e7d9`, so the missing journal sample is unknown, not zero.

Recurring defects reproduce and were recorded on their existing tracking issues rather than re-filed: flat 60s budget (`issue-9a4503f6ed68`), stale wait identity with a pre-attempt `build_id`/`generation` (`issue-7d3dcfd7433b`), truncated `reason` (`issue-6e08d89b55e3`), missing journal rows (`issue-6e2d7b91e7d9`), late reviewer dispatch 422.898s with two launches (`issue-84c584957e65`), umbrella recurrence (`issue-e044a931c54b`), and resource `gap_key` samples (`issue-136d4553ff92`). Adjacent later wait is `issue-0da0bdd0ac65` (already reviewed).

This is build/tooling and coordination evidence only; no runtime or gameplay proof is claimed.
