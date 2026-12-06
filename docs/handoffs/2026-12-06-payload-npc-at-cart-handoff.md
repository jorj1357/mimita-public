# Payload NPCs at the cart — continuation handoff

- **Date:** 2026-12-06 UTC
- **Previous agent:** `spec-governance-npc-nav`
- **Branch/checkout:** `codex/creative-studio`, root `C:\mimita-v9`
- **Base commit:** `a8c06f537021f34d0bb5af0a99d67b5b8013906c`
- **Published game DLL:** generation **1057**, `build\game\generation-1057\game-g1057.dll`
- **DLL SHA-256:** `3074a5c3bf5d4c7c991587a42047609e858f5789516120ba8750878a0a8c63ae`
- **Publishing request/attempt:** `build-request-44884e982a45` / `game-dll-20261206T014243224192Z-5e0a4e`
- **Visible proof run:** `20261206_015110_01` (stopped after analysis; journals preserved)
- **Status:** first behavior slice is implemented and compiled; the visible run proves it is **not enough**. The NPCs still spend most of their time below the cart.

## 1. Task

The user goal: **all payload NPCs should be at the cart as much as possible, on the cart’s level, and fight near it.** They should not stand under it or fight on lower floors.

User decision (2026-12-06): **NPCs always run from their map spawn. Never respawn or redeploy near the cart.** Long spawn-to-cart runs are accepted; rejoin must use navigation and the existing movement techniques, not teleport or a cart-side spawn.

The durable decision is recorded in:
- `docs/specs/gamemodes/payload.md` section 0.14 Decision log
- `docs/specs/npc-behavior/npc-behavior.md` Decision log
- `docs/specs/npc-behavior/npc-behavior.md` R-PAYLOAD-NPC-03

## 2. Current state

### Implemented and compiled in generation 1057

- **Cart position is the movement home target.**
  - `src/npc/npc.cpp` `makeNavGoal` returns the cart position (or `travelSlot`) with a float-epsilon tolerance for payload goals; hazard/survival goals still use their own movement.
- **3D engage gate at the goal level.**
  - `src/npc/npc.cpp` `senseWorld` computes `payloadEngageAllowed` from same-level, cart leash, and LOS.
  - Off-level or out-of-leash targets no longer select `KillTarget`/`FocusTarget` as the goal.
  - Emits `payload.npc-engage-denied`.
- **Route-spine target for off-level actors.**
  - `src/network/server-gamemode.cpp` `payloadRouteSpineTarget` picks the nearest same-level route point and advances toward the cart.
  - On-level actors get the cart position; off-level actors get the route waypoint.
- **Level-aware `atObjective`.**
  - `src/network/server-gamemode.cpp` requires the interaction box **and** the cart level band.
- **Events added.**
  - `payload.npc-home` (1 Hz per actor; currently still separate)
  - `payload.npc-return` (transition)
  - `payload.npc-engage-denied` (1 Hz max per actor)
  - `payload.cart-trace` per-NPC `payload_in_volume`, `payload_level_delta_m`, `payload_returning`
  - `npc.objective-context` extra level/return fields
- **Specs updated.**
  - `docs/specs/npc-behavior/npc-behavior.md`: R-NPC-OBJECTIVE-01, R-PAYLOAD-NPC-01..05, section 18 design, section 19 telemetry contract.
  - `docs/specs/gamemodes/payload.md`: 0.14 target contract; old 0.12/0.13 ring/guard text superseded.
  - `docs/specs/README.md`: spec quality loop, rule format, proof visibility, decision record.
- **Tooling.**
  - `devscripts/spec-lint.py` (0 errors, 0 warnings, 35 pending known gaps, 11 rules).

### Implemented but incomplete

- The engage gate only changes the **goal**. It does **not** clear `sensors.hasTarget` or block the fire/attack path. Off-level NPCs still shoot.
- `payload.npc-return` is emitted on the ±2 m level-band bit, not on arrival. It oscillates.
- Target candidate selection is still global; `squad_focus` / retaliation can choose enemies far from the cart.
- The route-spine target exists, but there is no route-progress/corner-stuck detection or unstick loop.
- No `npc.window` batch, no observer bundle, no journal budget yet. The telemetry contract is specified but pending.

### Proven in runtime

- Generation 1057 includes the two TUs (object cache + `link.rsp`), and both snapshot hashes matched live.
- Initial and post-link coherence passed in `5e0a4e`.
- The visible run reached active mode; the client ran and produced frames.
- The code compiles and links.

### Not proven

