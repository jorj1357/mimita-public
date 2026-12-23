# Luau-authored player and NPC movement, camera FOV and animation composition

- Task ID: lua-motion-impl
- Session ID: ses_d6506ad8effeKykIDkvIk2MCJq
- Owner: lua-motion-impl
- Issue: `issue-f7861e3563d0`
- Status: source implemented; runtime-proven on generation 1465; human visual
  review (Gate 2) pending and not claimed.

## Summary

Implemented a shared server-validated Luau motion policy for players and NPCs
and proved it live in `My Creations > ffatest` on game-DLL generation 1465:

- `src/motion/motion-policy.{h,cpp}` owns one validated `MotionPolicy` revision
  (movement, camera, animation) and replicates it via `PACKET_LUAU_SNAPSHOT`
  kind 4. Movement overlay is consumed by the existing shared movement kernel
  and client/NPC/server callers; collision and deterministic integration stay
  in the shared engine.
- `motion.set_policy` / `motion.clear_policy` are exposed in the Luau host,
  capability registry, API stub and API reference. Policy validation,
  activation, rejection, sampling and cleanup emit bounded structured events.
- Camera FOV policy is applied by `engine-tick-camera.cpp` over `CamConfig`
  without mutating saved settings, with precedence over mode/actor preset FOV
  and restoration on clear/reset.
- Animation policy is composed inside the existing
  `Player::updateProceduralAnimation` pose owner with scripted state clips,
  actor-space part-mask layers, per-actor transition blends and bounded
  `anim.script.*` diagnostics.
- The ffatest template script owns the slower CS-style movement profile,
  editable FOV and distinct idle/walk/strafe/crouch/jump/land clips plus a
  full-weight arms layer; the template mode/actor preset no longer contains
  competing `movement_preset` or forced FOV settings.

## Pre-existing / unrelated changes

Exact `git status --short` at completion included unrelated or generated entries
not created or modified by this task: `config/movement/movement-ffatest.json`,
`config/analytics.json`, `config/hot-reload/packet-ledger.json`,
`docs/issues/README.md`,
`docs/issues/capability/20261219-luau-authored-animation-composition-and-live-pos-issue-aba1be512746.md`,
`docs/issues/feature/20261221-implement-luau-authored-headshot-ffa-from-review-issue-66dded389b23.md`,
and the `devscripts/blender-ai` submodule. They were left untouched. The
local `%LOCALAPPDATA%/Mimita/WorldProjects/ffatest/working` project was backed
up to `ffatest/luau-motion-backup-20261221-185224` before migration and its
script was restored to the template hash after proof.

## Requested behavior

Creators can edit movement, camera FOV and animation policy in Luau for both
players and NPCs; saving a valid script updates the running creation without a
C++ rebuild; invalid edits retain the prior revision; exiting restores the
previous camera/movement/animation behavior; other modes keep legacy defaults.
The ffatest creation demonstrates slower Counter Strike style movement and
distinct stable animations using the existing boy/girl body GLBs/rigs.

# Decision record

## Change: One validated motion policy owner with runtime proof on generation 1465

- Problem and observed evidence: before this change ffatest selected movement
  through `config/movement/movement-ffatest.json` and forced FOV through the
  actor preset, while animation had no creator-editable policy for players and
  NPCs. Source implementation was complete but unproven; an earlier proof run
  (`20261222_000542`) also showed the server crouch cap applied while client
  prediction stayed at 6.5 m/s because `simulate-tick.cpp` omitted
  `frame.crouchHeld` from `InputState`. Fixing that field and rebuilding gave
  run `20261222_000958` on generation 1465.
- Options considered:
  1. Let scripts decide client-side physics or pose directly - rejected because
     client authority and prediction would diverge and it would create a second
     pose writer violating `R-ANIM-LUA-01`.
  2. Mutate `config/movement/movement-ffatest.json` at runtime - rejected
     because it is not creator-editable in-project policy and does not restore
     safely on exit.
  3. Expand `MovementConfig` fields - rejected because the header fan-out is
     large and the crouch cap can be applied inside the shared movement kernel.
  4. Use one server-validated policy revision replicated to clients, consumed
     by the existing movement kernel, camera owner and pose owner - chosen.
