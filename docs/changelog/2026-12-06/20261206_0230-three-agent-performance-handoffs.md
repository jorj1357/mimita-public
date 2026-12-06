# Three-agent performance program handoffs + locked controller decisions

- Task ID: performance-work-distribution
- Session ID: ses_db756b5edffehM7DV0JCT4kS27
- Owner: performance-work-distribution
- Focus: docs/handoffs, docs/specs/actor-presets/actor-presets.md
- Summary: Wrote a master handoff and three lane handoffs so three agents can implement the full performance program, and recorded the four user decisions in the actor-presets spec.
- Status: documentation only; no code/build/run claimed.
- Date, time, timezone: 2026-12-06T02:30:00Z, ISO 8601

# Pre-existing changes

- The shared tree already had unrelated uncommitted changes by other agents (vehicles, player-animation, NPC nav spec lease). Preserved.
- `docs/specs/npc-behavior/npc-behavior.md` is leased by `spec-governance-npc-nav`; it was not edited. Agent 2 appends the controller decision there when it owns the file.

# Requested behavior

- User: "mkae handoff docs fo 3 agents to implement full perfromance", with decisions: (1) group objective (cart), (2) full participant, (3) third-person player, (4) generalize for normal play.

# Decision record (required for every source or config change)

## Change: controller is a selectable input source

- Problem and observed evidence (run/issue link): `actor-presets.md` said an NPC behavior profile does not make a human use NPC decision logic, but the user wants the client driven by the same NPC brain to follow the group and produce a representative scene. The automated camera drew only 5 of 24 NPCs (run `20261206_020021`).
- Options considered:
  1. Keep the old rule and build a separate third AI - rejected: duplicates the decision owner and would drift from NPC behavior.
  2. Generalize the controller: any actor may select `NpcBrain` as its controller, producing `ActorIntent` through the shared execution path - chosen.
- Why this option: one decision owner, no duplicate policy, and the client can follow the group with the exact NPC logic.
- Falsifiable check (event or metric that proves it worked): `actor.brain.decide` shows `controller=npc-brain` for the client actor; the representative run shows `client.actors.budget npcs_drawn > 0`; NPC behavior is unchanged with the controller off (A/B).
- Rollback: `git checkout -- docs/specs/actor-presets/actor-presets.md` and the three handoff docs.

# Specification alignment

- `docs/specs/actor-presets/actor-presets.md`: controller is an input source, not a second actor type; decision log records group objective, full participant, third-person player, normal-play scope.
- `docs/specs/dev-loop/agent-context-handoff.md`: handoffs follow the required structure (state, evidence, open items, ownership, build instructions, limits).

# Exact implementation changes

## Files created
- `docs/handoffs/2026-12-06-performance-program-master.md` — decisions, lanes, critical path, shared contracts, evidence identity.
- `docs/handoffs/2026-12-06-agent-1-client-perf.md` — measurement harness + client render + hitches.
- `docs/handoffs/2026-12-06-agent-2-npc-server-perf.md` — NpcBrain extraction + server 60 Hz.
- `docs/handoffs/2026-12-06-agent-3-infra-evidence.md` — logger hot-reload, wake GUI tab, journal >100 MB.

## File changed
- `docs/specs/actor-presets/actor-presets.md` — clarified the controller rule and added a Decision log entry.

# Changed files and reverse steps

| File | Before | After | Why | Reverse |
|---|---|---|---|---|
| `docs/specs/actor-presets/actor-presets.md` | controller rule excluded NPC logic for humans | allows explicit `controller=npc_brain` for any actor + decision log | user wants client on the NPC brain | `git checkout -- docs/specs/actor-presets/actor-presets.md` |
| `docs/handoffs/2026-12-06-performance-program-master.md` | none | master handoff | 3-agent coordination | remove the file |
| `docs/handoffs/2026-12-06-agent-1-client-perf.md` | none | lane handoff | client lane | remove the file |
| `docs/handoffs/2026-12-06-agent-2-npc-server-perf.md` | none | lane handoff | server lane | remove the file |
| `docs/handoffs/2026-12-06-agent-3-infra-evidence.md` | none | lane handoff | infra lane | remove the file |

# Validation

- Documentation only. No build or runtime run.
- Handoffs include task identity, current state, evidence, open items, file ownership, build/run instructions, coordination state, and known limits per `agent-context-handoff.md`.

# Measured evidence

- None new. Phase 0 evidence is in `docs/changelog/2026-12-06/20261206_0101-phase0-evidence-instrumentation.md`.

# Human acceptance

- Still unverified: the three-agent split and the controller decision need the human to launch/observe the lanes.

# Agent handoff context

- Start Agent 2 first: extract `NpcBrain::decide`, publish `src/npc/npc-brain.h`, message Agent 1.
- Then Agent 1: wire `PlayerAiController` to the brain with the cart objective, third-person camera, and produce the representative `mimita-pipes` 24-NPC run.
- Agent 3: start independently on `issue-dbe71fdad85c` and `issue-2e93921ac6dd`.

# How to reverse

- `git checkout -- docs/specs/actor-presets/actor-presets.md`; remove the four handoff files.
