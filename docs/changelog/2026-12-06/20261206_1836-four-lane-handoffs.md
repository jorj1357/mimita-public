# Task

- Task ID: `issue-676d43d88c5a`, `issue-067bf728d818`, `issue-879697346dab`
- Session ID: `session-c591e334f078`
- Owner: `four-handoffs` (coordination session)
- Focus: `docs/handoffs/**` only; four coordinated continuation lanes for the Payload NPC and performance work
- Summary: Wrote four standalone lane handoffs (A perf gate, B NPC arrival, C server tick + telemetry, D client AI) and added a continuation-lanes section to the existing performance program master so the four lanes sit under its three owners instead of creating a conflicting second program.
- Status: documentation complete; no source, config, build, or runtime change
- Date, time, timezone: 2026-12-06T18:36:27Z, ISO 8601 UTC
- Branch: `codex/creative-studio`
- Base commit: `3f73dd6f2cd66568c8627c0e46a86a2fe88794b1`
- Final commit: working tree (uncommitted)

# Pre-existing changes

- Exact status output (abridged): `M AGENTS.md`, `M brain.db`, `M config/accounts/default.json`, `M config/analytics.json`, `m devscripts/blender-ai`, `M devscripts/dev-launch-modes.json`, `M devscripts/dev-loop.py`, `M devscripts/dev-profiles/vehicle-freeplay.json`, `M devscripts/dev_loop/parallel_test_runs.py`, `M devscripts/scenarios/rocket_*`, plus other agents' uncommitted work.
- Files not created or modified by this session: all of the above, and every source/config file. This session touched only the four new handoff files and the program master's continuation-lanes section.
- The published generation is 1065; the earlier 3-agent program handoffs (`2026-12-06-agent-1-240fps-99-plan.md`, `2026-12-06-agent-2-npc-server-perf.md`, `2026-12-06-agent-3-infra-evidence.md`) remain in force.

# Requested behavior

The user asked for all four handoff documents (three previously drafted plus a client-AI lane) with explicit paths, for agents to work together. The handoffs must keep the existing program's ownership intact, name rule ids per the new AGENTS rule-trace gate, and carry the current measured evidence and build/run protocol.

# Decision record

## Change: four continuation lanes under the existing three-owner program

- Problem and observed evidence: the repo already carries `docs/handoffs/2026-12-06-performance-program-master.md` with three owners (`client-perf`, `npc-server-perf`, `infra-evidence`) and file boundaries. Creating four independent agents with their own file claims would duplicate ownership of `src/npc/**`, `devscripts/**`, and `src/actor/player-ai.*`, which the AGENTS coordination rules forbid. Evidence: the master handoff's owner table and the active leases for those paths.
- Options considered:
  1. Four independent lane owners with full directory ownership - rejected because it conflicts with the master's ownership and would produce duplicate edits and stale builds.
  2. Four continuation lanes with explicit per-file leases under the existing owners - chosen.
- Why this option: keeps one program, one build queue, and one owner per file while still letting the four workstreams run in parallel. Lane B and C split Agent 2's directory by file set; Lane A continues Agent 3's tooling lane; Lane D continues Agent 1's client controller lane.
- Falsifiable check: `agent-coord.py board` shows the lane names under the same owner lanes; no two lanes hold a lease on the same path; each handoff names its owner lane and leased files.
- Rollback: delete the four new handoff files and revert the continuation-lanes section in the master.

# Specification alignment

