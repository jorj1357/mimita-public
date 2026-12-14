# NPC tuning inventory and migration ledger

Status: legacy implementation inventory for the Luau-owned policy contract in
`docs/specs/npc-behavior/npc-behavior.md`.
Purpose: track which NPC policy values and branches still live in native code,
the target Luau owner, and the migration state. This is a migration ledger, not
permission for NPC decision logic to remain in C++.

Rules:

- **Luau owns policy and its decision values.** Existing JSON and C++ readers
  are compatibility/migration state. The destination is the live Luau policy
  and profile data model defined by the NPC behavior spec.
- Physical simulation values (acceleration, gravity, friction, collision sizes)
  remain with the shared movement/actor physics owners. They are mechanics, not
  NPC choices.
- Preserve authored JSONC while these legacy files remain supported; do not add
  a parallel source of truth during migration.

Status values:

- `migrate` — currently consumed by C++; move the policy choice and its value
  into live Luau.
- `already-config` — the number exists in configuration, but Luau must become
  its policy consumer.
- `phase-2` — pending migration; it is not exempt from the Luau ownership rule.
- `native-mechanics` — shared physical simulation/actor mechanics, not an NPC
  behavior decision.
- `structural` — not a tuning value; exempt from the gate.

## 1. Skill-tier values

Source: `src/npc/npc-behavior.cpp` `applySkillTier`.
Destination: Luau-authored skill-tier data composed by the active archetype
module. The JSON location below is only the current migration source.

