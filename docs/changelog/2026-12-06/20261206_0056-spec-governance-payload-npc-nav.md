# Spec governance and payload NPC navigation contract

- Task ID: spec-governance-npc-nav
- Session ID: session-610eb59fcbfd
- Owner: spec-governance-npc-nav
- Focus: spec lint/rule format, payload NPC home target, 3D navigation design
- Summary: Added a normative spec quality loop, rule header/lint contract, generated freshness index contract, and the Decision record rule to `docs/specs/README.md`. Replaced the old payload NPC ring/guard/focus-travel text with a home-target contract: the cart position is the NPC home target with a tiny epsilon, normal physics resolves the crowd, combat is local to the cart level and leash, and off-level NPCs return via the route and movement techniques. Added the route-spine/rendezvous design for 3D navigation. Created three issues and appended measured evidence to the existing vertical-arrival and 60 Hz issues.
- Status: complete; documentation/spec and issue records only. No source, config, build, or runtime change.
- Date, time, timezone: 2026-12-06T00:56:00Z, ISO 8601
- Branch: codex/creative-studio
- Base commit: a8c06f537021f34d0bb5af0a99d67b5b8013906c
- Final commit: uncommitted working tree

# Pre-existing changes

- Exact status output: the checkout already contained many modified source/config/spec files and untracked changelogs/issues from other agents before this session. A full `git status --short` is not reproduced here; the files changed by this session are listed under "Changed files and reverse steps".
- Files not created or modified by this session: all other modified/untracked files in the checkout, including `AGENTS.md`, `devscripts/*`, `src/*`, `config/*`, and other agents' changelog/issue files.

# Requested behavior

- User: "how do we do spec that is lintable like writing natural language that describes it ... i want to do like a wiki but it needs to be auto updated to be accurate with like last time edited per each section so we can see smth that is newer edited is prob higher priority than the older edit"
- User: "i kind of want to try npcs want to make their position = cart pos like 0.0001m difference so it attempts to get there and then physics naturally bounces them all off of it and off of each other etc so like their position should be near the cart but the can still shoot at enemies and move etc to dodge"
- User: "npc should know the cart position, and use various techniques like dash, rocket jump, down dash onto slopes, air strafe, walking, ledge jumping, etc to get there in as little time as possible"
- User: "update existing specs with this stuff then explain how we can do navigate z ... make issues and put this stuff we talking about in spec appropriate specs"

# Decision record (required for every source or config change)

## Change: Spec quality loop, rule headers, and generated freshness index

- Problem and observed evidence: the NPC behavior spec mixes desired behavior with implementation history. Section 15 says squad focus is the shared travel and aim target; section 16.1 says payload uses objective rush; the 2026-11-08 payload note still describes a 1.2 m attacker ring inside a 10 x 9 cart and defenders releasing the hold for a real target. Those active statements contradict the intended payload behavior and cannot be detected by a prose-only review. No spec-lint or generated index exists. Evidence: `docs/specs/npc-behavior/npc-behavior.md` sections 15, 16.1, the 2026-11-08 payload note, section 18; `docs/specs/gamemodes/payload.md` 0.12/0.13; `issue-b40f1851af88`.
- Options considered:
  1. Keep prose-only specs and rely on review - rejected because the contradictions above already survived multiple reviews and a prose linter cannot check event/config coverage.
  2. Put the spec in each `.cpp` file - rejected because the spec would become a description of the current code, cross-cutting behavior has no single owner, and a refactor can lose the contract.
  3. Natural-language prose with a structured rule header in `docs/specs`, plus a deterministic lint and generated index - chosen.
- Why this option: prose keeps intent and edge cases readable; the header gives the lint stable ids, status, numbers, good/bad events, and falsifiers; the generated index exposes status and freshness without making edit time authoritative.
- Falsifiable check: `python devscripts/spec-lint.py --changed` rejects a seeded contradiction and a missing bad event, accepts an explicit `Exception:` with a reason, and `devscripts/spec-index.py` renders the rule status, last touched, and last reviewed.
- Rollback: revert `docs/specs/README.md` and the two edited specs; no runtime state.

