# Luau procedural player and NPC animation with planted feet and look ragdoll (issue-00cc93774728)

## Date

2026-12-22 (local; 2026-12-22 UTC)

## Agent

`lua-proc-anim`

## Summary

Implemented Luau-authored procedural animation for players and NPCs in
`My Creations > ffatest` while keeping `Player::updateProceduralAnimation` as
the single final pose owner and `RagdollModeSystem` as the single ragdoll
physics owner.

- `motion.set_policy` now validates, replicates and activates
  `animation.procedural` with authored neutral part poses, per-part look rules
  (weights, limits, smoothing), planted-foot IK/step parameters and hybrid
  look-driven ragdoll enablement.
- Procedural mode suppresses legacy clip/idle/aim/weapon/ADS pose leakage and
  emits bounded `anim.procedural.pose`, `anim.procedural.ragdoll`,
  `anim.procedural.invalid` and `anim.procedural.foot_violation` evidence.
- Scripted planted-foot IK converts metre parameters to the 2-units-per-metre
  avatar world, solves absolute pose-local leg rotations against world
  raycast ground targets, keeps planted feet anchored, lifts/lands steps with
  smooth clearance and chains steps when the other planted foot is already
  beyond reach.
- Look-driven ragdoll drives torso/head/arms physically while preserving the
  scripted leg world transforms across ragdoll torso writeback; live edits
  swap validated revisions without a rebuild and invalid saves retain the last
  valid revision.
- Server weapon-contact proxy poses (`contact_actor_*`) are marked
  collision-only and excluded from creator script animation. Remote
  procedural NPC presentation uses animation stride 1 so planted feet are
  solved every tick.
- Dev-loop build requests now honor their requested priority (normal by
  default) instead of hard-coding `below_normal`.

## Files

| Path | Purpose |
| --- | --- |
| `docs/specs/animations/animations.md` | R-ANIM-LUA-02 contract and decision log |
| `docs/specs/movement/luau-player-npc-motion.md` | R-LUA-MOTION-05 proof and decisions |
| `src/motion/motion-policy.h` | Procedural policy schema and proceduralActive API |
| `src/motion/motion-policy.cpp` | Validation, replication and activation |
| `src/entities/player.h` | Collision-proxy flag |
| `src/entities/player-animation.cpp` | Single procedural pose owner and diagnostics |
| `src/entities/animation-procedural-solver.h` | Scripted foot IK types and diagnostics |
| `src/entities/animation-procedural-solver.cpp` | Raycast foot IK, step solver and metrics |
| `src/ragdoll/ragdoll-mode.cpp` | Procedural ragdoll torso/leg writeback preservation |
| `src/network/server-physical-contact-actors.cpp` | Mark weapon-contact proxy poses |
| `src/network/multiplayer-interpolation.cpp` | Procedural remote animation stride and ragdoll aim |
| `src/network/server-npcs.cpp` | Replicated NPC look aim |
| `src/npc/npc.cpp` | NPC look input handling |
| `src/npc/npc-internal.h` | NPC look state |
| `src/luau/luau-script-host.cpp` | Lua script host support |
| `src/input/input-router.cpp` | Agent look input without focus |
| `config/world-projects/templates/ffatest/scripts/main.luau` | Editable ffatest procedural policy |
| `config/luau/capabilities.json` | Luau capability schema |
| `config/luau/mimita-api.luau` | Generated Luau API surface |
| `docs/specs/mods/luau-api-reference.md` | Generated Luau API reference |
| `devscripts/scenarios/ffatest_luau_procedural_anim_v1.json` | Main runtime proof scenario |
| `devscripts/scenarios/ffatest_luau_motion_default_mode_v1.json` | Default-mode isolation scenario |
| `devscripts/dev-loop.py` | Build request priority handoff |
| `devscripts/dev_loop/game_build.py` | Worker priority from build request |
| `devscripts/game_build_worker.py` | Preserve normal priority under pressure |

## Evidence

- Build: attempt `game-dll-20261222T061947405206Z-366b20`, request
  `build-request-f1047ca568ad`, generation 1486,
  `build/game/generation-1486/game-g1486.dll`, SHA-256
  `9d3361d9ac519ec607430eb83b1912e15417f24323070f1b05a99d9805340f63`.
  Requested/effective priority `normal`.