| Field | Units | Default source | Status |
|---|---|---|---|
| `aim_error_deg` | degrees | elite 0.06; ultra 0.02 | migrate |
| `reaction_delay` | seconds | elite 0.01; ultra 0.20 | migrate |
| `fire_cadence_multiplier` | multiplier | elite 1.35; ultra 1.5 | migrate |
| `fire_interval_ticks` | 60 Hz ticks | ultra 3 | migrate |
| `aggression` | 0–1 | elite 1.0 | migrate |
| `preferred_range` | metres | elite 6.0 | migrate |
| `turn_speed_deg_per_sec` | deg/s | elite 1800; ultra 2200 | migrate |
| `aim_lead_seconds` | seconds | elite 0.10 | migrate |
| `prediction_seconds` | seconds | elite 0.04 | migrate |
| `prediction_error_meters` | metres | elite 0.02 | migrate |
| `target_stickiness` | 0–1 | elite 0.85 | migrate |
| `target_switch_threshold` | score margin | elite 0.05 | migrate |
| `low_health_target_bias` | weight | elite 0.35 | migrate |
| `threat_bias` | weight | elite 0.9 | migrate |
| `distance_target_bias` | weight | elite 0.7 | migrate |
| `weapon_range_bias` | weight | elite 0.5 | migrate |
| `weapon_damage_bias` | weight | elite 1.0 | migrate |
| `weapon_safety_bias` | weight | elite 0.05 | migrate |
| `weapon_switch_threshold` | score margin | elite 0.01; ultra 0.0 | migrate |
| `pursuit_mode` | enum string | elite `persistent` | migrate |
| `continue_through_cover` | bool | true | migrate |
| `pursue_last_known_position` | bool | true | migrate |
| `pursuit_search_ticks` | 60 Hz ticks | elite 900 | migrate |
| `after_reaching_last_known` | enum string | elite `continue_pursuit` | migrate |
| `information_mode` | enum string | `memory` | migrate |
| `radar_memory_mode` | enum string | `normal` | migrate |
| `radar_memory_ticks` | 60 Hz ticks | 1800 | migrate |
| `remembered_path_points` | count | elite 32 | migrate |
| `continue_predicted_path` | bool | true | migrate |
| `repath_interval_seconds` | seconds | elite 0.35 | migrate |
| `goal_move_threshold_meters` | metres | elite 1.25 | migrate |
| `movement_commitment.enabled` | bool | true | migrate |
| `movement_commitment.direction_commit_seconds` | seconds | elite 2.5 | migrate |
| `movement_commitment.progress_check_seconds` | seconds | elite 0.5 | migrate |
| `movement_commitment.minimum_progress_meters` | metres | elite 0.5 | migrate |
| `movement_commitment.candidate_distance_meters` | metres | elite 24.0 | migrate |
| `movement_commitment.allow_reverse` | bool | false | migrate |
| `movement_commitment.avoid_recent_path` | bool | true | migrate |
| `movement_commitment.recent_path_avoid_radius` | metres | elite 4.0 | migrate |
| `movement_commitment.visible_enemy_allows_combat_movement` | bool | true; ultra false | migrate |
| `movement_commitment.forward_bias` | weight | elite 1.0 | migrate |
| `movement_commitment.target_progress_bias` | weight | elite 8.0; ultra 12.0 | migrate |
| `movement_commitment.open_distance_bias` | weight | elite 4.0; ultra 2.0 | migrate |
| `movement_commitment.reverse_penalty` | weight | elite 10.0; ultra 12.0 | migrate |
| `travel_target_distance_meters` | metres | elite 80.0 | migrate |
| `travel_target_reached_meters` | metres | elite 3.0 | migrate |
| `focus_enabled` | bool | elite true | migrate |
| `focus_mode` | enum string | `hostile_team` | migrate |
| `swarm` | bool | elite true | migrate |
| `cohesion` | 0–1 | elite 0.5 | migrate |
| `spread_radius_meters` | metres | elite 5.0 | migrate |
| `approach_style` | enum string | elite `arc` | migrate |
| `max_attackers_per_target` | count | elite 16 | migrate |
| `rally_distance_meters` | metres | elite 7.0 | migrate |
| `focus_reacquire_seconds` | seconds | elite 1.5 | migrate |
| `slot_stickiness` | 0–1 | elite 0.95 | migrate |
| `navigation_backend` | enum string | elite `recast` | migrate |
| `weapon_cycle` | ordered IDs | elite cycle | migrate |
| `weapon_visit_shots` | map ID→count | elite map | migrate |
| `weapon_visit_jitter_shots` | count | 0 | migrate |
| `weapon_switch_delay_min` | seconds | elite 0.02 | migrate |
| `weapon_switch_delay_max` | seconds | elite 0.10; ultra 0.04 | migrate |
| `weapon_cycle_include_melee` | bool | true | migrate |
| `dash_chance` | chance | ultra 1.0 | migrate |
| `dash_cooldown_ticks` | 60 Hz ticks | ultra 3 | migrate |
| `shared_enemy_knowledge` | bool | ultra true | migrate |
| `enemy_positions_through_walls` | bool | ultra true | migrate |
| `direct_rush` | bool | ultra true | migrate |
| `dash_to_target` | bool | ultra true | migrate |
| `stuck_recovery` | bool | ultra true | migrate |
| `pacing_penalty` | bool | ultra true | migrate |
| `symmetric_awareness` | bool | ultra true | migrate |
| `awareness_radius_m` | metres | ultra 50.0 | migrate |
| `fastest_kill_weapon` | bool | ultra true | migrate |

## 2. Movement techniques

Source: `src/npc/npc.cpp`, `src/npc/npc-traversal.cpp`,
`src/npc/npc-combat.cpp`, `src/npc/npc-navigator.cpp`.
Destination: reusable live Luau technique modules and Luau-authored parameters.
`techniques.*` in profile JSON and `config/npc-difficulty.json` are migration
inputs only. Shared movement physics parameters remain in movement config.

### Dash