## Change: Payload NPCs seek the cart position as home; combat is local

- Problem and observed evidence: run `20261205_235042` (mimita-pipes, payload, 24 NPCs, source revision e424ba) shows 20 of 24 NPCs 15-59 m below the cart. Actor `100036` was 1.1 m horizontally / 17.4 m below; actor `100009` was 7.2 m horizontally / 58.8 m below. Recast returned a complete 380.2 m route for actor `100024` (start z=844.2, destination z=903.0, 56 polygons, 2.4 ms) and 411.7 m for actor `1000`, so the ground is connected. The failure is level-blind target selection: `npc.target-changed` actor `100026` targeted an enemy 290.8 m away (`squad_focus`), and `npc.utility-decision` stayed at `FocusTarget`/`MoveToObjective` while the actor remained at z=844. `targetCartDistance` is X/Y-only and visible targets bypass the distance gate. The old attacker ring is 1.2 m inside the 10 x 9 hull. Evidence: `issue-676d43d88c5a`, `issue-5fb78b510bba`.
- Options considered:
  1. Keep the ring/slot role split and add a tighter Z check - rejected because the attacker ring is inside the solid hull and the slots do not use normal crowd physics.
  2. Redeploy/teleport stranded NPCs to the cart - rejected because the user explicitly wants NPCs to use dash, rocket jump, down-dash, air strafe, ledge jumps, etc. to get there as fast as possible.
  3. Seek the exact cart position with a tiny epsilon; let normal collision resolve the crowd; keep combat local to the cart level/leash; return via the route when off-level - chosen.
- Why this option: it gives the literal "as close as they can be" behavior with no special force or second crowd system, it removes the inside-hull unreachable target, and it stops the wrong-floor brawl that pulled NPCs off the cart.
- Falsifiable check: a pinned mimita-pipes payload run records no `KillTarget`/`FocusTarget` while the NPC or target is outside the cart level band/leash; `payload.cart-trace` shows at least 90% of living NPCs in the band in a 60 s window; no NPC is stationary under the cart for more than 5 s; `payload.npc-home`, `payload.npc-contact`, `payload.npc-engage-denied`, and `payload.npc-return` are present.
- Rollback: revert `docs/specs/npc-behavior/npc-behavior.md` and `docs/specs/gamemodes/payload.md`; no runtime state.

## Change: Level-aware navigation uses a route spine and rendezvous

- Problem and observed evidence: the navigator has 3D arrival and climb/drop steps, but no general level-aware route spine or time-to-intercept planning. In `20261205_235042`, the complete 380.2 m route from the ground to the cart existed, but the NPCs were pulled off it by combat. Section 18 only describes arrival and climb/drop, not route progress or rendezvous. `issue-a2f28921218c`.
- Options considered:
  1. Increase the climb-step search radius and keep the existing direct goal - rejected because a 58 m lift with no nearby intermediate surface still has no legal step, and increasing the radius makes the fixed-tick search more expensive without using the authored route.
  2. Teleport or redeploy off-level NPCs - rejected for the same reason as above; the user wants navigation and technique use.
  3. Use the authored route as the vertical spine, select the nearest same-level entry, advance toward a rendezvous ahead of the moving objective, use the stacked-surface graph for generic maps, and keep replanning bounded - chosen.
- Why this option: the route is the data every payload map already has; it gives a legal up/down path without new geometry, and rendezvous avoids chasing a moving objective's current point. It preserves one navigator and the existing traversal/technique owners.
- Falsifiable check: `payload.npc-return` and `npc.nav.route-progress` show an off-level NPC selecting a route entry, advancing to the cart level, and rejoining; `npc.nav.result` endpoints are on the goal level or a bounded climb/drop chain; no per-tick Recast and no multi-hundred-ms planning stall.
- Rollback: revert the spec sections; no runtime state.

# Specification alignment