- Main proof: `ffatest_luau_procedural_anim_v1`, run `20261222_062818`,
  generation 1486, PASS 14/14. Client journal:
  `logs/2026-12-22/20261222_062818/client-01/events.jsonl`.
  - Player: look pitch -19.37..39.37 deg; torso pitch -11.86..27.46 deg;
    head pitch -16.46..33.46 deg; torso forward Z -0.264..0.407; planted slip
    max 0.026/0.065 m; step_count up to 28; 158 ragdoll samples finite with
    max angular speed 10.017, torso target error max 8.134 deg, head error
    max 15.553 deg, tether max 0.636 m.
  - NPC: look pitch -35..35 deg; torso pitch -27.3..27.3 deg; head pitch
    -29.75..29.845 deg; planted slip max 0.037/0.026 m; step_count up to 86;
    327 ragdoll samples finite with max angular speed 22.104, torso error
    max 7.215 deg, head error max 44.664 deg, tether max 1.818 m.
  - Policy revisions: rev1/rev3 hash
    `93800897e5987d698daf8f73d7a319d4439da77669e4f1ceff8d93f2dc52a5fa`;
    live edit rev2 hash
    `33e332930572e04324913cfcb3de334077fdbd1572b2f085a94c6fb903ecf26a`;
    invalid saves hashes `39187668...` and `b55bd5cc...` rejected retaining
    rev2; restore rev3; camera restored 95 -> 100.
  - Zero `anim.procedural.foot_violation`, zero `anim.procedural.invalid`,
    zero `process.crash`.
  - Screenshots: `logs/2026-12-22/20261222_062818/client-01/screenshots/3939-ffatest_procedural_neutral.png`,
    `4575-ffatest_procedural_look_up.png`,
    `5110-ffatest_procedural_look_down.png`,
    `6535-ffatest_procedural_moved.png`,
    `337-ffatest_procedural_restored.png`.
- Default-mode isolation: `ffatest_luau_motion_default_mode_v1`, run
  `20261222_063056`, pinned generation 1486, PASS 9/9 with zero
  `motion.policy.activated`, `motion.policy.cleared`, `motion.movement.sample`,
  `camera.policy.applied`, `anim.script.pose_applied`,
  `anim.procedural.pose`, `anim.procedural.ragdoll` or crash events.
- Human Gate 2 visual review remains pending and is not claimed.

# Decision record

Problem and observed evidence: ffatest could only select existing clips
through Luau; creators could not author neutral poses, look tracking, planted
feet or look-driven ragdoll body motion. Early procedural runs exposed
world-unit vs metre mismatches (avatar leg reach 1.55-1.70 units = 0.78-0.85 m),
non-uniform rig scale breaking world-space quaternion conjugation, stale-root
sampling, rigid-leg lift overshoot, pre-correction slip sampling, remote LOD
stride drift, and ragdoll torso/ancestor writeback changing the leg parent
frame.

Options considered:

- Chosen: extend the existing validated `MotionPolicy` and single pose owner
  with `animation.procedural`, keep C++ as raycast/IK/physics owner, solve
  absolute pose-local leg rotations against the script torso look frame, and
  preserve leg world transforms through ragdoll writeback.
- Rejected because duplicate-authority engines or client-side script physics
  would duplicate authority and collision; clip-only selection cannot express
  planted feet or look-driven procedural bends; scaling avatars or movement to
  1 unit/m would change unrelated gameplay/collision; mutating
  `aimbody.json` or `config/movement/movement-ffatest.json` would not be
  creator-editable or restore safely; leaving ragdoll torso writeback to drag
  child legs would break planted contacts.

Why this option: it reuses the existing server-validated policy replication,
final pose owner and ragdoll physics owner, gives Luau full control of
authored values while keeping collision/raycast math native, and keeps other
modes untouched when no policy is active.

Falsifiable check: on pinned generation 1486, run 20261222_062818 passes
14/14 with zero foot violations and measured look/foot/ragdoll ranges, and
pinned default-mode run 20261222_063056 passes 9/9 with zero policy/procedural
events.
