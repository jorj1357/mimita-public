# Independent camera-follow arm and head presentation (physical animation mode)

- Session: arm-presentation
- Issue: `issue-03b31bc765b6`
- Context: `ctx-20517c55600e`
- Rule: `R-ARM-AIM-02`
- Status: Implemented and runtime-proven on generation 1603 (source-identical to generation 1600). Human visual acceptance is not claimed.

# Decision record

- Problem and observed evidence. Walking clips made arms and head look aimed down. The normal animation path hardcoded `cameraPoseWeight = 0.99f` in `src/entities/player-animation.cpp` and the physical/hybrid ragdoll captured the clip pose and re-centered limbs on the torso-relative clip pose (`captureAimTargets`, `applyHybridSprings`, `stabilizeHybridArms`, `clampAimRanges`). No editable per-part pitch/yaw weights existed, and `animation.procedural.look` could only run in full-pose replacement mode.
- Alternatives considered and rejected. (1) Edit the walking JSON: rejected because it changes one asset for every clip use and cannot separate look-following from locomotion. (2) Add a second animation system: rejected because `R-ANIM-LUA-01` requires one pose owner and a second writer would duplicate arms/head state. (3) Keep hardcoded weights and only tune JSON limb gains: rejected because the absolute arm/head solver ignores those gains for normal locomotion. (4) Reuse existing `AimBodyConfig`, the single `Player::updateProceduralAnimation` pose composer, existing Luau motion policy and the existing `RagdollModeSystem`; chosen.
- Chosen option. Added hot-reloadable `presentation` rules per part (`leftArm`, `rightArm`, `head`) in `config/aimbody.json` with `pitch_weight`, `yaw_weight`, `locomotion_weight`, pitch/yaw limits and `blend_seconds`. The compositor replaces locomotion orientation for a selected part proportionally to `locomotion_weight` with existing damped follow, preserving joint pivots. In physical/hybrid mode the ragdoll composes the weighted camera-look target directly, skips clip re-centering for independent parts, and writes the final visible node in the resolved skeleton parent frame while keeping the visual pivot fixed.
- Why. It keeps one configuration owner, one pose composer and one ragdoll owner, lets walking/running/jumping continue normally, makes arm/head look weights editable without a rebuild, and gives per-part evidence for requested vs applied orientation.
- Falsifiable check. Pinned isolated run `20261226_035451` on generation 1603 passes all 4 scenario assertions (`anim.presentation.applied`, `anim.presentation.physical`, `AIMBODY_LIVE_SAMPLE`, no `process.crash`) and records neutral/walk/run/jump/fall states, look pitches from -19.77° to 39.77°, independent weights 1.0, and pivot error ≤ 0.00052 m. A full-weight part still failing to follow the weighted camera target, a pivot moving more than 0.001 m, or the walking clip reintroducing arm/head sway would falsify the rule.
- Specification: `docs/specs/animations/animations.md` (`R-ARM-AIM-02`, Decision log 2026-12-26). Also documented in `docs/specs/mods/luau-api-reference.md` and `docs/specs/movement/luau-player-npc-motion.md` for `animation.procedural.mode = "layer"`.

# Changes

- `config/aimbody.json`: added `presentation` rules for left/right arm and head (`enabled: true`, pitch/yaw weights 1.0, locomotion weight 1.0, 90° limits, 0.15 s blend).
- `src/entities/aimbody-config.h/.cpp`: parse, save and expose per-part presentation rules with bounded validation.
- `src/entities/player-animation.cpp`: compose configurable per-part camera look with pitch/yaw weights, limits and locomotion replacement; smooth with existing per-actor follow state; preserve pivots; emit bounded `anim.presentation.applied` with camera forward, active clip/state, requested/applied quaternions, angular error and pivot delta.
- `src/motion/motion-policy.h/.cpp`: added `animation.procedural.mode` (`replace` default, `layer`) and `parts` mask; layer mode applies neutral/look only to selected parts over normal clips; payload/activation events include mode and parts.
- `src/ragdoll/ragdoll-mode.h/.cpp`: independent presentation parts use weighted camera-look target rather than clip-relative target; hybrid/post-physics stabilization no longer re-centers them on the clip pose; sync writes the visible node in the resolved parent frame while preserving the visual pivot; added compact bounded `anim.presentation.physical` evidence with camera orientation, active animation state, requested/applied quaternions, error and pivot error.
- `devscripts/scenarios/arm_presentation_physical_v1.json`: isolated ground-mode scenario for neutral forward, look up/down, walking, jumping and look transitions.
- Specs/docs updated as listed above.

