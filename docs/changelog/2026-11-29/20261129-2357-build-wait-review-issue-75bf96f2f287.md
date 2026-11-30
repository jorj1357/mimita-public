# Build-wait review: game-dll-build wait at game_build (issue-75bf96f2f287)

- Timestamp: `2026-11-29T23:57:00Z`
- Agent: `build-wait-reviewer`
- Wake: `wake-79f3052c4f01` (queued 23:29:43.250Z; codex launched 23:29:44.240Z then exited; retried and opencode launched 23:46:13.832Z, this activation)
- Issue: `issue-75bf96f2f287`
- Result: reviewed the over-budget wait, appended one evidence-backed review (verdict `confirmed true-positive wait; acceptance met; recurring record defects already owned`), and recorded one occurrence on each existing tracking issue. No source edit, no build, no test run, no process stopped.

The wait `game-dll-build:2026-11-29T23:28:41.934Z` (60.97s vs flat 60s) matched attempt `game-dll-20261129T232841958907Z-6a9875`, which SUCCEEDED in 87.475s (generation 913, revision `eb4ca14b...`, request `build-request-9d23599ccb36`). It compiled 6 TUs after a `src/vehicles/vehicle-test-driver.h` header change (fanout 4): compile 61.456s, object_scan 7.329s, link 5.995s, publish 0.576s, per-TU queue_wait_max 0.013s, 652 skipped, jobs 7. Slowest TUs: `vehicle-system.cpp` 56.027s, `vehicle-networking.cpp` 51.895s, `server-packet-chat.cpp` 51.891s, `vehicle-commands.cpp` 45.106s, `vehicle-test-driver.cpp` 32.404s. The author note (rocketsim-parity) declared expected_seconds=420 and the postmortem class was `under` (-332.5s), so the flat 60s total-stage budget is stricter than the author estimate. Resource sidecar: mean host CPU 79.37% / peak 98.75%, minimum free RAM 1157.7 MB; no matched pre-build baseline or commit limit, so host-pressure causation is inference only. The 60s crossing fell inside the compile phase and the build succeeded ~27s later (completed 23:30:09.447Z).

Acceptance met: wait_id/stage/elapsed/budget/source_generation/request_ids present; exactly one issue for the wait_id; exactly one reviewer wake queued (`wake-79f3052c4f01`, codex->opencode retry reused the same id). Proof gap: no retained dev-loop `wait.over_budget`/`wait.reviewer-wake` rows were found for the 23:28-23:30 window under `logs/2026-11-29`; `.dev/state.json` shows `events_path=None`, consistent with `record_runtime_event` returning early (`dev-loop.py:2351-2353`), so the missing journal sample is unknown, not zero.

Recurring defects reproduce and were recorded on their existing tracking issues rather than re-filed: flat 60s budget (`issue-9a4503f6ed68`), stale wait identity with a pre-attempt `build_id`/`generation` (912 vs in-flight 913) (`issue-7d3dcfd7433b`), truncated `reason` (`issue-6e08d89b55e3`), missing journal rows (`issue-6e2d7b91e7d9`), late reviewer dispatch ~990s with two launches (`issue-84c584957e65`), and resource `gap_key` `build-resource-sampling:game-dll-20261129T232841958907Z-6a9875` (`issue-136d4553ff92`). Adjacent later wait is `issue-2db719a38dd2` (wait_id `...23:45:57.526Z`), a separate occurrence by design, not a duplicate.

This is build/tooling and coordination evidence only; no runtime or gameplay proof is claimed.