- Human visual acceptance.
- That an off-level hit landed on an off-level victim (damage events carry IDs; heights not resolved).
- That the route spine actually climbs the 20–60 m in the body follow path (positions only partly evidence it).
- Why the cart is `blocked` at 426.9 m.
- 60 Hz.

## 3. Evidence

### Visible run `20261206_015110_01`

- Generation 1057, DLL SHA `3074a5c3…`, EXE build `2026-12-06T01:10:15.187977Z`, `mimita-pipes`, payload, launch mode 33, profile `tdm-validation`, 24 NPCs.
- Server journal: `logs/2026-12-06/20261206_015110_01/server-01/events-0016.jsonl` and `events.jsonl` (rotated).
- Client journal: `logs/2026-12-06/20261206_015110_01/client-01/events.jsonl`.
- Analyzed t=21.1–412.7 s, ticks 451–11926.

### Failure counts

- Last `payload.cart-trace` (t=412.7, tick 11926): cart `[5.16, -41.19, 902.63]`, travelled 426.9 m, `advancing=false`, `blocked=true`, attackers 0, defenders 2.
- 24 NPCs: `payload_in_volume` **true 2 / false 22**. `payload_level_delta_m` median **−27.38**, min −60.19, max +1.21. **22 under the cart (<−2 m)**.
- Aggregate over 382 traces: mean **1.27/24 in volume**, 21.1 off-level, 17.6 below, 2.31 within ±2 m.
- `payload.npc-home`: 4,605 samples; `returning` 4,001 (**86.9%**), `in_volume` 265 (5.8%); level delta median −17.37.
- `payload.npc-engage-denied`: 1,620; **off_level 1,615**, out_of_leash 5; target-cart distance median 58.4 m, max 284.2; only 270 ≤25 m.
- `payload.npc-return`: **378 start / 379 end**; 109 end events >50 m from cart, max 543.8 m.
- `npc.utility-decision`: only 61 events, goals MoveToObjective 32 / DefendSite 29; **zero `KillTarget`/`FocusTarget`** events, so the “no off-level KillTarget” check is vacuous.
- `npc.target-changed`: 1,548; max target distance **497.9 m**, median **119.2 m**; only **93 (6.0%) within 25 m**; reasons squad_focus 1,282, retaliation 142, module_scored 104, proximity 20.
- `npc.nav.result`: 4,413 routes, all success; off-level 955/955 success, 0 partial; path median 19.3 m, max 504.3 m.
- Shots: **711 of 788 fired from >2 m below the cart**, median 38 m below; **421 hit**; 465 `npc.attack-gate attack=true` from >2 m below.
- `payload.team-metrics`: attackers 5→0, defenders 0→2, `both_seconds` 7.97 s, pushed 426.9 m, blocked 15.9 m over 8 s, max attackers 8 / defenders 4.
- Tick: `performance.server-tick-window` total p50 **30.3 ms**, p95 **65.2 ms**, p99 **80.7 ms**; npc_avg median **31.5 ms**; 136/389 windows had a >100 ms tick; worst steady stall **484 ms at tick 9100**. Persisted active-segment `measure-events` shows total_avg p50 40.47 ms, p95 73.99 ms, max 484.03 ms; npc_max p50 94.1 ms, max 422.3 ms.

### Headless run excluded

- `20261206_014629` was started with `--test-headless` by mistake, stopped, and is **not** visual/behavior acceptance. The correction is in `issue-676d43d88c5a`; the proof-visibility rule is in `docs/specs/README.md`.

### Build history

- `build-request-ec48b505c647` failed at codegen: stale `config/hot-reload/packet-ledger.json` after `server-gamemode.cpp` line shifts; regenerated.
- `build-request-e95eb44540c0` failed compile in another owner’s `src/network/server-packet-chat.cpp:943` (`near` Windows macro). Minimal `near`→`nearBall` fix applied after two unanswered asks; record in `issue-676d43d88c5a` and the changelog.
- `build-request-50605de41713` compiled and linked all our files but failed `coherence_validation` because `src/entities/player-animation.cpp` was edited mid-build.
- `build-request-44884e982a45` published generation 1057; our TUs are in `link.rsp`; coherence passed in the publishing attempt.

## 4. Open items, in order

### A. Gate the fire path, not only the goal

- File owner: `src/npc/npc-combat.cpp`, `src/npc/npc.cpp`.
- When `payloadEngageAllowed` is false, the NPC must not fire or retain a fire target.
- Clear/ignore `sensors.hasTarget` for the fire path, or add a `canFire`/`engageAllowed` gate before the attack/fire decision.
- Extend `npc.fire-gate` with `in_volume`, `self_level_delta`, `target_level_delta`, `leash`, `reason`.
- Acceptance: a visible payload run has **zero** shots from >2 m below the cart at an off-level target.

