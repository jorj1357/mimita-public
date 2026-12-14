# Canonical Rocket League mode parent specification

# Task

- Task ID: work-83ad25b4ab3a
- Owner: rl-physics-gate1
- Summary: Created `docs/specs/gamemodes/rocket-league-mode.md` as the canonical parent specification consolidating RocketGPU, RocketSim, vehicle physics, replay verification, Lua, and TAS requirements.
- Status: Specification written; implementation status recorded honestly.
- Date, time, timezone: 2026-12-14T20:00:00+00:00
- Branch: codex/creative-studio

# Requested behavior

Create the canonical parent specification with stable requirement IDs, per-requirement behavior/implementation/dependencies/acceptance/verification/evidence/status/blockers, existing issue links, no duplicate issues, implementation priority, parallel research/visualization permission, preserved isolated builds/evidence, and upstream attribution concerns.

# Decision record

- Problem and observed evidence: Rocket League requirements were spread across many vehicle, physics/replay, TAS, Lua, and gameplay specs; status and blockers were not visible in one place.
- Options considered:
  1. Copy child rules into the parent - rejected because duplicated rules drift and create conflicting authority.
  2. Replace child specs - rejected because detailed owners remain necessary for implementation and review.
  3. Create a parent requirement index that links child specs/issues and records evidence/status/blockers - chosen.
- Why this option: It preserves one authoritative parent while keeping detailed ownership in the existing child specifications.
- Falsifiable check: Every listed requirement has the required fields, stable ID, status, evidence path, and issue linkage; current RocketGPU evidence and blockers are accurately reflected.
- Rollback: Delete the new parent specification and changelog.

# Exact implementation changes

## `docs/specs/gamemodes/rocket-league-mode.md`

- Added parent purpose, child-spec reuse map, requirement ID scheme, 26 requirement records, priority table, issue linkage notes, and current status summary.
- Linked existing issues and identified candidate requirements that may need dedicated issues during triage without creating duplicate threads.

# Validation

- Manual consistency check against: RocketGPU pinned full-state worker evidence, arena2/OfficialPlanes evidence, 120-segment zero-tolerance reports, existing issue titles, and child spec paths.
- No source/config behavior changed.
- Changelog validation required for this session.

# Remaining blockers

- Official RL collision `.cmf` geometry absent; grounded full-state exactness blocked.
- RocketGPU game backend, rendering/input/freeplay, effects, multiplayer, Lua, instances, TAS, cinematic export, and public-distribution license review remain future work.
- Some uncovered requirements need dedicated issues during implementation triage.

# Human acceptance

- Not performed.