| Field | Units | Current source | Starting default | Status |
|---|---|---|---|---|
| `dash.enabled` | bool | implied by movement config | true | migrate |
| `dash.optional_chance` | chance | `shouldDash` branch values + `dash_chance` | 0.15 | migrate |
| `dash.optional_cooldown_seconds` | seconds | `dashCooldown` formula | 6.0 | migrate |
| `dash.ability_cooldown_max_seconds` | seconds | `0.80f` | 0.80 | migrate |
| `dash.ability_cooldown_min_seconds` | seconds | difficulty formula | 0.18 | migrate |
| `dash.min_distance_m` | metres | `distance > 10.0f` | 10.0 | migrate |
| `dash.close_range_m` | metres | `distance < 8.0f` | 8.0 | migrate |
| `dash.low_health_fraction` | 0–1 | `healthFraction < 0.35f` | 0.35 | migrate |
| `dash.low_health_chance` | chance | `0.7f` | 0.7 | migrate |
| `dash.close_range_chance` | chance | `0.6f` | 0.6 | migrate |
| `dash.target_visible_base` | chance | `0.15f` | 0.15 | migrate |
| `dash.target_visible_scale` | chance | `0.25f` | 0.25 | migrate |
| `dash.default_base` | chance | `0.05f` | 0.05 | migrate |
| `dash.default_scale` | chance | `0.15f` | 0.15 | migrate |

### Bunny-hop

| Field | Units | Current source | Starting default | Status |
|---|---|---|---|---|
| `bhop.enabled` | bool | `npc.behavior.skillTier` gate | true | migrate |
| `bhop.start_chance_per_tick` | chance/tick | `0.03f` | 0.02 | migrate |
| `bhop.hold_ticks_min` | 60 Hz ticks | elite 45; ultra 75 | 45 | migrate |
| `bhop.hold_ticks_max` | 60 Hz ticks | `+ random * 75` | 120 | migrate |
| `bhop.requires_no_target` | bool | implicit | true | migrate |
| `bhop.requires_live_route` | bool | implicit | true | migrate |

### Air strafe

| Field | Units | Current source | Starting default | Status |
|---|---|---|---|---|
| `air_strafe.enabled` | bool | `behavior.active && !touchFloor` | true | migrate |
| `air_strafe.strength` | 0–1 blend | `0.6f` | 0.6 | migrate |
| `air_strafe.frequency_rad_per_sec` | rad/s | `12.0f` | 12.0 | migrate |
| `air_strafe.min_air_seconds` | seconds | implicit | 0.1 | migrate |

### Slope launch

| Field | Units | Current source | Starting default | Status |
|---|---|---|---|---|
| `slope_launch.enabled` | bool | `navMovement->dashEnabled` | true | migrate |
| `slope_launch.min_speed` | m/s | `6.0f` | 6.0 | migrate |
| `slope_launch.min_normal_z` | dot | `0.08f` | 0.08 | migrate |
| `slope_launch.max_normal_z` | dot | `0.996f` | 0.996 | migrate |
| `slope_launch.min_up_dot` | dot | `0.5f` | 0.5 | migrate |
| `slope_launch.dash_on_ramp` | bool | implicit | true | migrate |
| `slope_launch.dash_cooldown_seconds` | seconds | implicit | 4.0 | migrate |
| `slope_launch.probe_distance_m` | metres | `0.9f` | 0.9 | migrate |
| `slope_launch.probe_height_offset_m` | metres | `0.35f` | 0.35 | migrate |

### Down-dash

| Field | Units | Current source | Starting default | Status |
|---|---|---|---|---|
| `down_dash.enabled` | bool | `downDashEnabled` | true | migrate |
| `down_dash.chance` | chance | `0.8f * downDashChance` | 0.8 | migrate |
| `down_dash.cooldown_seconds` | seconds | `0.80 - difficulty * 0.50` | 0.3–0.8 | migrate |
| `down_dash.min_target_height_m` | metres | `targetHeight > 3.0f` | 3.0 | migrate |
| `down_dash.slope_only` | bool | new rule | true | migrate |
| `down_dash.slope_chain` | bool | Drop traversal | true | migrate |