# Evidence

- Build: approved root dev-loop request `build-request-c694627722f6`, attempt `game-dll-20261226T035335122377Z-3d2f59`, published generation **1603** (`build/game/generation-1603/game-g1603.dll`), compile 10.7 s, link 1.5 s. Source is identical to generation 1600 (`build-request-530d4c2c8aba`). Postmortem: `.dev/build-timings/game-dll-20261226T035335122377Z-3d2f59.json` (why field missing; noted as build-friction follow-up).
- Runtime: `python devscripts/dev-loop.py --scenario-file devscripts/scenarios/arm_presentation_physical_v1.json` isolated run **`20261226_035451`**, pinned generation 1603, verdict PASS, assertions 4/4. Result: `logs/2026-12-26/20261226_035451/scenario-results/arm_presentation_physical_v1-scenario-arm_presentation_physical_v1-54b3438d.json`. Client journal: `logs/2026-12-26/20261226_035451/client-01/events.jsonl`.
- Journal evidence (local actor `RL TEST: arm_presentation_physi`, mode `physical`):
  - 211 `anim.presentation.applied` samples and 71 `anim.presentation.physical` samples; `AIMBODY_LIVE_SAMPLE` also present.
  - Active clips/states observed: idle 145, walk 21, run 32, jump 3, fall 10 (presentation); physical event covered idle 49, walk 8, run 13, fall 1 with active clip names `mimita_sizing_6_idle_003`, `mimita_sizing_6_walk`, `mimita_sizing_6_sprint_001`, `mimita_sizing_6_falling_001`; jump clip `mimita_sizing_6_jump_002` observed in the presentation samples.
  - Camera look pitch range `-19.77° .. 39.77°`, camera forward Z range `-0.338 .. 0.64`, proving look up/down and neutral forward were exercised.
  - Physical requested-vs-applied angular error by state (degrees, mean): idle head 9.81 / leftArm 7.36 / rightArm 8.69; walk 22.71 / 28.58 / 18.58; run 47.12 / 35.18 / 30.91; fall 28.67 / 28.24 / 32.84. Idle steady (tick >= 700) mean: head 11.88, leftArm 7.26, rightArm 8.72. These include transition lag; the configuration exposes `blend_seconds` for tuning.
  - Shoulder/neck attachment: presentation `pivot_delta_m` max `0.0`; physical `node_pivot_error_m` max `0.000516 m` (≤ 0.001 m); independent true for all 213 part samples; weight 1.0 throughout.
  - Requested/applied quaternions, camera orientation and active animation state are present in every `anim.presentation.physical` sample; see journal event `anim.presentation.physical`.
- Shared-build repairs required to unblock the shared tree (not feature edits; recorded for owners): `resident-state-module.h` forward declarations, `world.h` Mesh include, `player.h` nlohmann/json include, `server-gamemode.h` packet-gamemode include, `destructible-geometry.h` Vertex include, `engine-tick-net.cpp` DuelManager forward declaration, `player-render.cpp` avatar.h include order, `main-menu-command-module.cpp` weapon-viewmodel include, `map_loader.h`/`streamed-world-layer.h` map-mesh-types includes. Packet ledger regenerated.
- Temporary test configurations were restored after proof: `config/aimbody.json` mode back to `default`, `config/gamemodes/funcounterstrike.json` body_mode back to `hybrid`.

# Visual acceptance and open gaps

- Runtime evidence proves camera/requested/applied/active-state values, angular errors, state coverage and pivot bounds from `events.jsonl`. It does not prove the final look is visually pleasing; human visual acceptance of neutral forward, look up/down, walking, jumping and transitions remains open.
- `AIMBODY_LIVE_SAMPLE` remains truncated by the existing journal size limit; the new compact `anim.presentation.physical` event is the bounded physical-mode evidence.
- `anim.presentation.applied` is the pre-physics animation sample; in physical mode use `anim.presentation.physical` for final applied orientation.
