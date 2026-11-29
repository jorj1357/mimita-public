# Durable Rocket League wall/ceiling collision+materials planning prompt

- Timestamp: `2026-11-29T18:10:00Z`
- Agent: `payload-falls-acceptance`
- User context: `ctx-2c1566c3afad`
- Issue: `issue-41547751ca1c`
- Result: wrote a durable, self-contained initial planning prompt and linked it
  from the issue discussion. No source, config, map, build, or runtime change.

## What changed

- Added
  `docs/handoffs/2026-11-29-rocket-league-wall-ceiling-loop-planning-prompt.md`.
  It preserves the user's exact boost-held loop (wall -> ceiling -> fall -> roof
  rest -> opposite wall roof-down -> ceiling -> wheel landing -> repeat) and
  directs a dedicated agent to do a planning/evidence pass before editing
  physics, collision, materials, or config.
- Appended one issue suggestion to `issue-41547751ca1c` that extends, rather
  than duplicates, the 2026-11-29T17:54 suggestion.

## New information added over the earlier suggestion

- Current baseline to re-verify: generation 884
  (`f4d20c5b03a825646291644112173609aa4cc454616b76cac16c8fba3af6535d`),
  `rl_arena` mode 60. Wall climb and ceiling samples are observed in the
  2026-11-29 boost/smoothness changelog, but the full repeated boost-held loop
  has not been accepted as one sequence.
- Materials audit: map `material` values (`grass`, `wallv2`, `wallv4`) drive
  textures; `rg material` in `src/vehicles`, `src/physics`, and `src/map` finds
  no vehicle contact material lookup. Vehicle contact uses profile
  `bodyFriction`/`bodyWallFriction` and shared restitution. The plan must
  decide whether per-surface contact materials are intended before tuning.
- Code/spec disagreement to record, not silently change:
  `docs/specs/gamemodes/vehicle-arena.md` says ceiling contacts do not adhere,
  while generation 875+ code adds a wall/ceiling tangent assist; the user now
  asks to drive onto and across the ceiling.
- Evidence plan: visible isolated run at >=30 vehicle samples/s, continuous
  boost, and a bounded repeated acceptance window (~5 loops or ~3 minutes)
  representing "indefinitely".

## Evidence

- Source/build/runtime: none; this session only wrote documentation and
  coordination entries.
- Coordination: context `ctx-2c1566c3afad` acknowledged and already linked to
  `issue-41547751ca1c`.