- Current specification paths: `docs/specs/README.md`, `docs/specs/npc-behavior/npc-behavior.md`, `docs/specs/gamemodes/payload.md`.
- Exact requirements: the new spec quality loop, rule header/lint contract, and Decision record rule; R-NPC-OBJECTIVE-01 and R-PAYLOAD-NPC-01 through R-PAYLOAD-NPC-05; payload 0.14 numbers/events/acceptance; section 18 design subsection.
- Why the change follows the specification: the desired behavior and the events that prove it now live in one place, and the old contradictory text is explicitly superseded rather than silently left active.
- Conflicts or decisions: `focus` travel vs aim is resolved with an objective-mode exception; the old attacker ring and defender guard split are marked superseded; edit recency is explicitly not authority.

# Exact implementation changes

## File: `docs/specs/README.md`

- Lines/functions/headings: inserted "Spec quality loop", "Rule format and lint contract", "Authority, freshness, and the generated index", "Where specs live", and "Decision record" before "Required sections"; added a Rules line to the template.
- Old content or behavior: required sections and event standard existed, but there was no rule header, lint contract, generated index, or Decision record rule.
- New content or behavior: normative rule header schema, lint checks, status/recency rule, docs-only source pointer, and changelog Decision record requirement.
- Reason: make natural-language specs lintable and keep the wiki/index generated from the repo.
- Why unrelated behavior is preserved: the existing required sections, event standard, worked example, and template remain.

## File: `docs/specs/npc-behavior/npc-behavior.md`

- Lines/functions/headings: new "Objective behavior" section with R-NPC-OBJECTIVE-01 and R-PAYLOAD-NPC-01..05; payload exception in section 15; supersede note in section 16.1; supersede marker on the 2026-11-08 payload note; status/exception note in section 18; new "How to do level-aware navigation" design subsection.
- Old content or behavior: focus was travel and aim; payload role text described an inside-hull ring and defender guard split; section 18 was navigator-only.
- New content or behavior: movement objective outranks focus travel; cart position is home; combat is local to the cart level and leash; all defenders contest; arrival is 3D; return mode uses the route and techniques; route-spine/rendezvous design.
- Reason: state the intended behavior in one place and mark the old contradictions.
- Why unrelated behavior is preserved: combat cadence, weapon rules, movement techniques, damage, collision, and fixed-tick ownership are unchanged.

## File: `docs/specs/gamemodes/payload.md`

- Lines/functions/headings: 0.12 and 0.13 NPC role/ring/guard text marked superseded; new 0.14 "Target contract - NPC home target and local combat" with numbers, events, acceptance, and Decision log.
- Old content or behavior: attackers ring at 1.2 m; defenders may guard the path; a real target releases the hold.
- New content or behavior: cart position is home; no press force or ring slot; local combat by same level/leash/LOS; all defenders contest; off-level return; payload events and acceptance.
- Reason: keep the payload numbers/events with the payload owner and remove the contradictory role text.
- Why unrelated behavior is preserved: the cart push math, net-pusher rule, checkpoints, overtime, healing, and interaction-box push counting are unchanged.

# Changed files and reverse steps

| File | Before | After | Why | Reverse |
|---|---|---|---|---|
| `docs/specs/README.md` | prose standard only | rule header/lint/index/Decision record contract | make specs lintable and freshness visible | `git checkout -- docs/specs/README.md` |
| `docs/specs/npc-behavior/npc-behavior.md` | focus travel, old payload role note | home-target/local-combat/return rules and nav design | state the intended NPC behavior | `git checkout -- docs/specs/npc-behavior/npc-behavior.md` |
| `docs/specs/gamemodes/payload.md` | 0.12/0.13 ring/guard text active | 0.14 home-target contract; old text superseded | payload numbers/events and supersession | `git checkout -- docs/specs/gamemodes/payload.md` |

# Contract / ABI changes

- Contract: documentation-only behavioral contract; proposed config keys are named but not added.
- Version bump: none.
- Compatibility: no runtime change.
- Reverse: revert the docs.

# State / schema changes

- Domain: spec documentation and issue records.
- Old schema: prose sections with implicit authority.
- New schema: rule headers with status/owner/supersedes/numbers/good/bad events/falsifier.
- Migration: existing specs can add headers incrementally; the lint issue tracks enforcement.
- Reverse: revert the docs.

