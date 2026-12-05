# NPC and Movement regressions

Domain regression index. Each linked record owns its chronology and evidence.

Entries: 10
---

## Evidence-backed recurring problems and fixes

| Recurring pattern | Evidence-backed response |
|---|---|
| NPC role, spawn, targeting, or map geometry resolves inconsistently. | Trace shared NPC ownership from authored identity through spawn and movement. |
| NPC containment or per-actor work is too expensive. | Measure actor/collision phases and remove redundant work while preserving cached broadphase. |

---

## Entry 1 — NPC Killfeed and FFA Scoring Broken

- Recorded: 2026-09-07T00:00:00Z
- Status: ATTEMPTED FIX (4)
- Summary: docs/specs/networking/networking.md
- Detail: [npc-killfeed-scoring-REG-2026-09-07.md](npc-killfeed-scoring-REG-2026-09-07.md)

## Entry 2 — NPC Damage Loses Team Identity

- Recorded: 2026-10-20T22:29:03Z
- Status: ATTEMPTED FIX (1)
- Summary: docs/specs/gamemodes/juggernaut.md
- Detail: [npc-damage-loses-REG-2026-10-20.md](npc-damage-loses-REG-2026-10-20.md)

## Entry 3 — Juggernaut Fighter Role Preset Regression

- Recorded: 2026-10-30T13:29:27Z
- Status: ATTEMPTED FIX (1)
- Summary: Time: 2026-10-30 (user report; exact time not supplied)
- Detail: [jugger-role-preset-REG-2026-10-30.md](jugger-role-preset-REG-2026-10-30.md)

## Entry 4 — NPC spawn exposed a placeholder avatar before the mode policy

- Recorded: 2026-11-01T19:49:06Z
- Status: IMPLEMENTED IN SOURCE; RUNTIME EVIDENCE PARTIAL
- Summary: docs/specs/npc-behavior/npc-behavior.md
- Detail: [npc-spawn-avatar-REG-2026-11-01.md](npc-spawn-avatar-REG-2026-11-01.md)

## Entry 5 — AI body aimed at enemies while the camera stayed fixed

- Recorded: 2026-11-01T22:55:00Z
- Status: IMPLEMENTED IN SOURCE; RUNTIME EVIDENCE PASS
- Summary: docs/architecture/terminal-commands/terminal-commands.md
- Detail: [ai-camera-stale-REG-2026-11-01.md](ai-camera-stale-REG-2026-11-01.md)

## Entry 6 — TDM NPCs loitered near spawn instead of pushing enemies

- Recorded: 2026-11-01T22:55:00Z
- Status: IMPLEMENTED IN SOURCE; RUNTIME EVIDENCE PARTIAL
- Summary: In TDM, team NPCs appeared to follow each other near spawn rather than advance to find and kill enemies.
- Detail: [tdm-spawn-following-REG-2026-11-01.md](tdm-spawn-following-REG-2026-11-01.md)

## Entry 7 — Counter-Strike NPC targeting and movement regression

- Recorded: unknown
- Status: see detail
- Summary: During a human Counter-Strike playtest on dust2cyberiav4, the team-spawn problem appeared fixed, but some NPCs did not attack the nearby human. Terrorist NPCs escaped spawn farther than Counter-Terrorist NPCs, while other NPCs held a
- Detail: [counterstrike-npc-targeting-REG-2026-10-04.md](counterstrike-npc-targeting-REG-2026-10-04.md)

## Entry 8 — NPC Waves kept the player dead at the death position

- Recorded: unknown
- Status: FIXED IN SOURCE; RUNTIME RECHECK PASSED
- Summary: - Recorded: 2026-10-25T00:14:05Z - Status: FIXED IN SOURCE; RUNTIME RECHECK PASSED
- Detail: [npc-waves-stale-REG-2026-10-25.md](npc-waves-stale-REG-2026-10-25.md)

## Entry 9 — Payload NPC combat priority near the cart

- Recorded: 2026-11-08 (human report; exact time not supplied)
- Status: REPORTED / NOT YET REPRODUCED
- Detail: [payload-combat-priority-REG-2026-11-08.md](payload-combat-priority-REG-2026-11-08.md)

## Entry 10 — Fun Counter-Strike NPC speed, wall-stuck and defuse behavior

- Recorded: 2026-11-22 (human report; exact time not supplied)
- Status: REPORTED / INVESTIGATING; cause and historical baseline unverified
- Summary: Elite FCS NPCs reportedly stopped matching their earlier objective rush behavior; current diagnostic run shows repeated stuck/progress-failure signals and no CT defuse attempt.
- Detail: [fcs-objective-speed-defuse-REG-2026-11-22.md](fcs-objective-speed-defuse-REG-2026-11-22.md)

## Entry 11 — Juggernaut Horde team-role and NPC-aim regression

- Recorded: 2026-11-22T15:27:21Z
- Status: OBSERVED; FIX NOT APPLIED; DLL CAUSE NOT ISOLATED
- Summary: Live Horde `team_pick 2` assigned legacy BLUE with no role; 303
  accepted shots targeted player 1, but none registered an entity hit and
  measured aim error averaged 36.85 degrees.
- Detail: [jugger-horde-team-role-and-npc-aim-REG-2026-11-22.md](jugger-horde-team-role-and-npc-aim-REG-2026-11-22.md)
- Evidence update 2026-11-22: same-run before/after reload now reproduces the
  role regression (`Juggernauts`/role before; `BLUE`/empty role after
  generation 500). In the first post-reload minute, 1,528 shots from at least
  40 distinct NPC IDs targeted player 1; none recorded an entity hit, and
  target-to-shot angular error averaged about 36 degrees. Exact intervals and
  projectile/damage limitations are in the detail record.

## Entry 12 — Recast tiled navmesh tiles were never stitched

- Recorded: 2026-12-04T03:27:50Z
- Status: FIXED; RUNTIME PROOF PASSED ON GENERATION 1019
- Summary: FunCS and payload NPCs received only tile-local Recast routes (median 8.8 m, max 44.6 m for 200-300 m goals) because the 32 m tiles were never stitched; partial DT_PARTIAL_RESULT corridors were accepted as authoritative. Generation 1019 bakes one connected component and answers whole-map routes; run 20261204_033354 recorded a T plant plus an NPC CT defuse on dust2, and run 20261204_033731 pushed the mimita-pipes cart to checkpoint 8 with rocket-jump/drop-step traversal.
- Detail: [recast-tiled-navmesh-not-stitched-REG-2026-12-04.md](recast-tiled-navmesh-not-stitched-REG-2026-12-04.md)
