# Lane D client AI: teammate-safe targeting, objective routing, aim modes, and real jumps

## Task and session

- Agent: `client-ai`
- Session: current OpenCode session
- Date/time: 2026-12-06T20:40Z
- Branch: `codex/creative-studio`
- Base commit: `614d969b` (shared tree)
- Final commit: not committed by this activation
- Issue: `issue-f8873319f12b` (client AI controller); lane handoff
  `docs/handoffs/2026-12-06-lane-d-client-ai.md`
- Published evidence generation: **1078**, DLL
  `build/game/generation-1078/game-g1078.dll`, sha256
  `179098a6f8a039cd5943f39f603577072bfcff7d20936e9c5b26222c19238ba1`.
  Pinned EXE artifact `2026-12-06T19:03:00.569282Z`, sha256 `932e6f5d...`.

## Request and changes

The user asked for D1-D7 with visible action-asserted tests and then directed:
"we arent using scaled jump for npcs unless its the smash melee mode". The
implementation treats `hold_scaled` as a smash-melee-only movement-profile
policy and skips smash charging in this pass.

- `src/actor/player-ai.cpp`
  - D1: hostility resolves from the mode's `npc_targeting` policy or the
    team-strict fallback and reuses `npcTargetingIsHostile`. Payload teammates
    are never targets; an unknown team is never hostile. The same resolver
    feeds teammate spacing.
  - D2: `aim_mode` is `enemy` only for a hostile actor with LOS inside the
    equipped weapon's range; otherwise `objective` or `movement`. Air strafe
    follows the movement goal, not the target.
  - D3: the known group objective is the route goal even while a visible fight
    is happening; combat is an aim/strafe overlay and no longer cancels route
    planning.
  - D4: traversal capability comes from the active `MovementConfig` /
    scaled jump velocity, not fixed 0.9 m / 2.0 m values. A forward
    walkable-surface probe triggers jump, double jump, dash-jump, down-dash, or
    a bounded rocket-jump self-launch. Modulo jump/dash/down-dash triggers are
    removed.
  - D5: `frame.jump` (the held bit) is emitted for a 3-tick pulse. The network
    movement report carries only `jumpHeld`, and the shared kernel derives the
    press edge from its transition; `jumpPressed` alone never reaches the
    server. A release arms the air jump; the pulse re-presses for the second
    jump.
  - Rocket-jump commit fix: the 36-tick commit no longer cancels on pre-launch
    airborne velocity. It stays active long enough to finish the down/back aim
    and fire the shared rocket owner, which is what actually produces the Z
    change. Generation 1076 showed the cancellation bug (rocket action present,
    Z span 0.00); generation 1078 proves the fix (Z span 4.01).
  - Evidence: `player.ai.state` carries `aim_mode`, `target_team`,
    `target_is_teammate`, `can_engage`, `jump_input_mode`; `player.ai.action`
    carries `jump_held`, `jump_pressed`, `jump_input_mode`,
    `jump_held_ticks`, `jump_charge_ticks`, `double_jump`, `rocket_jump`,
    `rocket_weapon`, `gap_ahead`, `following_route`, `objective_following`.
  - D6 (`NpcBrain::decide` wiring) is a known gap: the shared tactical wish is
    still owned by the NPC pipeline and needs the Lane B interface. The client
    remains one decision owner inside `player-ai.cpp` and does not add a second
    movement/aim formula.
- `docs/specs/actor-presets/actor-presets.md`: Decision-log entries for the
  smash-only `hold_scaled` policy, objective-first client movement, and
  mode-policy hostility.
- `devscripts/check-client-ai-actions.py`: visible journal assertions for
  teammate targeting, no-target aim, jump/ledge, dash-jump, air-strafe, and
  rocket-jump. Missing evidence fields are INCONCLUSIVE, never PASS; dedicated
  jump scenarios can pass `--require-action`.
- `devscripts/scenarios/client_ai_payload_actions_v1.json`,
  `client_ai_tdm_dust2_actions_v1.json`, `client_ai_no_target_zero_v1.json`:
  visible scenarios pinned to the tested generation.
- `src/debug/structured-log.cpp`: one behavior-neutral cache-break comment
  added after a link-only failure whose object manifest was stale. No logic
  was changed there by this lane.
- `config/hot-reload/packet-ledger.json` / `src/host/generated/packet-registry-v1.h`:
  regenerated after the first build request failed the codegen preflight;
  `packet_registry_codegen.py --check` passes with 82 packets.

No NPC, server, render, or collision logic was changed by this lane.

## Decision record