- Current specification paths: `docs/specs/npc-behavior/npc-brain.md` (`R-NPC-SERVER-60HZ-01`, `R-SERVER-PROJECTILE-01`, `R-NPC-BRAIN-01`, `R-NPC-NAV-01`), `docs/specs/performance/performance.md` (`R-PERF-CLIENT-240-01`), `docs/specs/npc-behavior/npc-behavior.md` (`R-PAYLOAD-NPC-01..05`, `R-NPC-TELEMETRY-01..05`, section 19), `docs/specs/gamemodes/payload.md` 0.14, `docs/specs/actor-presets/actor-presets.md` Decision log 2026-12-06.
- Exact requirements: one decision owner (`NpcBrain`), one sampled source per visible quantity, rule id on every behavior change, visible runtime proof, no cart respawn/teleport.
- Why the change follows the specification: the handoffs reuse the existing rule ids and tell each lane to add a rule first only where none exists; no behavior is changed by this session.
- Conflicts or decisions: none in behavior. The only decision is the lane/ownership structure above.

# Exact implementation changes

## File: `docs/handoffs/2026-12-06-lane-a-perf-gate.md`

- New file. Mission: one command returns PASS/FAIL/INCONCLUSIVE for 60 Hz + 240 FPS on the canonical scene, persists `perf-goal-gate.json` and `perf-attribution.json`, and names the owner phase. Boundary: `devscripts/**` and performance specs only. Rule trace: `R-PERF-CLIENT-240-01`, `R-NPC-SERVER-60HZ-01`.

## File: `docs/handoffs/2026-12-06-lane-b-npc-arrival.md`

- New file. Mission: persistent cart attractor, 3D anchor, route-to-traversal links, fastest legal traversal, intercept + watchdog, and the occupancy proof on `mimita-pipes`. Boundary: the NPC behavior files, `server-gamemode.cpp`, `server-npcs.cpp`, `config/npc-difficulty.json`. Rule trace: `R-PAYLOAD-NPC-01..05`, `R-NPC-OBJECTIVE-01`, `R-NPC-NAV-01`.

## File: `docs/handoffs/2026-12-06-lane-c-server-tick.md`

- New file. Mission: `npc.window`/telemetry budget and measured server tick fixes (navmesh build off-tick, projectile flood, contact, snapshot, loop pacing) with an EXE-pinned 60 Hz proof. Boundary: `server.cpp`, projectile files, `recast-navigation.*`, `npc-nav-graph.*`, telemetry plumbing. Rule trace: `R-NPC-SERVER-60HZ-01`, `R-SERVER-PROJECTILE-01`, `R-NPC-TELEMETRY-01..05`.

## File: `docs/handoffs/2026-12-06-lane-d-client-ai.md`

- New file. Mission: fix the client controller's Payload teammate targeting, aim modes, route planning during fights, and vertical movement (hold-charge jump, dash-jump, double jump, air strafe, rocket jump); make it a real visible test driver. Boundary: `src/actor/player-ai.cpp/.h` only. Rule trace: `R-NPC-BRAIN-01`, `R-PAYLOAD-NPC-01/02`, `R-NPC-OBJECTIVE-01`, `R-PERF-CLIENT-240-01`, actor-presets Decision log.

## File: `docs/handoffs/2026-12-06-performance-program-master.md`

- Added a "Continuation lanes (2026-12-06, four handoffs)" section: lane table, owner mapping, leased files, lane rules, and the reminder that one shared build at a time still applies. Existing three-owner content is unchanged.

# Changed files and reverse steps

| File | Before | After | Why | Reverse |
|---|---|---|---|---|
| `docs/handoffs/2026-12-06-lane-a-perf-gate.md` | absent | gate lane handoff | give Agent A a standalone contract | delete the file |
| `docs/handoffs/2026-12-06-lane-b-npc-arrival.md` | absent | arrival lane handoff | give Agent B a standalone contract | delete the file |
| `docs/handoffs/2026-12-06-lane-c-server-tick.md` | absent | tick/telemetry lane handoff | give Agent C a standalone contract | delete the file |
| `docs/handoffs/2026-12-06-lane-d-client-ai.md` | absent | client AI lane handoff | give Agent D a standalone contract | delete the file |
| `docs/handoffs/2026-12-06-performance-program-master.md` | three-owner table only | added continuation-lanes section | keep four lanes under the existing program | remove the added section |

