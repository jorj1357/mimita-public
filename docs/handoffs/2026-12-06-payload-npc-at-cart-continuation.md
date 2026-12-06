# Payload NPCs at the cart — continuation after slices A-B

- **Date:** 2026-12-06 UTC
- **Agent:** `payload-npc-at-cart`
- **Issue:** `issue-676d43d88c5a`
- **Branch/checkout:** `codex/creative-studio`, root `C:\mimita-v9`
- **Published DLL:** generation **1060**, `build\game\generation-1060\game-g1060.dll`
- **DLL SHA-256:** `3bff71e20f2e728fc84dcb2e781380f3aed76a16c00930a1791f9c92e118f96d`
- **Publishing request/attempt:** `build-request-7ac786927a19` /
  `game-dll-20261206T044829718243Z-0092ff`
- **Visible run:** `20261206_050735` (gen 1060, `mimita-pipes`, launch mode 33,
  `tdm-validation`, 24 NPCs, visible). Stopped after analysis; journals preserved.

## 1. What is proven now

Slices A (fire gate) and B (latched Return) are published and runtime-proven.

Run `20261206_050735` aggregate (`server-01/events*.jsonl`, ~2 journal files,
`.dev/analyze-payload-proof.py`, `devscripts/events-query.py`):

- **Shots:** 5 total. Previous run `20261206_015110_01`: 711, **711/788 from
  >2 m below the cart**. Every `npc.fire-gate` allow sample had `in_volume=true`,
  `|self_level_delta_m| <= 2.0`, `target_cart_distance_m <= 15.3`. Denials:
  self_off_level 74, target_off_level 56, self_out_of_leash 17,
  target_out_of_leash 1, no_los 4. Because every shot passes this gate, there
  were **zero below-cart shots**.
- **Return:** 149 starts (137 out_of_volume, 12 off_level), 126 clean `arrived`
  ends, 34 timeout re-plans. Previous run: 378 start / 379 end. No per-band
  oscillation.
- **Engage denials:** `payload.npc-engage-denied` off_level 2023, out_of_leash 5.
- There was 1 spawn-phase `npc.utility-decision goal=KillTarget` before the cart
  objective was known (`objective_known=false`, `payload_engage_allowed=false`);
  it did not fire.

## 2. What is NOT proven (the remaining user goal)

The user goal is NPCs at the cart, on its level, fighting near it. That is not
met yet:

- `payload.npc-home` in_volume 196/4440 (4.4%); level-delta median **-8.54 m**.
- Last `payload.cart-trace` tick 11456: **1/24 in volume**, 21/24 returning,
  level-delta median **-9.59 m**, cart `[61.07, -41.19, 885.30]`, 368.3 m
  travelled, `advancing=true`.
- **351 `npc.stuck-episode`** across the run. Positions are spread across the
  map at various heights, not only under the cart. Sample: actor 100027 at
  `[96.5, 21.2, 884.2]`, state RETREAT, net displacement 2.1 m; actor 100031 at
  `[86.0, 92.2, 864.7]`.
- The authored route brings NPCs beside/under the cart at a lower level, but the
  final vertical approach to the cart surface does not complete.

## 3. Source changes in generation 1060

Already published; do not revert.

- `src/npc/npc-combat.cpp`: `emitPayloadFireGate` and the payload gate at the top
  of `NpcCombat::tryFire`. Requires shooter+target on the cart level band,
  both inside the engage leash in X/Y, and LOS; emits `npc.fire-gate` (fields:
  allow, reason, in_volume, self_level_delta_m, target_level_delta_m, leash_m,
  level_band_m, target_cart_distance_m) and `npc.fire-blocked`.
- `src/network/server-gamemode.cpp`: file-local Return latch
  `gPayloadReturnActive` / `gPayloadReturnStartTick` in `serverTeamBrainTick`;
  enter clearly off-level (>1.5x band) or clearly out-of-volume (>1.25x leash),
  end on arrival/death, 90 s timeout re-plans. `payload.npc-return` is emitted on
  the latch edge. Route-spine travelSlot only when returning AND off-level.
- `devscripts/events-query.py`: new journal summarizer (`--stats`, `--event`,
  `--preset payload-cart`, `--json`, `--out`). This is the first slice of
  R-NPC-TELEMETRY-04.
- Spec/decision records updated in `docs/specs/gamemodes/payload.md` 0.14 and
  `docs/specs/npc-behavior/npc-behavior.md` Decision log + "Currently working".
- Changelog: `docs/changelog/2026-12-06/20261206_0435-payload-npc-cart-fire-gate-return-latch.md`
  (validated).

## 4. Slice C — prepared, not applied

- Patch: `.dev/propose/server-npcs-payload-target-filter.patch`
  (current proposal `proposal-d58e3d9cf41d`; regenerated against the post-build
  `server-npcs.cpp`; `git apply --check` passes). An earlier proposal id
  `proposal-015c3554fadc` is superseded because `npc-server-perf` edited the file.