- Why this option: it keeps one authority and one owner per quantity, preserves
  legacy modes and saved settings, makes ffatest editable without rebuilds, and
  gives bounded proof events at each owner.
- Falsifiable check: on generation 1465, run `20261222_000958` passes 17/17:
  live script save changes rev 1 (6.5 m/s, FOV 95) to rev 2 (12.0 m/s, FOV
  110, edited idle/walk clips) without a rebuild; compile-error and
  `ground_speed=999` saves are rejected while retaining rev 2; restoring the
  template activates rev 3 and exit emits `camera.policy.restored`
  (95 -> 100). Run `20261222_001116` passes 7/7 with zero motion/camera/anim
  policy events in the default-mode scenario.
- Rollback: revert the changed source/config/docs files listed below and the
  new `src/motion/` directory; template `movement_preset`/FOV settings can be
  restored from git history if rolling ffatest back to the previous JSON preset.

## Specification alignment

- Current specifications: `docs/specs/movement/luau-player-npc-motion.md`,
  `docs/specs/gamemodes/headshot-ffa-luau.md`,
  `docs/specs/mods/luau-api-reference.md`.
- Requirements: `R-LUA-MOTION-01..04`, `R-HEADSHOT-08..10`.
- Follows the specs because movement/collision/integration remain in the shared
  kernel, camera uses the existing camera owner, pose uses the existing fixed-
  tick `Player::updateProceduralAnimation` owner, policies are validated and
  scoped, and cleanup/default-mode preservation are proven.
- Remaining gaps are recorded in the motion spec: Gate 2 human visual review
  and clip coverage on non-ffatest avatars.

## Exact implementation changes

- `src/motion/motion-policy.h/.cpp`: new validated policy model, effective
  movement overlay/crouch cap, camera FOV helpers, animation snapshot helpers,
  replication JSON parse/serialize and bounded movement sampling events.
- `src/luau/luau-script-host.cpp`: registers `api_motion_set_policy` /
  `api_motion_clear_policy`, server-context gating, thread binding, failure and
  runtime-close cleanup.
- `src/engine/engine-tick-camera.cpp`: applies effective policy FOV/aim
  transition and emits `camera.policy.applied` / `camera.policy.restored`.
- `src/entities/player-animation.cpp`: selects scripted state clips, composes
  weighted part-mask layers in actor space with transition blends from the last
  composed pose, and emits `anim.script.pose_applied` / rejected reasons.
- `src/network/multiplayer-tick.cpp`, `src/network/server-gamemode.cpp`: client
  accept/apply and server snapshot send/broadcast for snapshot kind 4.
- `src/network/community-match-client.cpp`: clears client motion policy on
  match reset.
- `src/physics/movement/movement-conversion.cpp`, `src/physics/physics-mini.cpp`,
  `src/physics/movement/movement-step.cpp`, `src/network/server-players.cpp`,
  `src/sim/simulate-tick.cpp`: shared movement overlay/crouch consumers and
  local crouch input propagation.
- `config/luau/capabilities.json`, `config/luau/mimita-api.luau`,
  `docs/specs/mods/luau-api-reference.md`: capability/API registration and docs.
- `config/world-projects/templates/ffatest/{scripts/main.luau,mode.json,template.json}`,
  `config/actor-presets/ffatest.json`: ffatest migration to `motion.set_policy`,
  removal of competing movement/FOV preset settings.
- `devscripts/scenarios/ffatest_luau_motion_v1.json`,
  `devscripts/scenarios/ffatest_luau_motion_default_mode_v1.json`: proof
  scenarios.
- `docs/specs/movement/luau-player-npc-motion.md`,
  `docs/specs/gamemodes/headshot-ffa-luau.md`: target spec, capability matrix,
  runtime proof ledger and decision records.

