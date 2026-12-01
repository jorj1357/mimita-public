# RocketSim human-first redesign and performance gate

- Recorded: 2026-11-30T16:49:54Z
- Agent: `rocket-league-redesign`
- User context: `ctx-fad7dc9bef01`
- Issues: `issue-e5a086b0a441` (vehicle behavior), `issue-549680e53b26` (frame and tick performance)

## Work completed

- Updated `docs/specs/vehicles/rocketsim-parity.md` with a human-first acceptance order and a concrete play matrix for ground throttle, boost-only travel, steering/seams, wheel and roof landings, wall adhesion, four-wheel fit, dodge, and air roll.
- Recorded the user's clarified wheel-ground landing contract: zero rebound at logged precision; the prior chassis restitution baseline is kept separate. Boost itself may not add yaw, pitch, or roll input. The spec remains in review pending agreement by its named owners.
- Kept scenario events as bounded diagnostics and narrow regressions only after repeated human acceptance. The three-session criterion is an operational draft for review, not runtime evidence.
- Added the general manual-first maturity rule to `docs/workflows/runtime-scenario-validation.md` for new physics, collision, AI, portals, dimensional geometry, and other emergent behavior.
- Recorded the performance target alongside vehicle work: client frames at or below 4.167 ms and 99.99% of authoritative ticks at or below 16.667 ms, measured independently against named workloads. Linked the user report to the existing performance issue.

## Evidence classes

- **Source/documentation:** the specification and runtime-validation workflow were updated; `git diff --check` reported no whitespace errors.
- **Build:** not run; documentation-only changes.
- **Runtime:** no Rocket League run was available in the registry, so no new RL runtime proof is claimed.
- **Human acceptance:** this session records the user's own report and requirements; the live behavior was not observed by the agent and no human acceptance was performed here.

At the check on 2026-11-30, `evidence-watch list` and `dev-loop --status` showed registered run `20261130_072103` using build identity `2026-11-30T06:53:14.724296Z:dfe2f9549de1944683a1678755899943c012012ce69eab3044cd96492a01a1e6`, generation 945, with a failed rebuild (`source tree changed repeatedly while building the manifest`). Its server command line was Counter-Strike, not Rocket League. That session was left untouched and is not evidence for this report.

## Remaining work

The next implementation pass needs an agreed spec, a human-driven live baseline, and a pinned matched workload for the FPS/server-tick reports. First identify the earliest incorrect input/force/contact/rest stage from the manual matrix; do not assume a complete rewrite or add another assist before that trace. The crate edge-settling concern remains with the shared physical-entity issue owner.

Focused review applied: `docs/skills/spec-behavior-review-v1.md`, `docs/skills/spec-writing-v1.md`, `docs/skills/documentation-checker-v1.md`, and `docs/workflows/spec-first.md`. Runtime/human acceptance is explicitly still required before behavior work can be called proven.
