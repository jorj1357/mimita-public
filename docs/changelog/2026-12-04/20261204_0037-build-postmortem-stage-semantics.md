// 2026-12-03 19:37 EST
/* purpose
* preserve failed DLL phase and cache evidence without converting unknowns to zero
* keep compile wall duration distinct from summed translation-unit time
* show recovered partial failures in dashboard history without rewriting summaries
* this file DOES NOT change compiler, cache, scheduling, or build triggers
* this file DOES NOT claim a natural build or rendered UI after these changes
*/

# Task

- Task ID: issue-136d4553ff92
- Session ID: work-aec978e5d6b0
- Owner: Codex
- Focus: Build observability continuation and postmortem semantics
- Summary: Replayed the e250cd failure and found that postmortem zero defaults hid measured compile/cache work. Added null-preserving phase reporting, explicit validation seconds, pending task provenance, and dashboard read-time recovery of historical failed-attempt metrics. No build was started or reconfigured.
- Status: IN_PROGRESS
- Date, time, timezone: 2026-12-04T00:37:21Z, UTC
- Branch: checkpoint/one-checkout-condensation-20261111
- Base commit: 5803d2b7393b25a00df5ad488db1d2aac06cdbcf
- Final commit: 5803d2b7393b25a00df5ad488db1d2aac06cdbcf (uncommitted)

# Changes

- `devscripts/dev_loop/game_build.py`: timeline pending-task derivation now fails closed for inconsistent source/scan/TU counts; compile phase is converted from timeline milliseconds to seconds; only matching attempt IDs contribute.
- `devscripts/dev_loop/build_postmortem.py`: absent worker/phase/resource/queue values remain null; compile wall time never falls back to `compile_sum_ms`; validation duration and pending task provenance are included. Queue rows must match the attempt ID.
- `devscripts/dev_loop/gui.py`: displays build-note fanout estimates as estimates, includes failures even when no generation was published, and rehydrates older failed summaries from their own timeline for recent-generation display without modifying their immutable JSON files.
- `docs/issues/...issue-136d4553ff92.md`: appended evidence that the previous e250cd postmortem showed 0.0s worker/compile/link/publish/scan and 0 compiled/reused despite timeline work; recorded the unanswered ownership signal before taking a scoped postmortem edit lease.

# Evidence

Read-only timeline replay for `game-dll-20261203T232456303034Z-e250cd` returned 53 completed TUs, 570 reused, 43 pending (reconciled), 58.07s scanning, 1011.317s compile wall time, max per-TU queue wait 812.057s, mean queue wait 380.703s, and measured header fanout unavailable (build-note estimate 99). Link, validation, publish, and worker total are null because they did not complete or were not measured. Resource sidecar reports mean CPU 97.84%, peak 100%, and minimum free RAM 237MB; baseline/attribution gaps prevent causal conclusions.

A read-only dashboard-history invocation now returns the reconstructed metrics for e250cd and labels it as a failed attempt using its last published generation. AST parsing and `git diff --check` passed for touched Python files. No test suite or build was run. No natural DLL attempt arrived during a 17-minute blocking event-driven observation; a new passive observer is waiting for the next natural attempt.

# Targets and remaining work

Current measured samples still miss both objectives: clean no-op 5.963s (>1s); successful source-only samples 47.890s and 50.016s (>10s); matching header attempts 779.183s and 162.311s. No observed build type reached under 1s, and no cold/full attempt above 500 compiled TUs was captured. The next natural build must confirm the updated summary and dashboard against a live attempt.

Three disjoint spec proposals remain open with the active lease holder: `proposal-d8d1182e3112`, `proposal-22365f00ab2a`, and `proposal-cd9b70c0980a`; supplemental timing semantics proposal `proposal-4e58ababf90a` adds validation and compile wall-time rules. No leased spec was directly overwritten.
