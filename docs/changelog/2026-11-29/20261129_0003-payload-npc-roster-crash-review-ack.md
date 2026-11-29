# issue-b2e5188f5c90 payload NPC roster crash review and context acknowledge

# Task

- Task ID: wake-1ce3fa3ec880 / work-e6afbe3c9a1c
- Owner: rocket-rl-bounce-settle
- Focus: high-priority context ctx-0bae35d9ef9d, server ACCESS_VIOLATION in adoptNewServerNpcs on payload maps with roster NPCs.
- Summary: Routed/confirmed ownership, performed a read-only review of the working-tree fix, appended one issue suggestion, and acknowledged the high-priority context. No source edit, build, or runtime change was made.
- Status: CONTEXT_ACKNOWLEDGED_REVIEW_RECORDED
- Date, time, timezone: 2026-11-29T00:03Z

# Pre-existing changes

- The shared checkout already contained many other agents' uncommitted source/config/docs edits; this session edited no source and reverted nothing.
- Files created by this session: this changelog. Coordination records: one `issue suggest` on issue-b2e5188f5c90, one context acknowledgement for ctx-0bae35d9ef9d, activity entries.

# Requested behavior

Review the issue linked to ctx-0bae35d9ef9d, repair routing/ownership if needed, then acknowledge the context.

# Findings

- Routing is correct: issue-b2e5188f5c90 is `bug`/`high`, reporter and file-lease holder is payload-pipes-ultra (lease-5b704be4e18b on `src/network/server-npcs.cpp`), and an in-flight game-DLL build (attempt `game-dll-20261128T235740944493Z-43cb66`, generation 852) contains the working-tree fix.
- Root cause confirmed by source inspection: the adoption range-for held a `std::vector<Npc>` iterator over `NpcSystem::all()` (`src/npc/npc.h:424`) across `finalizeServerNpcSpawn` (`src/network/server-npcs.cpp:844`). Vector growth during finalization invalidated the iterator, and the next increment crashed, matching the symbolized `std::vector<Npc>::iterator::operator++` frame at game-g848.dll+0x7dfbd2.
- The working-tree fix (`server-npcs.cpp:793-845`) breaks out to an `adoptedNpc` pointer first and never re-enters `npcSystem.all()` inside the block, eliminating the dangling iterator increment. The reference is not dereferenced after `finalizeServerNpcSpawn` returns, so a reallocation during the call cannot leave a used dangling pointer.
- No duplicate issue created; ownership left with payload-pipes-ultra. Build is not behavior proof: the issue stays unproven until a pinned generation-852 payload journal shows `npc.spawn.resolved` for all roster ids, `npc.movement-metric` after 1 s, and no `process.crash` for >= 60 s.

# Specification alignment

- Followed AGENTS.md gates 0b/0c/4: respected the active edit lease, edited no leased file, kept build evidence separate from runtime proof, and did not close or self-approve the issue.

# Exact implementation changes

- None. Append-only coordination records only.

# Validation

- Build status observed: game-build status=building, attempt `game-dll-20261128T235740944493Z-43cb66`, generation 852 (not requested by this session; no compiler, worker, or second loop invoked).
- Review artifact: one suggestion appended to issue-b2e5188f5c90.

# Regression review

- Regression entry appended: no. No behavior or code change was made.

# Human acceptance

- Not applicable; no behavior changed by this session.

# Agent handoff context

- Owner: payload-pipes-ultra (file lease + issue).
- Next step for owner: pin generation 852 in a mimita-pipes payload run and record the acceptance journal events before marking the issue proven.
- Do not redo: this read-only review of the adoption-loop fix.
