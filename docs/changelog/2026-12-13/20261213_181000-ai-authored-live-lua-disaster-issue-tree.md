# AI-authored live Lua disaster issue tree

# Task

- Task ID: work-34f9fafaae53
- Session ID: session-e377f24a5f84
- Owner: luau-live-disaster-issue-design
- Focus: Track the complete live Lua disaster outcome through ordered tasks and two gates
- Summary: Created issue-fc2dadbf5bd3 for AI-authored falling-crates disaster during live Survive the Disasters play; added six ordered, unowned tasks, evidence targets, and a plan packet; marked the issue plan_ready.
- Status: PLAN READY; first task open, no implementation or current-run proof claimed
- Date, time, timezone: 2026-12-13T18:10:00Z (UTC)
- Branch: codex/creative-studio
- Base commit: 93b972e721c248efcc3f9b45388acd380947eb82
- Final commit: 93b972e721c248efcc3f9b45388acd380947eb82

# Decision record (no source/config change)

## Change: Track AI-authored live disaster as an end-to-end parent outcome

- Problem and observed evidence: Existing umbrella issue `issue-495b31431059` tracks broad Lua-first architecture but has no feature-specific task progression for the requested prompt-to-live-disaster outcome. Existing `issue-72fedaa9334b` tracks the Wasp Swarm Lua slice. Its discussion reports run `20261213_165739`, generation 1206, with part spawn/removal, damage, and sound events, plus 4,980 per-tick impulse events. The coordinator record for that issue reports zero formal runs and Gate 1 pending. This distinguishes reported runtime observations from formal proof.
- Options considered:
  1. Add more acceptance text to the broad Lua architecture issue only - rejected because it would not expose this vertical slice's current work, dependencies, and remaining items.
  2. Create a duplicate issue for the existing Wasp implementation - rejected because `issue-72fedaa9334b` already tracks that implementation.
  3. Create a focused end-to-end parent with ordered tasks for research, live file lifecycle, AI authoring, falling-crates behavior, Gate 1, and Gate 2, while linking the existing architecture and Wasp issues - chosen.
- Why this option: It makes the requested user outcome status-bearing, preserves existing implementation ownership, and stops an informal run note or build from being mistaken for end-to-end completion.
- Falsifiable check: The issue shows six ordered tasks with explicit pass criteria and separate Gate 1/Gate 2 states; closing requires a pinned run proving a new AI-written Luau file activates and causes the first intended effect within 1,000 ms of save without a C++ build for that script-only change.
- Rollback: Close the new issue through coordinator tooling and remove only its handoff/changelog artifacts; no code or config behavior changed.

# Exact changes

- Created `issue-fc2dadbf5bd3`, “AI-authored live Lua disaster from in-game request,” with full reproduction, expected behavior, risks, evidence, dependencies, and an explicit two-gate acceptance contract.
- Added six linked tasks in dependency order: capability inventory; live file lifecycle; AI authoring; falling-crates slice; integrated Gate 1; human Gate 2. Tasks remain unowned and open.
- Added `docs/handoffs/2026-12-13-ai-authored-live-lua-disaster-plan.md` and moved the issue to `plan_ready`.
- No code build or runtime trial was performed. Existing Wasp runtime numbers are reported evidence copied from its issue discussion, not independently verified in this session.

# Validation

- Coordinator brief confirmed issue state `plan_ready`, six linked tasks, all open/unowned, zero formal runs, Gate 1 pending, and Gate 2 awaiting Gate 1.
- Changelog validation: pending.