### Rocket jump

| Field | Units | Current source | Starting default | Status |
|---|---|---|---|---|
| `rocket_jump.enabled` | bool | `npcCanRocketJump` | true | migrate |
| `rocket_jump.min_health` | HP | `45` | 45 (ultra 65) | migrate |
| `rocket_jump.cooldown_seconds` | seconds | `3.0f` | 3.0 | migrate |
| `rocket_jump.optional_chance` | chance per eligible ground tick | new rule | 0.0 (ultra 0.02) | migrate |
| `rocket_jump.required_rise_m` | metres | climb reach | 5.0 | migrate |

The optional move also requires a rocket-family weapon with ammo in the role
loadout. `elite_npc` uses `config/weaponsets.json` `elite_arsenal`; a
non-rocket loadout makes the move unreachable by design.

### Traversal

| Field | Units | Current source | Starting default | Status |
|---|---|---|---|---|
| `traversal.arrive_xz_m` | metres | `kArriveXZ = 1.1f` | 1.1 | migrate |
| `traversal.arrive_z_m` | metres | `kArriveZ = 1.4f` | 1.4 | migrate |
| `traversal.retarget_distance_m` | metres | `kRetargetDist = 1.6f` | 1.6 | migrate |
| `traversal.step_up_m` | metres | `kStepUp = 0.25f` | 0.25 | migrate |
| `traversal.drop_threshold_m` | metres | `kDropThreshold = 2.0f` | 2.0 | migrate |
| `traversal.walkable_slope` | ratio | `kWalkableSlope = 0.75f` | 0.75 | migrate |
| `traversal.jump_takeoff_distance_m` | metres | `kJumpTakeoffDist = 3.0f` | 3.0 | migrate |
| `traversal.dash_min_distance_m` | metres | `kDashMinDistance = 8.0f` | 8.0 | migrate |
| `traversal.stuck_ticks` | 60 Hz ticks | `kTraversalStuckTicks = 75` | 75 | migrate |
| `traversal.timeout_ticks` | 60 Hz ticks | `kTraversalTimeoutTicks = 360` | 360 | migrate |
| `traversal.progress_epsilon_m` | metres | `0.02f` | 0.02 | migrate |
| `traversal.fail_cooldown_seconds` | seconds | `kFailCooldown = 0.7f` | 0.7 | migrate |
| `traversal.dash_ban_seconds` | seconds | `kDashBanSeconds = 1.5f` | 1.5 | migrate |
| `traversal.dash_jump_extra_rise_m` | metres | `kDashJumpExtraRise = 2.5f` | 2.5 | migrate |

### Navigation

| Field | Units | Current source | Starting default | Status |
|---|---|---|---|---|
| `navigation.goal_arrival_vertical_m` | metres | new rule | 2.0 | migrate |
| `navigation.level_mismatch_m` | metres | new rule | 2.0 | migrate |
| `navigation.max_climb_step_rise_m` | metres | `kClimbDashJumpExtraRise` | 2.5 | migrate |
| `navigation.max_drop_step_m` | metres | new rule | 30.0 | migrate |
| `navigation.vertical_step_search_radius_m` | metres | `searchRadius` clamp | 20.0 | migrate |
| `navigation.plan_radius_m` | metres | `kPlanRadius = 12.5f` | 12.5 | migrate |
| `navigation.cell_size_m` | metres | `kCell = 2.5f` | 2.5 | migrate |
| `navigation.up_probe_m` | metres | `kUpProbe = 4.0f` | 4.0 | migrate |
| `navigation.probe_depth_m` | metres | `kProbeDepth = 12.0f` | 12.0 | migrate |
| `navigation.step_up_m` | metres | `kStepUp = 0.65f` | 0.65 | migrate |
| `navigation.reach_xz_m` | metres | `kReachXZ = 1.5f` | 1.5 | migrate |
| `navigation.reach_above_m` | metres | `kReachAbove = 1.5f` | 1.5 | migrate |
| `navigation.repath_interval_seconds` | seconds | `kRepathInterval = 1.5f` | 1.5 | migrate |
| `navigation.blocked_retry_interval_seconds` | seconds | `kBlockedRetryInterval = 2.0f` | 2.0 | migrate |
| `navigation.goal_move_threshold_m` | metres | `kGoalMoveThreshold = 2.5f` | 2.5 | migrate |
| `navigation.plan_budget_ms_per_tick` | ms | `kPlanBudgetMsPerTick = 6.0` | 6.0 | migrate |
| `navigation.plan_token_reserve_ms` | ms | `kPlanTokenReserveMs = 1.0` | 1.0 | migrate |
| `navigation.max_surfaces_per_column` | count | `kMaxSurfacesPerColumn = 4` | 4 | migrate |
| `navigation.max_plan_expansions` | count | `kMaxPlanExpansions = 12000` | 12000 | migrate |

