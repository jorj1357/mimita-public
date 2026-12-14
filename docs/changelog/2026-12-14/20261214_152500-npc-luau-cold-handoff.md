# Cold-agent handoff for generalized Luau NPC behavior

# Task

- Task ID: `work-d6a6f32a4ce0`
- Session ID: `session-d3a3063afb33`
- Owner: `npc-luau-cold-handoff`
- Issue: `issue-b3d7a9a0efb8`
- Date, time, timezone: `2026-12-14T15:25:00Z` (UTC)

# Task summary

Prepared a cold-start packet for the user's goal of live-editable, generalized
Luau NPC behavior, with Fun Counter Strike as the first visible policy slice.
Mapped existing FCS, Payload, navigation, cart-collision, NPC tuning, Lua
architecture and replay owners. The packet distinguishes Luau decisions from
native physical/action authority, includes objective-aware aggressive FCS
priorities, and recommends a short tick-accurate player-movement capture as a
reference curriculum. No source code, runtime behavior, build or replay capture
was changed or tested.

# Decision record

- Problem and observed evidence: the user needs an issue that a cold agent can
  pick up to move NPC policy into live-editable Luau across modes and actor
  types. Current specs set Luau as the target owner, but later legacy text still
  assigns movement technique decisions to C++; C++ policy providers remain in
  the source. Existing FCS, Payload NPC, route and cart collision issues already
  own separate symptoms.
- Options considered:
  1. Put FCS rush, Payload cart solidity, Payload navigation, general Lua
     migration and replay recording into one implementation task — rejected
     because these cross independent behavior, physics, navigation and replay
     owners and would hide which result passed.
  2. Start implementing a full NPC rewrite immediately — rejected because the
     remaining C++ policy owners, available Lua capabilities and causal runtime
     events have not all been inventoried, and the spec still has contradictory
     legacy sections.
  3. Prepare a cold-agent handoff under the existing NPC/Luau parent issue,
     retain existing mode-specific issues, and make the first agent's deliverable
     a read-only owner/capability/proof map — chosen.
- Why this option: it gives the next agent a concrete first step while
  preserving current issue ownership and preventing an unreviewed parallel NPC
  policy path.
- Falsifiable check: a cold agent can use issue `issue-b3d7a9a0efb8` and the
  linked handoff alone to identify the first read-only inventory, the spec
  contradiction, existing owner issues, first FCS live-edit slice, required
  causal evidence, and human Gate 2 without duplicating issues or starting an
  unproven full rewrite.

# Files changed

| Path | Change |
|---|---|
| `docs/handoffs/2026-12-14-luau-npc-cold-agent-handoff.md` | Added the cold-start work order, owner map, live Luau target, mode behavior direction, replay reference plan, and gate sequence. |
| `docs/issues/capability/20261213-redesign-melee-and-lua-authored-npc-combat-behav-issue-b3d7a9a0efb8.md` | Preserved the latest user request, expanded the parent acceptance/evidence, and linked the handoff as the plan packet. |
| `docs/changelog/2026-12-14/20261214_152500-npc-luau-cold-handoff.md` | This session record. |

# Evidence and validation

- Read-only source/spec search found current Luau target ownership and legacy
  C++ technique-selection text in `docs/specs/npc-behavior/npc-behavior.md`.
- `docs/specs/npc-behavior/npc-tuning-inventory.md` lists bhop, air strafe,
  slope launch, down-dash and rocket-jump decision values as migration work.
- Existing owner records are linked in the handoff: FCS NPC behavior
  `issue-be1adb51b6ac`; Payload NPC/cart behavior `issue-676d43d88c5a`; Payload
  3D navigation `issue-a2f28921218c`; Payload cart collision
  `issue-87d8c9c7ffb1`.
- `docs/specs/replay/replay.md` targets per-tick input/state capture but labels
  implementation partial. The actual replay contents were not exercised.
- No game build, tests, live run or replay capture was performed. NPC migration
  proof and human Gate 2 remain NOT TESTED.
- Changelog validation is required before completion.

# Remaining work

1. Cold read-only agent maps all active C++ decisions to Luau capabilities,
   native consumers and current events, and resolves the stale spec sections.
2. Confirm a short replay contains the per-tick input/state fields needed for
   movement references; then capture labelled maneuvers.
3. Implement and prove the first FCS live-edit decision-to-action slice with
   hash/decision identity, rollback, behavior mutation and existing regressions.
4. Migrate further NPC policy slices, while keeping Payload cart collision and
   route fixes in their existing owner issues.
5. Complete Gate 1, then have the human accept/reject the same visible run at
   Gate 2.
