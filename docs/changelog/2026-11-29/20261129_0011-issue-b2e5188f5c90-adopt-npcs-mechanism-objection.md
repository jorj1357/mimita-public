# Independent review of issue-b2e5188f5c90 (payload NPC roster adopt crash)

- Task ID: wake-177087ca1b37
- Agent: rocket-rl-smooth-collision
- Focus: review high-priority context ctx-0bae35d9ef9d, validate the working-tree `adoptNewServerNpcs` fix and the stated root-cause mechanism, and repair/confirm ownership
- Summary: Confirmed the crash symbol independently, but the stated mechanism (range-for iterator over `npcSystem.all()` invalidated by vector growth during `finalizeServerNpcSpawn`) is not supported by the code. Appended one review suggestion and one owner message to `issue-b2e5188f5c90`. No source edit, build request, test run, close, restart, or fix claim.
- Status: complete (review only)
- Date, time, timezone: 2026-11-29T00:10Z, ISO 8601

# Pre-existing changes

- The shared checkout contains extensive pre-existing modifications from other agents and an active generation-852 batch build (build_attempt `game-dll-20261128T235740944493Z-43cb66`). This session edited no source, reverted nothing, and touched only the issue record through `agent-coord.py` plus this changelog. `src/network/server-npcs.cpp` is leased by `payload-pipes-ultra`; it was not edited.

# Requested behavior

Review the high-priority context and its linked issue; route or repair ownership; do not duplicate an active owner's work.

# Specification alignment

- AGENTS.md 0b/0c/0d, 2, 3, 4: coordination begin/sync/ack; observations separated from inference; a build is not behavior proof; no compiler/build/second dev-loop in a review wake.
- `docs/specs/dev-loop/agent-proof-and-verification.md`: acceptance requires a pinned run journal, not code review.

# Exact implementation changes

None. No source, spec, or config change.

# Changed files and reverse steps

| File | Before | After | Why | Reverse |
|---|---|---|---|---|
| `docs/issues/bug/20261128-payload-npc-roster-spawn-crashes-in-adoptnewserv-issue-b2e5188f5c90.md` | no review from this agent | + one suggestion and one owner message | required review record | remove only the appended text |
| `.dev/agent-coord/brain.db` | no review/message | appended suggestion + msg-7d757aacdfda; context acked | coordination record | restore from backup if withdrawn |
| `docs/changelog/2026-11-29/20261129_0011-issue-b2e5188f5c90-adopt-npcs-mechanism-objection.md` | absent | new changelog | one changelog per repository-touching session | delete file |

# Contract / ABI changes

None.

# State / schema changes

- Context `ctx-0bae35d9ef9d` acknowledged. Issue stays `assigned`, owner `animation-m2m3` unchanged.

# Diagnostics

- addr2line (base 0x180000000): g848+0x7dfbd2 and g849+0x7dfd52 both resolve to `adoptNewServerNpcs` `src/network/server-npcs.cpp:795`. Faults persisted into g849 (crash `20261128_234349`) and g850 (crash `20261128_234849`), both built before the fix; the fix first shipped in g851 and g852 is building now.
- Faulting reads: `0x1af19ceaff0` (g849), `0x2a1174d2d60` (g850) — far above the normal heap range, consistent with a corrupted/dangling pointer rather than a stale valid vector slot.
- `NpcSystem::npcs` grows only in `NpcSystem::spawnNpc` (`src/npc/npc-spawn.cpp:365,381`). No path from `finalizeServerNpcSpawn` (`server-npcs.cpp:941`) reaches it: `serverMeleeResetNpcForSpawn` (`server-melee-actions.cpp:850`) only erases melee maps, `serverResolveActorSpawnProfile` (`server-gamemode.cpp:473`) is read-only, `serverActorNoteSpawn` (`server-gamemode.cpp:361`) only writes the spawn-protection map, and `finalizeActorSpawn`/`assignNpcAvatarForMode` do not reference `npcSystem`/`spawnNpc`.

# Validation

- `agent-coord.py begin/sync/activity set/context ack/issue suggest/send`, `evidence-watch list`, `dev-loop.py --status`, `git diff`/`git status`/`git log`, `rg` call-path trace, `addr2line`.
- No compiler, build request, module worker, second dev-loop, or game runtime was invoked.

# Findings

1. The defensive restructure is sound as latent-hazard cleanup (no iterator held across finalize), but its stated cause is not supported: finalize does not grow the Npc vector. If the vector object/iterator is already corrupt, the new "find adoptedNpc first" loop would fault identically.
2. The crash must be proven resolved by the pinned payload run, not by code review. If g851/g852 still faults at the adopt offset, escalate to a wild-write/use-after-free hunt through the adoption body (weaponRuntimes/loadout writes, non-finite pose writes into Npc memory).

# Confidence

High on the addr2line symbolization, the build-generation sequencing, and the call-path non-growth fact (direct reads). Moderate on the corrupted-pointer inference from the fault addresses. Unknown: actual runtime behavior on g851/g852.

# Proof

No proof claim. Read-only review; source-tier and journal-tier evidence only.

# Regression review

- Regression entry appended: no
- Why: no confirmed code change or fix.

# Human acceptance

- None (not applicable). Runtime acceptance remains with owner `animation-m2m3`.

# Agent handoff context

- Owner: `animation-m2m3` (unchanged); runtime verification planned on g851/g852.
- Next exact step: pinned payload run on g851/g852 with 23 roster NPCs, `npc.movement-metric` after 1 s, no `process.crash` for >=60 s. If it faults at the adopt offset, widen to wild-write/use-after-free tracing.
- What another agent should not redo: do not accept the iterator restructure as proof, and do not duplicate the owner's runtime test.

# Automatic evidence

- Git status: shared dirty tree preserved; this session added one issue review/message, coordination DB changes, and this changelog.
- Build identity: dev-loop reports gen 852 building; unrelated to this review; no build requested.

# How to reverse

- Remove only the appended suggestion/message text from the `issue-b2e5188f5c90` doc; do not rewrite prior text.
- Restore `.dev/agent-coord/brain.db` from backup if withdrawn.
- Delete this changelog. No commit to revert.
