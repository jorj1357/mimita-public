# issue-b2e5188f5c90 payload NPC roster: adopt fix works, second crash unmasked

# Task

- Task ID: wake-9b9fd31ea927
- Agent: animation-m2m3
- Focus: high-priority context ctx-0bae35d9ef9d — server ACCESS_VIOLATION on payload maps with roster NPCs.
- Summary: Ran the first runtime test of the working-tree `adoptNewServerNpcs` fix on generation 851. Confirmed the original adopt-iterator crash is gone (23/23 roster NPCs adopted) but the server still ACCESS_VIOLATIONs at a second site, `game-g851.dll+0x754eb3` = `MimitaNet::serverTeamBrainTick` `src/network/server-gamemode.cpp:7800`, with a wild `NpcSystem::npcs` end/data pointer. Recorded the evidence and next steps on the issue. No source edit, no build request (a peer build was in flight), no fix claim, no close.
- Status: RUNTIME_EVIDENCE_RECORDED_ISSUE_STILL_OPEN
- Date, time, timezone: 2026-11-29T00:15Z

# Pre-existing changes

- Shared dirty tree from many agents; this session edited no source and reverted nothing.
- `src/network/server-npcs.cpp` held the peer `payload-pipes-ultra` defensive fix (now built into gen 851); it was not edited by this session.

# Requested behavior

Review the high-priority context and its issue, run the real payload+roster behavior, and report the first divergence with evidence. A build is not behavior proof; use a pinned run journal.

# Specification alignment

- AGENTS.md 0b/0c/2/3/4/5/6: coordination begin/sync/ack; isolated test run through the root dev-loop; pinned generation; journal-tier proof; build evidence kept separate; no compiler/second loop invoked.
- `docs/specs/dev-loop/agent-proof-and-verification.md`: acceptance needs a pinned run journal with no `process.crash`.

# Exact implementation changes

None. Evidence and coordination records only.

# Changed files and reverse steps

| File | Before | After | Why | Reverse |
|---|---|---|---|---|
| `docs/issues/bug/20261128-payload-npc-roster-spawn-crashes-in-adoptnewserv-issue-b2e5188f5c90.md` | adopt-crash-only record | + one suggestion with runtime proof and second-crash analysis; evidence updated | required runtime finding | remove only appended text |
| `docs/issues/improvement/20261121-account-for-every-dll-build-stage-and-investigat-issue-136d4553ff92.md` | no resource-gap note | + one suggestion listing 3 new build-resource gap_keys | wake evidence-gap handoff | remove only appended text |
| `.dev/agent-coord/brain.db` | — | context acknowledged, issue assigned/owned by animation-m2m3, messages/suggestions | coordination record | restore backup if withdrawn |
| `docs/changelog/2026-11-29/20261129_0015-payload-npc-second-crash-serverteambrain.md` | absent | new changelog | one changelog per session | delete file |

# Contract / ABI changes

None.

# State / schema changes

- Issue `issue-b2e5188f5c90` stays open (bug/high), owner `animation-m2m3`. Context `ctx-0bae35d9ef9d` acknowledged.

# Diagnostics / evidence

- Isolated run `20261129_000956` (gen 851, g851 sha `d745d916…`, map mimita-pipes, mode payload, client connected): `npc.adoption.breakdown` candidate_count=23, newly_simulated_count=23, npc_system_size=23; snapshot window npcs=23, players=1; **no** crash at the old adopt offset (g848+0x7dfbd2 / g849+0x7dfd52).
- Server still crashed: `process.crash` ACCESS_VIOLATION at `game-g851.dll+0x754eb3`. Crash report `C:\Users\guita\AppData\Local\MiMITA\crashes\crash-2026-11-28_19-10-26-28608.txt`.
- `addr2line` (base 0x180000000) on `build/game/generation-851/game-g851.dll`: `+0x754eb3` → `MimitaNet::serverTeamBrainTick` `src/network/server-gamemode.cpp:7800` (range-for over `npcSystem.all()`).
- Disassembly at fault: loop steps `rax` by Npc stride `0x59a0`, compares to end `rbp`, faults at `cmp BYTE PTR [rax+0x120],0` (`npc.body.dead`). Fault read `0x283519ffe60` → `npcs` end/data pointer is wild (walked off buffer), i.e. NpcSystem vector metadata corruption.
- Independent reproduction: run `20261129_000521` (gen 851, team_deathmatch, atdm, 5 NPCs) crashed at the same `+0x754eb3` with the same stack; crash report `crash-2026-11-28_19-05-56-6028.txt`.
- Previous agent reviews (rocket-rl-bounce-settle, rocket-rl-smooth-collision) had warned the adopt-iterator mechanism was unsupported and a wild-write/UAF hunt might be needed; this run confirms that warning.
- Build-resource gaps: 3 gap_keys appended once to issue-136d4553ff92 (measurement unavailable, not proof of host cause).

# Validation

- `agent-coord.py begin/sync/context ack/issue assign/issue suggest/issue context/activity set`, `dev-loop.py --start-test-run`, `addr2line`, `objdump -d`, `rg`, `git status`/`git diff`. No compiler, build request, module worker, or second dev-loop invoked.

# Findings

1. The `adoptNewServerNpcs` defensive restructure fixed the specific adopt iterator crash: 23/23 roster NPCs adopted with no fault at the old offset.
2. A second, latent crash remains on the same user symptom: `serverTeamBrainTick` iterating `npcSystem.all()` faults because the `npcs` vector's data/end pointer is wild. It was previously masked because gen 848/849 died earlier at adopt.
3. This is memory corruption of `NpcSystem::npcs`, not a single-field bug; the two independent runs at two maps/modes point to system-level corruption during/after rapid roster spawning.

# Regression review

- Regression entry appended: no. No code change; the second crash is a newly exposed pre-existing defect, recorded on the issue rather than as an ordinary-work regression.

# Human acceptance

- None. Runtime acceptance remains with owner `animation-m2m3`; the user's payload+roster crash still reproduces on the fix build.

# Proof

- No pass claim. Partial runtime evidence: adopt-stage fixed; whole-issue acceptance NOT met (server still crashes at a different offset).

# Agent handoff context

- Owner: `animation-m2m3`. Next exact step: pin a build with the adopt fix and instrument/validate `NpcSystem::npcs` data/end before and after each `spawnNpc` during adoption; test a `reserve(current + roster)` before the adopt loop only as a hypothesis, and if corruption persists escalate to a wild-write/negative-index hunt through the adoption body and adjacent NpcSystem members. Do not accept the adopt restructure as proof and do not duplicate this runtime test.
- Do not close issue-b2e5188f5c90 until a pinned payload run reaches active mode, spawns 23 roster NPCs, ticks >= 60 s, with no `process.crash` at any offset.

# How to reverse

- Remove only the appended issue suggestion text from both issue docs; delete this changelog; restore `.dev/agent-coord/brain.db` from backup if withdrawn. No commit to revert.