### B. Latch Return until arrival

- File owner: `src/npc/npc.cpp`, `src/network/server-gamemode.cpp`.
- Return must be a state, not a ±2 m boundary toggle.
- Enter when off-level or outside the volume; stay until `atObjective` true, death, or a timeout.
- Emit one `payload.npc-return` start and one end per episode.
- Acceptance: no 378/379 oscillation; no “return end” >50 m from the cart unless it is a death/timeout.

### C. Filter target candidates to the cart

- File owner: `src/network/server-npcs.cpp` (candidate build), `src/npc/npc.cpp` (gate).
- Build candidates only from enemies inside the cart leash and level band; if none, hold the cart.
- `squad_focus` may choose the aim target, but must not pull the body or trigger outside the cart volume.
- Acceptance: target median near the cart; very few/no targets >25 m; zero `squad_focus` movement outside the leash.

### D. Route progress, corner detection, and unstick

- File owner: `src/npc/npc-navigator.cpp`, `src/npc/npc.cpp`, `src/network/server-gamemode.cpp`.
- Add `npc.path-progress`, `npc.reversal`, `npc.corner-stuck`.
- If route distance does not change for ~2 s, choose a different route entry or run the existing unstick path.
- The route spine must target a rendezvous ahead of the cart, not the cart’s current point from below.
- Acceptance: no NPC stationary under the cart for >5 s; route distance decreases/increases toward the cart; no repeated reversal at the same corner without a corner-stuck event and recovery.

### E. Run-from-spawn speed (no cart respawn)

- User decision: **always run from map spawn**; never respawn/redeploy near the cart.
- Defenders spawn at the route end (~787 m from the start), attackers at the start. Long runs are accepted.
- Improve the run, not the spawn:
  - route entry at the actor’s level,
  - rendezvous ahead of the moving cart,
  - dash/bhop/air-strafe/slope-launch/down-dash/jump/dash-jump/rocket-jump,
  - no combat while returning.
- Do **not** add a cart-side spawn/teleport.
- Acceptance: a fresh spawn uses the route and reaches the cart as fast as the movement techniques allow; no stuck corner; no combat pull-away.

### F. Telemetry and observer bundle

- Spec: `docs/specs/npc-behavior/npc-behavior.md` section 19, R-NPC-TELEMETRY-01..05.
- Issue: `issue-879697346dab`.
- Implement:
  - `npc.window` 1 Hz batch with fixed columns and one row per living NPC;
  - `npc.target-decision`, `npc.path-progress`, `npc.reversal`, `npc.corner-stuck`, `npc.engage-summary`, `npc.telemetry-window`, `payload.cart-summary`;
  - fold `payload.npc-home` into `npc.window`;
  - trim `payload.cart-trace`;
  - `events-query.py --stats`, `npc-observe.py --bundle`.
- Budget: ≤1.5 MB/min for 24 NPCs; 20 s ring buffer; 10 s failure slice.
- Acceptance: a 5-minute visible run stays in budget and the bundle names a stuck actor with route/cart/level/reversal context.

### G. 60 Hz

- Issue: `issue-067bf728d818`.
- Current: ~31 ms NPC phase, p50 30.3 ms, p95 65.2 ms, p99 80.7 ms; 136/389 windows >100 ms; worst 484 ms.
- After A–D, re-measure. Then instrument per-tick world sub-phases (NPC sim, projectiles, contact) and attack the largest owner. Keep movement, collision, damage on every fixed tick.
- Do not treat build success as performance proof.

## 5. File ownership

### Files changed by this session

- `src/npc/npc.cpp`
- `src/network/server-gamemode.cpp`
- `src/network/server-packet-chat.cpp` — only `near`→`nearBall` in the `va_ball_contact` block. This file is leased by `rl-physics-handoff-2`; the liveness exception is recorded. Do not revert the rename; the owner adopts the current content.
- `docs/specs/README.md`
- `docs/specs/npc-behavior/npc-behavior.md`
- `docs/specs/gamemodes/payload.md`
- `devscripts/spec-lint.py`
- `docs/changelog/2026-12-06/20261206_0056-spec-governance-payload-npc-nav.md`

### Files owned by other active agents

