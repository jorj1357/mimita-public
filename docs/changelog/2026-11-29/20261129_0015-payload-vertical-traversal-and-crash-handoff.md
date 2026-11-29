# Payload vertical traversal, metrics, and NPC spawn crash handoff

Date: 2026-11-29 (UTC)
Issues: issue-b2e5188f5c90 (NPC spawn crash), issue-87d8c9c7ffb1 (payload cart),
issue-196c3045b4cb (header fan-out)

## Summary

Created a self-contained continuation handoff:
`docs/handoffs/2026-11-29-payload-vertical-traversal-and-crash-handoff.md`.
It carries the implemented payload metrics, ledge guard, rocket jump and
down-dash chain (compiled in generation 848), the proven player-vs-cart
contact from generation 843, the measured header fan-out reduction
(144 -> 104), and the open payload NPC crash with symbolized frames, ruled-out
hypotheses, quarantined object cache, build attempts, and the exact next
commands.

## State recorded

- Published generation at handoff: 851.
- Clean rebuild running: attempt `game-dll-20261129T001258503932Z-d3aa4f`,
  revision `016b9f8a...`, fresh object cache, after attempt `c5290d` failed on
  a peer compile error in `src/entities/player-animation.cpp` (peer fixed it
  at 00:12:51Z).
- Object cache `build/game/objects/b10e3a31b3ae8637` quarantined to
  `.bak-20261128T235723Z` (preserved) to rule out stale `Npc` translation
  units.
- The first clean worker (PID 18680) wedged and was stopped; the dev-loop
  daemon and live run `235837` were preserved.
- Crash evidence: g848 `adoptNewServerNpcs` server-npcs.cpp:795, then g851
  `serverTeamBrainTick` server-gamemode.cpp:7800, both on a
  `std::vector<Npc>` iterator increment with wild pointers; persists with the
  ultra shared-knowledge flags off.

## Proof status

No new runtime proof was produced this session. The cart proof (proof record
43) remains valid; the metrics/traversal features are compiled but unverified
at runtime because payload NPC spawns crash on 848/849/851. The handoff lists
the acceptance criteria and the bisect order for the next agent.