- Effect: after target selection funnels into `nearestPlayer`/`nearestNpc`, clear
  the chosen target unless it is within the cart engage leash in X/Y and the
  cart level band (+1 m capsule half-height). Covers focus, retaliation, module,
  and proximity selection in one insertion.
- `git apply --check` passed when generated. **`src/network/server-npcs.cpp` is
  leased by `npc-server-perf`** (their phase-window/budget block is at the end of
  `simulateSharedNpcs`; the patch does not touch it). Re-request the lease or ask
  them to apply the proposal, then re-propose `git apply`.
- Also add: do not select `KillTarget`/`FocusTarget` until the payload objective
  is known (one spawn-phase example above).

## 5. Slice D/E — the next real fix

Measured hypothesis: the route spine reaches a route point at the actor's level
that is still below the floating cart; after that the actor stands under/beside
the cart and never climbs the last ~5-10 m.

Suggested smallest change (owner: `src/network/server-gamemode.cpp`,
`src/npc/npc-navigator.cpp`, `src/npc/npc.cpp`):

1. When a returning actor is within `plan_radius_m` (12.5 m) of the cart in X/Y
   but still off the cart level, set the travel slot to the cart's current
   position (or the nearest reachable cart surface), not the floor route point,
   so the existing 3D navigator resolves the final climb.
2. Add `npc.path-progress` (1 Hz), `npc.reversal`, and `npc.corner-stuck`
   (change-edge) per R-NPC-TELEMETRY-03.
3. If route distance does not change for ~2 s, choose a different route entry or
   run the existing unstick path.
4. Do not add a cart-side spawn/teleport (user decision recorded).

Acceptance for the next run: `payload.npc-home`/`payload.cart-trace` in_volume
rises well above 1/24; level-delta median approaches the ±2 m band; no NPC stays
under the cart >5 s without a return/progress event; both teams fight in the box
(shotted while `npc.fire-gate in_volume=true`).

## 6. Slice F and G

- F: implement the full `npc.window` 1 Hz batch, `npc.target-decision`,
  `npc.path-progress`, `npc.reversal`, `npc.corner-stuck`, `npc.engage-summary`,
  `npc.telemetry-window`, `payload.cart-summary`; fold `payload.npc-home`; trim
  `payload.cart-trace`; add the observer bundle `npc-observe.py`. Issue
  `issue-879697346dab`. Budget ≤1.5 MB/min for 24 NPCs.
- G: `issue-067bf728d818`, owned by `npc-server-perf` (NpcBrain extraction and
  phase windows). Gen-1060 build postmortem is about compile/resource pressure,
  not runtime tick instrumentation.

## 7. Build and run notes (learned this activation)

- Stale `config/hot-reload/packet-ledger.json` fails the build at codegen after
  source line shifts. Fix:
  `python devscripts/packet_registry_codegen.py` then
  `python devscripts/packet_registry_codegen.py --check`.
- **Use launch mode 33** for the visible payload proof
  (`--test-profile tdm-validation --test-launch-mode 33 --test-map mimita-pipes
  --test-game-generation <gen>`). Launch mode 79 ("Payload - mimita-pipes 24
  actors") failed readiness twice on gen 1060:
  - `20261206_050500`: client hello accepted, then `local_player_id=0`,
    `snapshots_received=0`, client reset.
  - `20261206_050242`: client ACCESS_VIOLATION at `mimita.exe+0xf5d24` after
    `client.first-frame`.
  Route this to `client-perf`; mode 33 joins.
- The gen-1060 build took 695 s (budget 600 s): compile 646.7 s,
  `server-gamemode.cpp` 114.9 s, `npc.h` 99-source fanout caused 93 extra
  compiles, queue_wait_max 472.75 s, peak host CPU 100%, minimum free RAM 288 MB.
  Avoid `npc.h` edits for small state; keep state file-local.
- Journals for run `20261206_050735` total >118 MB; use
  `devscripts/events-query.py <journal> --stats` and
  `.dev/analyze-payload-proof.py`.

## 8. Coordination state

- `npc-server-perf` holds leases on `src/npc/npc.cpp`,
  `src/npc/npc-internal.h`, `src/network/server-npcs.cpp` (expire ~06:11Z) and has
  a pending request `build-request-152e21b26225`. Do not edit those files
  directly.
- My leases (or expired): `src/npc/npc-combat.cpp`, `src/network/server-gamemode.cpp`,
  `docs/specs/gamemodes/payload.md`, `docs/specs/npc-behavior/npc-behavior.md`.
  Re-acquire before editing.
- Do not claim human visual acceptance. The visible client rendered frames, but
  no human review was recorded and occupancy is not met.

## 9. First exact next step

Apply slice C (after lease) and implement the near-cart final-approach change in
`serverTeamBrainTick`, then one combined build (queue a build note first, request
with `--auto`, delegate the wait). Run the visible mode-33 payload scenario and
check `payload.npc-home`/`payload.cart-trace` in_volume, level-delta median,
`npc.stuck-episode`, and `npc.fire-gate in_volume=true` shots.
