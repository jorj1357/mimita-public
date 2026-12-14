# Lua-authored Fun Counter Strike NPC proof design

# Task

- Task ID: `work-11a50fe68b54`
- Session ID: `session-817194805263`
- Owner: `npc-luau-gate-workflow`
- Issue: `issue-b3d7a9a0efb8`
- Branch: `codex/creative-studio`
- Date, time, timezone: `2026-12-14T02:26:41Z` (UTC)

# Task summary

Applied the existing two-gate workflow to the Lua-authored NPC/Fun Counter
Strike goal. Appended a source-grounded event inventory, a proof-grade runtime
assertion matrix, deliberate mutations and controls, affected regressions,
performance evidence, and distinct Gate 1 and human Gate 2 exit criteria to the
existing issue. No source code, scenario, build, or live game behavior was
changed or tested.

# Decision record

- Problem and observed evidence: the issue requested proof that editing an NPC
  brain in Luau changes a Fun Counter Strike NPC live. Current Lua host events
  identify script load/reload and latency; existing C++ events identify goal,
  target, shot, fire-gate, and movement outcomes. The observed records do not
  currently join a particular Luau decision to the native action and gameplay
  result with a shared decision identity.
- Options considered:
  1. Treat `luau.npc.behavior` plus a later NPC movement event as proof — rejected
     because that Lua event only records a behavior preset assignment and the
     later movement record does not prove which policy chose it.
  2. Add a separate assertion runner — rejected because the dev-loop evaluator
     already supports ordered event sequences, field equality, causal links,
     numeric predicates, stable assertion IDs, and experiment scope.
  3. Extend the existing NPC/Luau issue with a causal event contract and gate
     criteria — chosen.
- Why this option: it preserves the current event/evidence owners and makes the
  missing source-to-action proof explicit before implementation begins.
- Falsifiable check: on a pinned live FCS run, editing the selected NPC Luau
  script changes a declared goal/action; the active script hash, policy decision,
  native action validation, and visible outcome join by actor/decision identity;
  a behavior mutation fails the intended assertion, restored behavior passes,
  and malformed script edits retain last-good behavior. Until that run exists,
  the issue remains NOT TESTED.

# Files changed

| Path | Change |
|---|---|
| `docs/issues/capability/20261213-redesign-melee-and-lua-authored-npc-combat-behav-issue-b3d7a9a0efb8.md` | Added the user's Gate 2 workflow request and detailed Gate 1/Gate 2 proof design. |
| `docs/changelog/2026-12-14/20261214_022700-npc-luau-two-gate-proof-design.md` | This session record. |

# Validation and evidence

- Read `docs/workflows/issue-intake-and-triage.md`,
  `docs/specs/dev-loop/quality-gates.md`, the NPC and Luau specs, and the
  existing Fun Counter Strike contract.
- Source inspection confirmed reload events in
  `src/luau/luau-script-host.cpp` around lines 4557-4576; NPC goal and movement
  events in `src/npc/npc.cpp`; target changes in `src/network/server-npcs.cpp`;
  and combat events in `src/npc/npc-combat.cpp`.
- Source inspection confirmed the existing scenario evaluator event-sequence,
  identity, causal-link, numeric, stable-ID, and experiment-scope capabilities
  in `devscripts/dev-loop.py`.
- No build, test, runtime scenario, or human acceptance was performed. Gate 1
  and Gate 2 remain NOT TESTED.

# Remaining work

1. Add and canonically register bounded policy-decision and action-validation
   events carrying a shared decision ID and script revision.
2. Implement the first proof-grade FCS Luau NPC scenario, including live edit,
   malformed-edit rollback, behavior mutation, native legality, and measured
   performance.
3. Migrate NPC policy slices only as each is proven in the pinned runtime.
4. Complete Gate 1, then have the human review that same visible run for
   responsiveness, competence, readability, and fun.
