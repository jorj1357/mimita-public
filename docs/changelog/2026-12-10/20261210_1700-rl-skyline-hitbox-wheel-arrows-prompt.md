// 2026-12-10 12:00 EST
# Rocket League Skyline hitbox/wheel-arrow agent prompt

# Task

- Task ID: wake-4b16952abbed
- Session ID: ses_issue-lifecycle-auto_ctx-2c5425b8af42
- Owner: issue-lifecycle-auto
- Focus: Route high-priority user context ctx-2c5425b8af42 and write the cold-agent implementation prompt for the Skyline visual / wireframe hitbox / wheel-ray arrows slice
- Summary: Verified the current state against source (240sx textured box body, existing partial `vehicle_wheels` overlay without arrowheads, non-uniform GLB scaling in `drawPropModel`) and wrote a self-contained handoff prompt scoped to child task `rl-car-hitbox-debug` under rule `R-RL-COLLISION-VISUAL-01`. No code, config, build, or runtime behavior changed.
- Status: Prompt filed on issue-76c1a6c2ff82; implementation not started by this session.
- Date, time, timezone: 2026-12-10T17:00:00Z
- Branch: codex/creative-studio

# Pre-existing changes

- Intake by rl-agent-prompt already added `R-RL-COLLISION-VISUAL-01` and the decision entry to `docs/specs/vehicles/rl-freeplay-1to1.md`, plus changelog `20261210_1627-rocket-league-skyline-debug-contract.md`; not modified here beyond referencing them.
- A broader RL prompt already exists on the issue (context ctx-95fab8d211df, covering damage/blood and physics investigations); this prompt is the narrower visual-truth slice and explicitly stays out of that scope.

# Decision record

## Change: File a focused Skyline/wireframe/wheel-arrow prompt instead of a second broad RL prompt
- Problem and observed evidence: User context ctx-2c5425b8af42 asked for a prompt for another agent to investigate and fix, specifically: Skyline as car visual, wireframe hitbox, wheel rays like wires with arrow tips at the real world collision point, no fake visuals. Source inspection showed the car is still a `generated:vehicle-box` with the 240sx texture (`vehicle-system.cpp` spawn/mirror, `octane_rl.json` bodyTexture), the existing `vehicle_wheels` overlay draws plain lines/crosses with no arrowheads and full-opacity decorative wheels (`vehicle-render.cpp`), and `drawPropModel` would squash a GLB non-uniformly to the hitbox.
- Options considered:
  1. Implement the Skyline/overlay changes directly in this wake session - rejected: the wake/lifecycle role is routing and prompt authoring, the shared tree has concurrent RL work and leases, and the user explicitly asked for a prompt for another agent.
  2. Only acknowledge the context in chat - rejected: a chat-only prompt is not durable; AGENTS.md requires decisions and follow-up work to live in the issue/spec record.
  3. Write a focused, source-verified prompt file and link it from the existing issue - chosen: the next agent gets exact files, gaps, tolerances (0.01 m), and build/proof protocol without duplicating the broader prompt or the existing overlay work.
- Why this option: It satisfies the verbatim request, preserves the already-written `R-RL-COLLISION-VISUAL-01` contract, and keeps physics tuning out of a presentation slice.
- Falsifiable check: A cold agent starting only from the prompt file can locate every named file/symbol, reproduce the three named gaps (box body, no arrowheads, decorative wheels in debug view), and produce a pinned rl_arena run whose hit arrow tips match `vehicle.wheel.contact` within 0.01 m with no markers on misses.
- Rollback: Delete the prompt file and its issue suggestion; no runtime behavior was changed by this session.

# Specification alignment

- Current specification path: `docs/specs/vehicles/rl-freeplay-1to1.md`
- Exact requirement: `R-RL-COLLISION-VISUAL-01` (Skyline render shell, exact collider wireframe, actual wheel-query arrows, hit/miss endpoint semantics, no fake contact visuals).
- Issue discussion: `issue-76c1a6c2ff82`, child task `rl-car-hitbox-debug`, context `ctx-2c5425b8af42`.

# Validation and proof

- Specification lint and changelog validation: run `python devscripts/changelog.py --validate` on this file before completion.
- Build/runtime proof: not applicable; documentation/prompt only, no source or config changed.
- Human visual acceptance: pending the implementing agent's pinned run and capture.
