# Rocket League wall-ceiling loop planning prompt

- Timestamp: `2026-11-29T17:55:00Z`
- Agent: `rocket-league-planning-prompt`
- User context: `ctx-2c1566c3afad`
- Issue: `issue-41547751ca1c`
- Result: appended the requested loop as a user quote, linked it to the staged Rocket League issue, and posted an initial planning-only prompt in the issue discussion. No source changes, build, or runtime proof were performed.

The planning prompt asks the next agent to inspect live-run ownership and current evidence, read the Vehicle Arena/vehicle/collision contracts, trace boost input through surface/material contact and client/server reconciliation, and propose measured slices plus a bounded repeated-loop acceptance scenario. It explicitly preserves the requested roof-down climb, requires investigating rather than guessing at surface friction/material response, and defers implementation/build actions until the planning pass is recorded.
