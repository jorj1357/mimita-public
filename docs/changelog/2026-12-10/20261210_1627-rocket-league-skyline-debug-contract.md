// 2026-12-10 11:27 EST
# Rocket League Skyline render and collision-debug contract

# Task

- Task ID: session-ff1793fc6373
- Session ID: session-ff1793fc6373
- Owner: rl-agent-prompt
- Focus: Prepare a cold-agent implementation prompt and record collision-visual intent
- Summary: Added a rule and decision to the Rocket League specification separating the Skyline render shell from authoritative car collision geometry and requiring exact collider/ray debug visuals.
- Status: Specification updated; no code, config, build, or runtime behavior changed in this session.
- Date, time, timezone: 2026-12-10T16:27:00Z
- Branch: codex/creative-studio

# Pre-existing changes

- Existing Rocket League physics and damage issues remain open; no unrelated changes were included.
- File modified: `docs/specs/vehicles/rl-freeplay-1to1.md`

# Decision record

## Change: Define the Skyline visual and true collision debug contract
- Problem and observed evidence: User requested the Skyline as the visible car and a wireframe hitbox plus wheel rays showing actual world contact; issue `issue-76c1a6c2ff82`, context `ctx-2c5425b8af42`.
- Options considered:
  1. Replace the physics collider and wheel locations to fit the Skyline - rejected because it would alter reference physics values and obscure whether implementation matches RocketSim.
  2. Use the Skyline as a render-only shell and expose the existing authoritative box and wheel-query data - chosen because visuals can change independently while the physics truth remains inspectable.
- Why this option: It directly meets the visual request without mixing presentation geometry with solver inputs.
- Falsifiable check: In a pinned live `rl_arena` run, the collider wireframe matches the transformed physics box and ray tips match journaled query/contact endpoints within 0.01 m; misses have no contact marker.
- Rollback: Revert the added rule and decision in the spec; no runtime behavior was changed.

# Specification alignment

- Current specification path: `docs/specs/vehicles/rl-freeplay-1to1.md`
- Exact requirement: `R-RL-COLLISION-VISUAL-01` defines render shell, hitbox wireframe, actual wheel rays, hit/miss endpoint semantics, and treatment of decorative wheels in debug mode.
- Issue discussion: `issue-76c1a6c2ff82`

# Validation and proof

- Specification lint and changelog validation: pending
- Build/runtime proof: not applicable; this session changed documentation only.
- Human visual acceptance: pending implementation.
