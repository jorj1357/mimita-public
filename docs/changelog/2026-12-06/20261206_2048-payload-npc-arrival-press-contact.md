# Payload NPC arrival slice 1: home press and contact evidence

Date: 2026-12-06 UTC
Owner: `npc-arrival` (Lane B, under `npc-server-perf`)
Issue: `issue-676d43d88c5a`
Rules: `R-PAYLOAD-NPC-01`, `R-NPC-OBJECTIVE-01`, `R-PAYLOAD-NPC-05`
Run: `20261206_202843`
DLL generation: `1078` (SHA-256 `179098a6f8a039cd5943f39f603577072bfcff7d20936e9c5b26222c19238ba1`)
EXE build: `2026-12-06T19:03:00.569282Z:932e6f5d13b5e7eb074e3fa18d83c02a8a72de1b80bf014ce6ef738165faed2f`

## Problem and observed evidence

Gen-1065 run `20261206_170635` (`mimita-pipes`, payload, 24 NPC actors) showed
that arrival was not blocked by combat. Of 5,361 in-volume `payload.cart-trace`
samples, 2,204 (41.1 %) were stationary (<0.2 m/s) with no cart support; only 29
of the stationary samples had a target. The navigator and brain could both
return zero movement at the cart centre, so the actor stopped beside the cart
instead of pressing into it. The run also had 1,564 `payload.npc-return` starts,
3,511 `npc.stuck-episode`, 2,085 `npc.nav-plan-failed`, and 6,734
`npc.nav.partial-route`.

## Files changed

| File | Change |
|---|---|
| `src/npc/npc.cpp` | Enforce the payload home direction at the final shared movement commit. |
| `src/network/server-gamemode.cpp` | Emit bounded `payload.npc-contact`; repair `payload.cart-summary` `in_box`. |
| `src/network/server-npcs.cpp` | DLL-only telemetry accessor fallback for the game-DLL link. |
| `src/npc/npc-navigator.cpp` | Bounded `npc.nav-gap` / `legal_rise_m` diagnostics; heuristic climb clamp attempted and reverted. |

## Changes

- `src/npc/npc.cpp`: at the final shared movement commit, when the payload
  objective is known, keep the lateral dodge but replace a zero or outward
  radial component with the home/nav direction. This is shared input, not a
  physics force, teleport, or special crowd system. `R-PAYLOAD-NPC-01` /
  `R-NPC-OBJECTIVE-01`.
- `src/network/server-gamemode.cpp`: emit bounded `payload.npc-contact`
  start/end episodes from the existing 1 Hz cart sample when an NPC's support
  entity changes near the cart. Also repaired the new `payload.cart-summary`
  `in_box` field to use `attackers > 0 || defenders > 0` (the previous
  `PayloadRuntime::checkpointReached` field does not exist).
- `src/network/server-npcs.cpp`: DLL-only fallback for
  `MimitaTelemetry::npcTelemetryConfig()` and `journalEventTypeStats()`. The
  real definitions live in the EXE-owned `structured-log.cpp` and were not
  available to the game-DLL link. `npc.window` still emits; `top_types` is empty
  in the DLL until the EXE exports the accessors (`issue-879697346dab`).

## Build and runtime evidence

Build evidence:

- Generation 1078 published from the shared build lane after the link repair.
  Attempts 191004, 193056, and 195045 timed out or failed under host pressure;
  the measured causes are in `.dev/build-timings/` and appended to the issue.
- `packet_registry_codegen.py` regenerated and `--check` exits 0.
- Build note `39b53f07315b` was consumed by a failed attempt; the published
  generation carries the code but not its note. This is a traceability gap
  recorded in `issue-676d43d88c5a`.
- Generation 1088 (attempt `game-dll-20261206T214346239726Z-0f9269`) published
  the reverted slice-2 navigator and the bounded `npc.nav-gap` event in 31.99 s
  (compile 16.10 s, link 4.99 s); note `76b5251d79de` attached. The postmortem
  `why` field is empty even though the consumed note has the why; reporting gap
  only. The current tree is buildable.

Runtime evidence (`20261206_202843`, `mimita-pipes`, payload, 23 NPCs + 1 AI
client, 620 s):

