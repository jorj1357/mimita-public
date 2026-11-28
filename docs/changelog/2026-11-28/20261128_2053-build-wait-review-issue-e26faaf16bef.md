# Issue-e26faaf16bef Build-Wait Review

# Task

- Task ID: review build/test wait issue-e26faaf16bef (wake-b94146016a57)
- Owner: build-wait-reviewer
- Focus: game-dll-build wait at game_build, elapsed 60.104s, wait_id game-dll-build:2026-11-28T20:40:54.211Z
- Summary: Reviewed the issue, run 20261128_203120 dev-loop journal, pinned attempt timing/resource summary, wait-policy source, and the reviewer-wake events. Appended review id 584 (verdict `confirmed-build-friction`) to issue-e26faaf16bef, appended one evidence suggestion to umbrella issue-136d4553ff92, and asked its owner (build-coordinator) two bounded questions. No source, build, runtime, or fix was performed.
- Status: REVIEW_RECORDED_OPEN
- Date, time, timezone: 2026-11-28T20:56:00Z

# Pre-existing changes

- The shared checkout already contained other agents' uncommitted source and docs edits (multiple active leases). This session edited no source and reverted nothing.
- Files created by this session: this changelog. The append-only review, issue suggestion, context links, and coordination message were written through `agent-coord.py`.

# Requested behavior

Review the over-budget game-DLL wait, inspect the issue and dev-loop journal, complete any missing issue fields, and append the review and evidence. If the wait recurs, add the occurrence instead of creating a duplicate issue. Report a code fix with evidence and claim it separately rather than editing another agent's files.

# Findings

- Wait: issue-e26faaf16bef, wait_id `game-dll-build:2026-11-28T20:40:54.211Z`, stage `game_build`, elapsed 60.104s vs budget 60.0s, source_generation 62, attempt generation 830, revision c893458, request `build-request-3bb1112b24f0`. Run 20261128_203120 events.jsonl L139 `dev-loop.wait.reviewer-wake` queued=true (wake-b94146016a57) and L140 `dev-loop.wait.over_budget` created=true. Exactly one issue and one wake for this wait_id. Issue record already carried wait_id/stage/reason/elapsed/build IDs/evidence, so no field was missing.
- Not a stall, but not a healthy build either: attempt `game-dll-20261128T204054281833Z-f985d2` ran total 621.195s and FAILED at link after 18.427s. compile 593.406s (compiled 205/skipped 442), object_scan 4.351s, queue_wait_mean 250.802s / max 555.059s; slowest server-gamemode.cpp 96.700s, server-npcs.cpp 58.662s, map-editor.cpp 58.160s, ragdoll-mode.cpp 57.441s, server-packets.cpp 55.450s.
- Resource pressure (direct observation, 492 samples): mean_host_cpu_percent 99.73, peak 100.0, minimum_available_memory 1.1 MB. Cache invalidations were driven by other agents' in-flight headers (`src/npc/npc.h`, `src/network/schema/packet-vehicle.h`, `src/network/server-gamemode.h`). These explain much of the 593s compile, but per AGENTS.md the aligned baseline/commit-charge samples are unavailable, so host pressure is labelled observed, not proven singular cause.
- First divergence at link: `ld.lld` undefined symbol `shutdownAnimationFileWatch()` and `WeaponData::shutdownWeaponFileWatch()` referenced by `src/engine/whole-game-entry.cpp:158-159`. Both definitions exist in-tree (`src/entities/player-avatar-animations.cpp:61`, `src/combat/weapon-json-config.cpp:101`), so this is the AGENTS.md cache/snapshot fault pattern, not a missing source. compiled=205 (not the compiled:0 signature), so it was not chased file by file.
- Policy: fixed `WAIT_ISSUE_SECONDS=60` (devscripts/dev-loop.py:114-115) is below normal game-DLL latency (generation-828 cold build total 163.234s). This wait fired at the first check over 60s, about ten minutes before the attempt ended, matching the standing finding on umbrella issue-136d4553ff92 and earlier wait reviews.

# Specification alignment

- Followed AGENTS.md gates 0b/0c/0d/4: read coordination state, appended evidence to the existing umbrella issue instead of creating a duplicate, reported the link fault with its owner, kept build evidence separate from runtime proof, and made no source or build change.
- No file leased by another agent was edited; `devscripts/dev-loop.py` is under another agent's lease and the budget policy is shared, human-approved authority.

# Exact implementation changes

- None. Append-only issue review, issue suggestion, two context links, and a bounded coordination ask.

# Validation

- Build status: no build requested; no compiler, worker, dev-loop, or second loop invoked.
- Evidence read: issue brief/observe, run 20261128_203120 `events.jsonl` (over_budget/reviewer-wake/game-build rows), `.dev/build-timings/game-dll-20261128T204054281833Z-f985d2.json` + `.resource.json`, wait-policy source (dev-loop.py check_wait_budget, build_friction.py), and `build/game/progress.log`.
- Review artifact: review id 584 on issue-e26faaf16bef (state `in_review`).
- Cross-links: evidence suggestion appended to issue-136d4553ff92; user context ctx-7e894b8a28d5 linked primary to issue-136d4553ff92 and related to issue-e26faaf16bef; question thread-ef977143ee39 to build-coordinator.

# Measured evidence

- Wait: elapsed 60.104s, budget 60.0s, timed from 2026-11-28T20:40:54.211Z.
- Attempt: total 621.195s, worker_total 617.15s, compile 593.406s, link 18.427s, success=false, failed_phase=link.
- Queue: mean 250.802s, max 555.059s per TU.
- Resources: mean host CPU 99.73%, peak 100.0%, min free memory 1.1 MB (1,167,360 B), 492 samples.

# Limits

- The link fault is reported, not fixed. Whether the two undefined symbols came from a stale object for `player-avatar-animations.cpp` / `weapon-json-config.cpp` (leased by another agent) or an incomplete snapshot at revision c893458 needs the next successful generation to confirm.
- No runtime or behavior proof is claimed. Budget policy and cache rebase remain with the build owner (issue-136d4553ff92) and human approval.