- `src/entities/player-animation.cpp` — `animation-aim-camera-weight`; an edit mid-build caused the `50605de41713` coherence failure. Check the current hash/last write before a retry.
- `src/network/server-packet-chat.cpp` — `rl-physics-handoff-2` lease. Do not edit the `va_ball_contact` block except to preserve `nearBall`.
- Physics/vehicle files — `rl-physics-handoff-2` leases; do not edit.

### Files the next agent may edit

- `src/npc/npc.cpp`
- `src/npc/npc-combat.cpp`
- `src/npc/npc-navigator.cpp`
- `src/network/server-npcs.cpp`
- `src/network/server-gamemode.cpp`
- `config/npc-difficulty.json`
- `docs/specs/npc-behavior/npc-behavior.md`
- `docs/specs/gamemodes/payload.md`
- new `devscripts/events-query.py`, `devscripts/npc-observe.py`

Check `agent-coord.py edit begin <path>` before editing; other agents may hold leases.

## 6. Build/run instructions

### Build

- Queue a build note before saving compiler inputs:
  `python devscripts/build-note.py --changes "..." --why "..." --header-fanout 0 --expected-seconds 300 --files <paths> --agent <agent>`
- File a durable request:
  `python devscripts/agent-coord.py --agent <agent> build request --auto --kind integration --why "..." --expected-seconds 300 --paths <paths> --issue issue-676d43d88c5a`
- If policy returns `ask`, send the peer ask(s), then `build auto-approve <id> --no-response` until status `approved`.
- Start only through the root dev-loop:
  `python devscripts/dev-loop.py --request agent-build --build-request <approved-id>`
- If codegen fails on `packet-ledger.json` after line shifts:
  `python devscripts/packet_registry_codegen.py` then `--check`; requeue.
- After every build, read `game-generation.ready.postmortem` and record the cause in the issue.

### Visible test run

- Pin the published generation:
  `python devscripts/dev-loop.py --start-test-run --test-profile tdm-validation --test-launch-mode 33 --test-map mimita-pipes --test-game-generation 1057`
- **No `--test-headless`.** User-visible behavior tests are visible unless the user/spec explicitly allows headless.
- Record the run ID and server/client journal paths.
- Stop only your run:
  `python devscripts/dev-loop.py --stop-test-run <run-id>`
- Do not touch the live run `20261206_002739` or any run you did not start.

### Current build self-repair state

- No object-cache quarantine active.
- `config/hot-reload/packet-ledger.json` regenerated and `--check` passes.
- `src/network/server-packet-chat.cpp` has the `nearBall` minimal fix.

## 7. Coordination state

- Issues:
  - `issue-676d43d88c5a` — payload NPC home target / local combat / return (primary).
  - `issue-a2f28921218c` — 3D navigation route spine / rendezvous / fastest rejoin.
  - `issue-5fb78b510bba` — vertical arrival bug (linked).
  - `issue-067bf728d818` — 60 Hz (linked).
  - `issue-879697346dab` — compact telemetry / event budget / observer bundle.
  - `issue-02c435ab3913` — hot-reloadability of the behavior.
  - `issue-b40f1851af88` — spec lint / rule headers / generated index.
- Unanswered questions:
  - `rl-physics-handoff-2` was asked twice about the `near` compile fix and did not reply; the fix was applied under the liveness rule and the owner was notified.
  - `animation-aim-camera-weight` was asked to pause `player-animation.cpp` during the retry; no reply was needed.
- Active peers: many; always `agent-coord sync` and check leases before editing.

## 8. Known limits / do not claim

- **Human visual acceptance is not claimed.** The visible run had a client, but no human review was recorded.
- The first slice is incomplete: 22/24 NPCs below the cart, 711/788 shots from below, return oscillation, target median 119 m.
- The route spine’s climb is not proven in body positions.
- The cart was `blocked` at 426.9 m; cause not established.
- 60 Hz is not met.
- The telemetry contract is specified but not implemented; `spec-lint` reports 35 pending known gaps.
- Do not add a cart-relative NPC respawn/redeploy. The user chose map-spawn runs.

## 9. First exact next step

Implement slice A (fire path gate) + B (Return latch) + C (cart-local target candidates) in one build, with the spec fields from R-PAYLOAD-NPC-02/03 and R-NPC-TELEMETRY-03. Then run the visible 24-NPC `mimita-pipes` scenario and check:

- zero shots from >2 m below the cart,
- no `KillTarget`/`FocusTarget` while off-level or out of leash,
- Return does not oscillate,
- target median near the cart,
- in-volume occupancy rises above the current 1.27/24.

Do not start with the 60 Hz optimization; fix the behavior churn first.