## Changed files and reverse steps

| File | Before | After | Why | Reverse |
|---|---|---|---|---|
| `src/motion/motion-policy.h/.cpp` | absent | new policy owner | shared validated policy | remove new directory |
| `src/luau/luau-script-host.cpp` | no motion API | motion API and cleanup | Luau authoring | `git checkout -- src/luau/luau-script-host.cpp` |
| `src/engine/engine-tick-camera.cpp` | preset FOV only | policy FOV and restore | camera policy | `git checkout -- src/engine/engine-tick-camera.cpp` |
| `src/entities/player-animation.cpp` | procedural/legacy only | scripted states/layers/blends | animation policy | `git checkout -- src/entities/player-animation.cpp` |
| `src/network/{multiplayer-tick.cpp,server-gamemode.cpp,community-match-client.cpp,server-players.cpp}` | no motion replication/overlay | snapshot kind 4 and cleanup | shared client/server policy | checkout those paths |
| `src/physics/{physics-mini.cpp,movement/movement-conversion.cpp,movement/movement-step.cpp}`, `src/sim/simulate-tick.cpp` | legacy movement config | policy overlay/crouch cap/crouch input | shared simulation consumers | checkout those paths |
| `config/luau/{capabilities.json,mimita-api.luau}`, `docs/specs/mods/luau-api-reference.md` | no motion capability | documented API | capability registry/docs | checkout those paths |
| `config/world-projects/templates/ffatest/*`, `config/actor-presets/ffatest.json` | preset movement/FOV | Luau script policy | creator-editable ffatest | checkout those paths |
| `devscripts/scenarios/ffatest_luau_motion*_v1.json` | absent | proof scenarios | reproducible runtime proof | remove new files |
| `docs/specs/movement/luau-player-npc-motion.md`, `docs/specs/gamemodes/headshot-ffa-luau.md` | spec/handoff docs | runtime proof and decisions | durable record | revert docs edits |

## Contract / ABI and state changes

- Added `PACKET_LUAU_SNAPSHOT` kind 4
  (`LuauMotionPolicy::kLuauMotionSnapshotKind`) carrying canonical policy JSON
  and revision; no persisted schema migration. `MovementConfig` layout is
  unchanged. Policy clears on runtime close/match reset/script failure.

## Validation and runtime evidence

- `python devscripts/luau-api-docs.py` passed (172 entries).
- `python devscripts/check-reference-coverage.py` passed.
- `python devscripts/packet_registry_codegen.py --check` passed.
- Build: generation 1465, attempt
  `game-dll-20261222T000901883904Z-a9952b`, request
  `build-request-1255babb296d`, postmortem
  `.dev/build-timings/game-dll-20261222T000901883904Z-a9952b.json`, DLL
  `build/game/generation-1465/game-g1465.dll`, SHA-256
  `a23bc518a80970dd18234fcd2808c0b79517e008896d86d90457dfc1c0a6894a`.
- Main run: `devscripts/scenarios/ffatest_luau_motion_v1.json` **PASS 17/17**
  on run `20261222_000958`; journals
  `logs/2026-12-22/20261222_000958/client-01/events.jsonl` and
  `logs/2026-12-22/20261222_000958/server-01/events.jsonl`; output
  `logs/2026-12-22/20261222_000958/scenario-results/`; evidence
  `evidence-83784260e84e` (proven).
- Default-mode run: `devscripts/scenarios/ffatest_luau_motion_default_mode_v1.json`
  **PASS 7/7** on run `20261222_001116` on the same DLL; zero policy/movement/
  camera/anim events and zero crashes.
- Script hashes: template/restored
  `5efb2c8a0e799656277b2e9d0287eb6e01860629beb9cbac607350bab9670554`;
  live edit rev 2
  `ac86c3551956f5eb2c4fed9950c503a8311d8adaaaeb31afc9f40483bd278f6c`.
  Working script hash verified equal to template after restore.