## 3. Behavior values already configured in JSON (migration inputs)

| Value | Current owner | Status |
|---|---|---|
| Fire delay min/max | `config/npc-difficulty.json` `fireDelayMin`, `fireDelayMax` → Luau weapon policy | migrate |
| Loadout / starting weapon / switch cooldowns | `config/npc-difficulty.json` → Luau mode/archetype policy; native validates and applies request | migrate |
| Perception FOV/range/reaction/memory | `config/npc-difficulty.json` → Luau perception policy | migrate |
| Wall avoidance/search/explore | `config/npc-difficulty.json` → Luau navigation policy | migrate |
| Low-obstacle hop | `config/npc-difficulty.json` → Luau traversal policy | migrate |
| Area escape | `config/npc-difficulty.json` → Luau recovery policy | migrate |
| Dash impulse, air acceleration, gravity, speed caps, friction | `config/movement/*.json` → shared physics | native-mechanics |
| Collision capsule/push/support | `config/actor-collision.json` → shared actor collision | native-mechanics |

## 4. Native policy branches still to migrate

These are C++ decision branches found in the legacy phase-gate inventory. They
are migration debt, not an approved C++ policy baseline. Every choice and its
behavior-specific values move to Luau; the native side retains only facts,
bounded queries, generic validation and shared execution.

| Area | Source | Examples |
|---|---|---|
| Utility goal scoring | `src/npc/npc-utility.cpp` | relevance/distance/LOS/health/enemy/time/objective/weapon/confidence/team weights |
| Utility hysteresis | `src/npc/npc-utility.cpp` | `minGoalSeconds`, `switchMargin` |
| Grenade reasoning | `src/npc/npc-utility.cpp` | throw threshold, self/friendly blast checks |
| Target selection | `src/npc/npc-targeting.cpp` | stickiness, threat, low-health, distance biases |
| Team focus/approach | `src/npc/team-brain.cpp` | focus reacquire, sector assignment, slot stickiness |
| Behavior module payload | `src/npc/npc-behavior-module.cpp` | 25 m hidden-target release, push-cap distances |
| State machine | `src/npc/npc-state-machine.cpp`, `npc-states.cpp` | decision timers, retreat thresholds |
| Combat aim/lead offsets | `src/npc/npc-combat.cpp` | muzzle offset, aim convergence speeds |
| Spawn/pose | `src/npc/npc-spawn.cpp`, `npc-avatar.cpp` | spawn delays, pose offsets (review before moving) |

## 5. Historical JSON phase-gate checklist (superseded)

This checklist documents the retired JSON-only migration stage. Passing it does
not meet the Luau behavior requirement. Completion now requires that the named
policy branches and behavior parameters are Luau-owned, hot-reload without C++
relink or actor respawn, and produce the decision/action/outcome causal evidence
specified in `docs/specs/npc-behavior/npc-behavior.md` and
`issue-b3d7a9a0efb8`.
