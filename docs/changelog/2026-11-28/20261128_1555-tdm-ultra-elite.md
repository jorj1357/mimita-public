# TDM ultra-elite knowledge, retaliation, dash, and headless build control

# Task

- Agent: `tdm-ultra-elite`
- Issue: `issue-bbd7b6567300`
- Requested behavior: TDM NPCs must be stronger than Fun Counter Strike elite,
  retaliate instantly when shot, sense a visible player inside 50 m, share exact
  enemy positions, rush and dash to the target, and kill as fast as the legal
  weapon rules allow. NPC-only gameplay-cheat flags, default off, TDM on.
- Date: 2026-11-28T15:55-05:00 (20:55 UTC)

# Specification alignment

- `docs/specs/npc-behavior/npc-behavior.md` section 16 (new): shared enemy
  knowledge, through-wall positions for target/route only, direct rush, dash to
  target, stuck recovery, pacing penalty, symmetric awareness, fastest-kill
  weapons, ultra aim/cadence.
- `docs/specs/gamemodes/teamdeathmatch.md`: TDM selects `tdm_ultra`; 200 ms
  acquisition, tight aim, fast fire/switch, immediate retaliation, 50 m
  awareness, shared positions, dash while closing.

# Implementation

| File | Change |
|---|---|
| `src/npc/npc-behavior.h` | Adds the TDM knowledge/aggression flags to the profile and resolved tuning structs. |
| `src/npc/npc-behavior.cpp` | Adds the C++ `ultra_elite` tier (elite plus 200 ms reaction, 0.02 aim error, 2200°/s turn, 1.5 cadence, 3-tick shot floor, 0.02/0.04 weapon switch, dash 1.0/3, 1.5 s focus hold, direct-closing commitment values) and parses the new flags. |
| `src/npc/npc.h` | Adds `retaliationTargetId` / `retaliationUntilTick` per NPC. |
| `src/npc/npc.cpp` | Symmetric 50 m awareness with LOS; fastest-kill weapon score (burst damage per second); squad travel dash toward focus/slot when the route is safe; fixed cycle disabled when `fastest_kill_weapon` is on. |
| `src/network/server-npcs.cpp` | Target priority: personal retaliation > 50 m proximity awareness > squad focus > normal selection. Picks up queued retaliation from damage paths. NPC-vs-NPC damage sets retaliation directly. |
| `src/network/server-gamemode.h` | Adds the pending-retaliation handoff map. |
| `src/network/server-damage.cpp` | Player/NPC damage queues the attacker for the victim NPC's personal retaliation. |
| `src/network/server-gamemode.cpp` | Publishes exact living-enemy positions to a team that opts into shared knowledge (target/route only). |
| `config/behavior-profiles.json` | Adds `tdm_ultra` with `skill_tier: ultra_elite` and the TDM flags. |
| `config/gamemodes/tdm.json` | Selects `tdm_ultra`. |
| `devscripts/dev-loop.py` | Build/control/test recovery now passes `open_dashboard=False`; `agent-build` is in the headless list. This stops a build request from opening the Tk dashboard and stealing foreground input. |
| `src/entities/player-avatar-animations.cpp` | Comment-only cache repair to force the stale TU to rebuild (peer-owned animation code preserved). |

# Build and evidence

- Shared attempt `game-dll-20261128T204054281833Z-f985d2` compiled the new code
  successfully (`npc.cpp`, `server-npcs.cpp`, `server-gamemode.cpp`,
  `server-damage.cpp` are in its compiled set).
- That attempt failed at link on a peer-owned stale translation unit:
  `undefined symbol: shutdownAnimationFileWatch`, defined at
  `src/entities/player-avatar-animations.cpp:61` and referenced by
  `src/engine/whole-game-entry.cpp:158`.
- I sent two coordination asks to `npc-cost-and-measurement` (the lease holder)
  and then forced the defining TU to rebuild with a comment-only edit. Owner
  code content is preserved.
- Final build/retry is currently blocked by the shared build resource gate:
  CPU 90-100% and available RAM 0.7-1.5 GB (minimum 1024 MB). The gate was not
  overridden.
- Runtime proof is not yet claimed. A pinned TDM run must still show:
  immediate personal retaliation, proximity awareness, shared focus, dash/min,
  time to first contact/first shot, TTK, and no visible build window.

# Human acceptance

Not performed. No build was published in this session, so no gameplay claim is
made.

# How to reverse

- `git checkout -- <file>` for the source/config files above.
- The animation TU edit is a comment only; revert it with the same command.
- Do not override the build resource gate; retry when the host is below the
  configured limits.

# Related issues

- `issue-bbd7b6567300` (TDM target loss and intensity)
- `issue-136d4553ff92` (build stage accounting and resource/queue friction)