- Coordination: evidence `evidence-83784260e84e`; verified task proofs
  `task-proof-32f6233b997d` (policy), `task-proof-c1caa5f8aa60` (camera),
  `task-proof-a34e3d60097c` (animation), `task-proof-5f6d22aecb62` (creation),
  `task-proof-b0da77cc9a80` (proof); audit exemption
  `task-proof-3084e55686cb`. Gate 2 human visual review remains pending.

## Measured evidence

- Policy revisions: rev 1 `source` 6.5 m/s, base FOV 95; rev 2 12.0 m/s, base
  FOV 110, idle `mimita_sizing_6_idle_005`, walk/strafe_left
  `mimita_sizing_6_walk20261018`; rev 3 restored 6.5/95.
- Player speeds (post-teleport, non-zero input): client max 6.507 m/s rev 1,
  12.019 m/s rev 2; server max 6.411 m/s rev 1, 11.767 m/s rev 2. Crouch cap
  settled client 3.000 m/s, server 2.870 m/s (`crouch_speed=3.0`).
- NPC server samples: rev 1 post-tick-1000 n=35 p50 4.79 m/s; rev 2 n=180
  p50 7.10 m/s; rev 3 n=37 p50 3.53 m/s (outliers include combat/collision
  impulses).
- Prediction: 60 one-second `local.reconcile` windows; 0 hard corrections;
  17 soft corrections all in 3 teleport/respawn-boundary windows (max 6.895 m
  at spawn/teleport); 36 clean post-teleport windows had `corrections=0` and
  `max_correction_error_m=0.0`.
- Camera: `camera.policy.applied` 95 -> 110 -> 95; exit emitted
  `motion.policy.client_cleared reason=match_reset` and
  `camera.policy.restored previous_fov=95.0 restored_fov=100.0`.
- Animation: 3251 `anim.script.pose_applied` events across 16 actors and 3
  revisions, zero non-finite poses; states walk 1457, strafe_left 516,
  strafe_right 515, fall 439, jump 197, idle 109, crouch_walk 8, run 5, land 5;
  2186 transitions; boy rig `abusiveboy` (local + NPCs) with arms layer
  `mimita_sizing_6_defend` weight 1.0 on `["leftArm","rightArm"]`, girl GLB
  rigs (`girllargev2/v3`, `demongirlv2`) on NPC/contact actors. Rejections:
  `layer_clip_missing` 12 (`demongirlv2`), `clip_missing_on_rig` 10
  (`monsterbrute`, remote/empty avatars) fell back safely.
- Performance: `PlayerAnimation` 16750 calls, 905.8 ms total, avg 0.054 ms,
  max 4.97 ms; `EngineTick::Simulate` 2580 calls, 931 ms total, avg 0.361 ms,
  max 3.53 ms; client avg frame ~2.05 ms; server physics advance kinematics avg
  ~0.155 ms. No crash or policy-related stall.
- Screenshots: `logs/2026-12-22/20261222_000958/client-01/screenshots/`
  (`6265-ffatest_motion_airborne.png`,
  `7007-ffatest_motion_before_edit.png`,
  `9339-ffatest_motion_after_edit.png`,
  `333-ffatest_motion_restored.png`).
- Exploratory run `20261222_001417` attempted to switch the local avatar to
  `abusivegirl3`; it was inconclusive because the ffatest local role forces
  `abusiveboy`, so the wait timed out. No source change; girl-rig proof comes
  from replicated NPC/map actors in run `20261222_000958`. The exploratory
  scenario file was removed and the working script remained at template hash.

## Regression review

No confirmed regression; legacy default-mode scenario passed 7/7 with zero
motion-policy events. Existing ffatest creation behavior remains owned by the
ffatest spec. The pre-existing dirty `config/movement/movement-ffatest.json` was
preserved untouched.

## Human acceptance

**Not performed.** Gate 2 human visual review of motion, FOV transitions, clip
transitions, blends and arm layers is still required before the issue can be
closed or visual acceptance claimed. Automated scenario pass, screenshots and
metrics are technical evidence only.