# Deleted paths

- Path: none.
- Before: not applicable.
- Why: no deletion.
- Reverse: not applicable.

# Diagnostics

- Owner/category: NPC_MOVEMENT / PERFORMANCE events already in the run journal.
- Input: `payload.cart-trace`, `npc.nav.result`, `npc.target-changed`, `npc.utility-decision`, `performance.server-tick-window`, `server.world-phase-window`.
- Decision: use the existing run as baseline; no new runtime event was implemented in this session.
- Output: issue evidence and proposed event names in the specs.
- Failure or rejection reason: no source change, so no new event is claimed.
- Rate limiting: proposed new events are 1 Hz per actor or change-edge.

# Validation

- Focused skill paths and results: not applicable; docs/spec only.
- Tests and exact commands: `git diff --check` over the edited docs; `python devscripts/changelog.py --validate <this file>`.
- Build status: no build requested; no source/config change.
- Runtime or hot-reload evidence: none; the baseline run `20261205_235042` is cited read-only.
- Output files: this changelog and the three issue records.

# Measured evidence

- Before values: run `20261205_235042`: 20/24 NPCs 15-59 m below the cart; complete 380.2 m route for actor 100024; 290.8 m target for actor 100026; steady-state total_avg_ms p50 26.131 / p95 50.136; npc_sim 8.82 ms/tick, projectiles 7.47 ms/tick, physical contact 2.82 ms/tick.
- After values: not applicable; no runtime change.
- Timestamps: run journal last event 2026-12-05T23:53:18Z; this session 2026-12-06T00:56Z.
- Tick/frame/network measurements: cited in `issue-067bf728d818`; no new measurement.

# Regression review

- Regression entry appended: no
- Why this is or is not a confirmed regression: this is a spec/process change and a behavior-direction issue, not a confirmed runtime regression.
- Related regression paths: none added.

# Human acceptance

- Visual review: none.
- Gameplay review: none.
- Multiplayer review: none.
- Still unverified: the new payload behavior and navigation design are not implemented or runtime-proven.

# Agent handoff context

- Owner: unowned; issues are claimable.
- Focus: implement the spec lint/index first or the payload home-target behavior first, depending on owner choice.
- Files to check: `docs/specs/README.md`, `docs/specs/npc-behavior/npc-behavior.md`, `docs/specs/gamemodes/payload.md`, `issue-b40f1851af88`, `issue-676d43d88c5a`, `issue-a2f28921218c`.
- What another agent should not redo: do not re-add the 1.2 m attacker ring, defender path-guard split, or focus-as-travel rule; they are superseded.
- Next exact step: implement `devscripts/spec-lint.py` from the README contract, then add the payload `payload.npc-home`/`payload.npc-engage-denied`/`payload.npc-return` events and the 3D engage gate.

# Automatic evidence

- Branch/base/final: codex/creative-studio; a8c06f537021f34d0bb5af0a99d67b5b8013906c; uncommitted.
- Git status: session edits are the three spec files plus the three new issue files and this changelog; the checkout also contains unrelated pre-existing changes.
- Diff stat: docs-only; see `git diff --stat docs/specs/README.md docs/specs/npc-behavior/npc-behavior.md docs/specs/gamemodes/payload.md`.
- Build identity: generation 1053, artifact `build\game\generation-1053\game-g1053.dll` (not built by this session).
- Generation: 1053.
- Artifact: `build\game\generation-1053\game-g1053.dll`.
- Journal path: `logs/2026-12-05/20261205_235042/client-01/events.jsonl`.
- Session ID: session-610eb59fcbfd.

# How to reverse

- Uncommitted source file: `git checkout -- <file>`
- Deleted file: `git restore --source=<base> -- <file>`
- Committed change: `git revert <commit>`
- Generated file: rerun its generator
- ABI/state/schema change: none.
- Reverse only files touched by this session. Preserve pre-existing changes.

# Related feature record

- Feature path: `docs/specs/npc-behavior/npc-behavior.md`, `docs/specs/gamemodes/payload.md`.
