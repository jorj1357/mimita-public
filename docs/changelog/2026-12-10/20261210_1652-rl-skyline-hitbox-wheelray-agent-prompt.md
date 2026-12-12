// 2026-12-10 11:52 EST
# Rocket League Skyline/hitbox/wheel-ray prompt for next agent

# Task

- Task ID: wake-6175355d6e82
- Session ID: ses_rpg-plan-20261210
- Owner: rpg-plan
- Focus: Make a grounded, copy-ready prompt for another agent to investigate and fix the Skyline shell, hitbox wireframe, and wheel-ray arrows (ctx-2c5425b8af42)
- Summary: Created docs/handoffs/2026-12-10-rl-skyline-hitbox-wheelray-agent-prompt.md and appended its gap list to issue-76c1a6c2ff82. No code, config, build, or runtime behaviour changed.
- Status: Prompt delivered; implementation, build, runtime proof, and human acceptance all pending for the next agent.
- Date, time, timezone: 2026-12-10T16:52:00Z
- Branch: current shared checkout (see git status; many unrelated pre-existing changes preserved)

# Pre-existing changes

- Spec rule R-RL-COLLISION-VISUAL-01 and its Decision-log entry already existed in docs/specs/vehicles/rl-freeplay-1to1.md (prior agent, changelog 20261210_1627). Not modified here.
- Numerous unrelated modified/untracked files from other live agents were present and left untouched.

# Decision record

## Change: Grounded handoff prompt instead of a generic prompt or doing the fix here

- Problem and observed evidence: User (ctx-2c5425b8af42, 1 confirmed distinct mention, canonical issue-76c1a6c2ff82) asked for a prompt for another agent to investigate and fix: Skyline as car visual, hitbox wireframe, wheel rays with arrow tip = world collision point, no fake visual. Source read 2026-12-10 found: Skyline GLB present but octane_rl.json:66 still uses 240sx.png; drawDebugChassisBox exists from localTriangles AABB (vehicle-render.cpp:56); wheel overlay (vehicle-render.cpp:304-355) draws full-length lines + world-axis crosses with no arrowheads, per-sample direction/hitPoint are not stored (vehicle-types.h:216-223), and decorative cylinders stay opaque in debug view.
- Options considered:
  1. Generic prompt copied from docs/workflows/rocket-league-evidence-fix-prompt.md - rejected: it does not cover Skyline/hitbox/arrow specifics and would send the next agent to rediscover owners.
  2. Implement the fixes in this wake session - rejected: user explicitly asked for a prompt for another agent; also sizing/GLB alignment and arrow semantics need a pinned live rl_arena proof cycle, not a rushed unproven edit.
  3. Grounded copy-ready prompt naming rule R-RL-COLLISION-VISUAL-01, existing owners, exact gaps, hard-nos, and the 0.01 m screenshot+journal proof - chosen.
- Why this option: The next agent can act immediately without guessing, and the fake-visual failure modes are named at their exact owners.
- Falsifiable check: Next agent produces a pinned rl_arena run (vehicle_wheels on) where every hit arrow tip matches journaled vehicle.wheel.contact hit point within 0.01 m, misses show no contact marker, wireframe matches solver box within 0.01 m, and removing the Skyline shell changes no physics journal values.
- Rollback: Delete the handoff prompt file and revert the appended issue suggestion line; no runtime behaviour was changed.

# Specification alignment

- Current specification path: docs/specs/vehicles/rl-freeplay-1to1.md
- Exact requirement: R-RL-COLLISION-VISUAL-01 (Skyline render-only shell; exact collider wireframe; actual wheel-query arrows; miss/fallback semantics; decorative wheels hidden/ghosted in debug view).
- Issue discussion: issue-76c1a6c2ff82 (task rl-car-hitbox-debug), suggestion appended 2026-12-10.

# Validation and proof

- Changelog validation: python devscripts/changelog.py --validate <this file> (run before completion).
- Build/runtime proof: none — documentation/prompt only, no compiler input touched.
- Human visual acceptance: pending implementation by the next agent.
