# Task

- Task ID: issue-b3d7a9a0efb8
- Session ID: session-4ac3d7e278f6
- Owner: melee-npc-lua-planning
- Focus: Plan joined melee, NPC combat, and Luau-authored behavior work
- Summary: Created a focused capability issue and a cold-start planning packet. No source/config edits, builds, or gameplay runs.
- Status: Planning packet prepared; live behavior and human acceptance remain unverified.
- Date, time, timezone: 2026-12-13T16:59:34Z, ISO 8601
- Branch: `codex/creative-studio`
- Base commit: `93b972e721c248efcc3f9b45388acd380947eb82` (pre-existing dirty work was present)
- Final commit: not committed

# Pre-existing changes

- Exact status output: checkout contained many pre-existing edits and untracked artifacts across config, source, docs, and tooling. This session did not alter or clean them.
- Files not created or modified by this session: all pre-existing dirty paths; source and config paths were read only.

# Requested behavior

The user requested a rethink of melee and NPC behavior together, including fun-to-play NPCs capable of melee, rocket launching, and rocket jumps, and a move toward Lua-authored NPC and whole-game behavior to reduce repeated C++ behavior edits.

# Specification alignment

- Current specification paths: `docs/specs/weapons/melee/melee-weapons.md`, `docs/specs/npc-behavior/npc-behavior.md`, `docs/specs/mods/luau-scripting.md`, `docs/specs/dev-loop/planning-ultra-mode.md`.
- Exact requirements: inventory existing owners and evidence, resolve the C++ NPC-policy versus Luau behavior-policy conflict before implementation, create a measurable staged plan, preserve native authority for validated mechanics, and keep fun subject to human play acceptance.
- Conflicts or decisions: NPC behavior spec currently assigns decisions to the hot C++ module; Luau decision log assigns game behavior to Luau. Recorded for resolution in the issue/packet; specs were not silently rewritten.

# Exact implementation changes

## File: `docs/issues/capability/20261213-redesign-melee-and-lua-authored-npc-combat-behav-issue-b3d7a9a0efb8.md`

- Created complete issue `issue-b3d7a9a0efb8` with the user's verbatim request, scope, acceptance, risk, evidence expectations, and dependency on parent issue `issue-495b31431059`.
- Appended a planning proposal that identifies the policy ownership conflict, phased sequence, observable proof contract, unknowns, and next discriminating check.

## File: `docs/handoffs/2026-12-13-melee-npc-luau-plan.md`

- Added the review-ready planning packet with observed spec/code owners, inferred goals, unknowns, hypotheses, phased plan, proof event matrix, rollback, and next check.
- Explicitly records that no matching live MiMITA process was present and no gameplay behavior was proved in this activation.

# Decision record (required for every source or config change)

Not applicable: no source or configuration files changed.

# Validation

- Focused skill paths and results: `docs/skills/spec-behavior-review-v1.md` reviewed; current documents conflict on NPC behavior policy ownership and need an explicit decision before implementation.
- Tests and exact commands: `python devscripts/evidence-watch.py list --json` returned an empty process list. Targeted `rg` searches inspected current melee/NPC/Luau owners. No implementation tests were run.
- Build status: no build requested or run.
- Runtime or hot-reload evidence: none; no matching live process was present.
- Issue plan-ready and changelog validator: to be run after packet save.

# Human acceptance

- Gameplay review: not performed.
- Still unverified: feel/fun, NPC challenge/fairness, whether the currently exposed Luau APIs can request all necessary NPC actions, and event completeness for the proposed experiment.

# Agent handoff context

- Owner: unassigned
- Focus: execute the packet's smallest next check; do not begin source changes until the Luau/NPC spec boundary and first melee reference are settled.
- Files to check: packet-listed specs and source owners, current issue brief, current visible duel/TDM run journal.
- What another agent should not redo: issue intake and initial read-only ownership search from this activation.
- Next exact step: trace `config/luau/capabilities.json` entries to consumers, then inspect one current visible melee/NPC journal or start an isolated run against an already published artifact via the root dev-loop.

# How to reverse

Planning artifacts are append-only and should remain as history; supersede by adding dated evidence or a revised plan. No code rollback is needed.