- **Problem/evidence:** at HEAD the client used a hardcoded `tdm ||
  juggernaut` team list, so Payload (`npc_targeting: opposite_team`) treated
  every living actor as hostile. The client set only `jumpPressed`; the network
  report carries only `jumpHeld` (`engine-tick-net.cpp`), so the authoritative
  movement owner could not derive a ground-jump press. The route planner only
  ran when the enemy was hidden, so visible fights produced pure strafing into
  walls. Hold-scaled charging is configured only in
  `config/movement/movement-smash.json`.
- **Options considered:**
  1. Add Payload to a hardcoded team-mode list; rejected because it repeats the
     original mode-list bug and diverges from the server policy.
  2. Implement hold-charge for every NPC/client jump; rejected because only
     smash melee selects `hold_scaled`, and holding elsewhere would invent an
     ability.
  3. Use the mode's `npc_targeting` policy and the shared hostility predicate;
     emit a short held jump pulse for press profiles; keep charge behind the
     active `MovementConfig` policy. Chosen.
- **Chosen option:** mode-policy hostility + objective-first routing + one held
  jump pulse; no charge outside `hold_scaled`.
- **Why:** it preserves server authority and one movement formula, avoids
  friendly fire, and makes the visible action events match what the movement
  kernel actually receives.
- **Falsifiable check:** a visible Payload/TDM run must show
  `target_is_teammate=false` in every state, zero same-team
  `server.damage.applied`, a changing `aim_mode`, and `player.ai.action`
  jump/dash/air-strafe/rocket rows with the matching position change. A normal
  `press` profile must never show a `hold_scaled` charge window.

- **Second decision (rocket commit):** the first capability run on gen 1076
  showed a `rocket_jump` action with Z span 0.00. The commit was cleared on
  `!onGround && vel.z > 1` before the aim settled, so the rocket never fired.
  Options: keep the cancellation and accept a no-launch action (rejected: it is
  a false action event), or let the bounded 36-tick commit run and fire only
  once the camera is aligned (chosen). Falsifier: gen 1078 TDM run
  `20261206_202934` must show `rocket_jump` with Z span > 1.2 m.

## Validation

- Build evidence: generation **1078** published from attempt
  `game-dll-20261206T202434495110Z-d0420b` (187.839 s). It compiled
  `src/actor/player-ai.cpp` (39.78 s) and lists it in `changed_paths`; the
  published `current.json` lists `player-ai.cpp` in `changed_sources`. Packet
  codegen check passes (82).
- Visible run A — TDM dust2cyberiav4, 120 s, gen 1078,
  run `20261206_202934` (client
  `logs/2026-12-06/20261206_202934/client-01/events.jsonl`):
  - teammate PASS: 173 `player.ai.state` rows, no `target_is_teammate=true`,
    193 `server.damage.applied` rows, zero same-team damage.
  - jump PASS: 4.28 m Z rise within 4 s of a pressed jump.
  - dash-jump PASS: 33.86 m planar travel within 2 s of a dash+jump pair.
  - air-strafe PASS: 206 goal-driven airborne strafe samples.
  - rocket-jump PASS: 4.01 m Z span.
  - 621 `player.ai.action` rows; checker
    `python devscripts/check-client-ai-actions.py 20261206_202934 --scenario
    teammate --scenario jump --scenario dash-jump --scenario air-strafe
    --scenario rocket-jump --require-action` reports all five PASS.
- Visible run B — Payload 24 actors, 90 s, gen 1076,
  run `20261206_201555`: teammate PASS and goal-driven air-strafe PASS;
  jump/dash/rocket INCONCLUSIVE because the cart route had no jumpable rise.
  This run is the teammate regression witness: 130 states, no teammate target,
  0 server damage events.
- No-target scenario: `20261206_203300` (gen 1078, zero-actor profile) was
  BLOCKED at run start (`test client did not connect`); the checker therefore
  reports INCONCLUSIVE, not PASS. The TDM run has targets, so its no-target
  check is not applicable by design.
- Payload gen 1078 rerun `20261206_203441` was BLOCKED at run start
  (`client did not observe active mode`, max_tick_stall_ms=1862). This is a
  shared launch/server stall, not an AI behavior result; the gen 1076 payload
  run remains the payload witness.
- `changelog.py --validate` recorded after creation.

## Limits and next step

- D6 (route the client through `NpcBrain::decide` + `ActorIntent`) remains open
  because the tactical wish is still produced by the NPC pipeline; wiring it
  now would either mirror the client's own wish or create a second policy.
- Smash charging is intentionally skipped; only the smash-specific movement
  profile enables `hold_scaled`.
- A true no-target run needs a server profile that actually produces zero
  hostile actors; the current zero-actor launch failed to connect. The
  no-target assertion is implemented and returns INCONCLUSIVE rather than a
  false PASS.
- The gen 1078 payload rerun hit a mode-start stall; do not treat it as an AI
  regression. Re-run the payload scenario after the launch stall issue is
  cleared if payload-scene action evidence is required.