- In-volume samples: 1,731 / 9,823 = 17.62 % (gen-1065 baseline 9.3 %).
- In-volume stationary: 133 / 1,731 = 7.68 % (baseline 41.1 %).
- `payload.npc-contact`: 21 cart start/end episodes.
- 45 `npc.shot`; 356 `payload.npc-engage-denied` with reason `off_level`.
- 91 `npc.corner-stuck`, 59 `npc.reversal`, 55 `npc.path-progress`.
- End state: 4/23 NPCs in volume (dz -1.4..-0.8, cart distance 5-6 m); 19/23
  returning at dz -61.5..+41.4, spread along route distances 22-716 m while the
  cart was at route 464/787 (59 %, blocked, 2 attackers + 2 defenders in box).

Persisted report: `docs/measurements/20261206_202843-npc-arrival-slice1.json`.

Human visual acceptance was not claimed. The 90 % in-volume target is not met.

# Decision record

### Problem

The measured failure was a silent stop at the cart, not combat or target
selection: 41 % of in-volume samples were stationary with no cart contact and
almost no target. The shared movement intent could be zero even when the payload
objective was known.

### Options considered

1. Rely on the navigator to path to the cart centre. Rejected because the
   41 % stationary samples already came from that path: the cart centre is not
   a standable point and the final segment can resolve to zero movement.
2. Add a special press force or ring at the cart. Rejected because the user
   locked normal collision and physics as the crowd resolver, and the repository
   forbids a second crowd system.
3. Enforce the home direction in the shared movement intent, preserving the
   actor's lateral dodge and letting normal collision resolve the crowd. This is
   the chosen option.

### Chosen option

The final shared movement commit adds a positive inward component when the
payload home is known and the current intent is zero or points away. Inside the
cart volume the target is the cart; outside it is the navigator/route target.
No physics force, teleport, spawn change, or map branch is added.

### Why this option: It is the smallest change that addresses the measured cause, reuses the existing
shared movement and collision owners, preserves combat dodge, and is observable
through `npc.window`, `payload.npc-contact`, and existing cart events. It does
not require a header change or a new navigation system.

### Falsifiable check: A pinned `mimita-pipes` payload run must show in-volume stationary below 5 % and
at least 90 % of living NPCs in volume in the 60 s window after they reach the
cart. The observed run reached 7.68 % stationary (a large improvement from
41.1 %) and 17.62 % in-volume, so the stationary target is close but the 90 %
arrival target is not met. The next measured cause is vertical route rejoin and
reachable climb steps, not the cart press.

### Rejected alternatives

- Navigator-only path to the cart centre: rejected because it produced the 41 %
  stationary samples and cannot guarantee a standable final point.
- Special press force or ring: rejected because the user locked normal physics
  and the repository forbids a second crowd system.
- A separate per-actor arrival event: rejected because `npc.window` is the
  single sampled source and `payload.npc-contact` is the bounded edge event.

## Slice 2 experiments (reverted)

Two heuristic `findClimbStep` bounds were tried after the slice-1 proof and
both regressed, so neither is kept:

- Jump-only clamp (8.81 m), run `20261206_210537` (gen 1082): in-volume 14.24 %,
  stationary in volume 17.40 %, **0 `npc.climb-step`**, 2 `npc.nav-gap`,
  409 `npc.corner-stuck`, 170 reversals. The clamp removed every candidate on
  the helix.
- Jump + rocket-rise clamp (13.8 m), run `20261206_213459` (gen 1087):
  in-volume 2.52 %, stationary 27.27 %, 0 `npc.climb-step`, 44
  `npc.drop-step`, 437 `npc.corner-stuck`, 160 reversals. The cart was at route
  208/787 with no attacker in the box, so the run is also a poor comparison,
  but the missing climb steps confirm the mechanism is wrong.

The clamp is reverted. The bounded `npc.nav-gap` event and `legal_rise_m`
diagnostics remain. The correct next mechanism is B3 route-link data: derive
`walk/jump/dash-jump/rocket-jump/drop/slope` links from the actual route
geometry, insert them through the navigation owner, and filter by actor
capability. Do not guess a global rise bound again.

## Remaining work

- B3 route-link capability data and rendezvous for the returning actors.
- Re-run the 24-actor scene and compare the 60 s post-arrival occupancy.
- Fix the EXE-to-DLL telemetry accessor interface so `npc.telemetry-window`
  `top_types` is populated in the DLL (`issue-879697346dab`).

## Links

- `issue-676d43d88c5a` (arrival acceptance and discussion)
- `issue-5fb78b510bba` (vertical arrival history)
- `issue-b18e63894585` (corner traps)
- `issue-879697346dab` (NPC telemetry)