# Contract / ABI changes

- None. Documentation only.

# State / schema changes

- None.

# Deleted paths

- None.

# Diagnostics

- Owner/category: none added.
- Input: existing handoffs, specs, and source at HEAD `3f73dd6f`.
- Decision: reference existing events and rule ids rather than define new ones.
- Output: four lane handoffs plus the master section.
- Failure or rejection reason: not applicable.
- Rate limiting: not applicable.

# Validation

- Focused skill paths and results: none required; documentation.
- Tests and exact commands: `rg`/`Get-Content` review of the source and specs cited; `python devscripts/perf-goal-gate.py --self-test` was run earlier in the session (read-only) and passed 16 mutations. No new test was added.
- Build status: no build requested; no source changed.
- Runtime or hot-reload evidence: none; no behavior claimed.
- Output files: the four handoffs and the master update.

# Measured evidence

- Before values: not applicable (documentation).
- After values: not applicable.
- Timestamps: 2026-12-06T18:36:27Z.
- Tick/frame/network measurements: none taken here. The handoffs cite existing measurements: gen 1062 payload run `20261206_141602` (~10 % in-volume samples, 20-23 returning, cart stalled at 428.9 m), and the gen 1061 server rate 51.6 Hz mean / p95 23.0 ms. Those journals have since been pruned; the handoffs say to re-measure.

# Regression review

- Regression entry appended: no
- Why this is or is not a confirmed regression: documentation only; no behavior changed.
- Related regression paths: none.

# Human acceptance

- Visual review: not claimed.
- Gameplay review: not claimed.
- Multiplayer review: not claimed.
- Still unverified: every behavior described in the handoffs remains unverified until B/C/D run and A gates it.

# Agent handoff context

- Owner: the four lane owners named in each file (`perf-gate`, `npc-arrival`, `server-tick`, `client-ai`), under `infra-evidence`, `npc-server-perf`, `npc-server-perf`, and `client-perf` respectively.
- Focus: run Lane A first so B/C/D get a verdict; then B and C in parallel; D after B's traversal/nav interfaces are stable, except the D1 teammate fix which can start immediately.
- Files to check: the four handoff files and the master's continuation-lanes section.
- What another agent should not redo: the existing 3-agent program handoffs, the gate's 16 self-tests, the already-shipped fire gate/Return latch/target filter, and the client objective-following work.
- Next exact step: launch Lane A (`perf-gate`) to generalize `devscripts/perf-goal-gate.py` to the payload scene and produce the first report path.

# Automatic evidence

- Branch/base/final: `codex/creative-studio` / `3f73dd6f2cd66568c8627c0e46a86a2fe88794b1` / working tree
- Git status: only the five documentation paths above were added or edited by this session (other dirty files pre-existed).
- Diff stat: 4 new files; 1 section added to the master.
- Build identity: none (no build).
- Generation: 1065 (current published; not rebuilt).
- Artifact: none.
- Journal path: none.
- Session ID: `session-c591e334f078`

# How to reverse

- New files: delete `docs/handoffs/2026-12-06-lane-{a-perf-gate,b-npc-arrival,c-server-tick,d-client-ai}.md`.
- Master: remove the "Continuation lanes (2026-12-06, four handoffs)" section.
- Do not revert other agents' uncommitted changes.

# Related feature record

- Feature paths: `docs/handoffs/2026-12-06-performance-program-master.md`, `docs/specs/npc-behavior/npc-behavior.md`, `docs/specs/npc-behavior/npc-brain.md`, `docs/specs/performance/performance.md`, `docs/specs/gamemodes/payload.md`, `docs/specs/actor-presets/actor-presets.md`
- Issues: `issue-676d43d88c5a`, `issue-5fb78b510bba`, `issue-b18e63894585`, `issue-067bf728d818`, `issue-879697346dab`, `issue-8bfc1ca56222`
