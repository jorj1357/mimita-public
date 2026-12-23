-- @bind world
-- @capabilities actor.get_state, actor.remove, actor.spawn, game.on_round_phase, game.round, log.error, log.warn, motion.set_policy, npc.clear_move_input, npc.set_behavior, npc.set_loadout, npc.set_move_input, player.equip_weapon, player.grant_weapon, world.find_actors
-- ffatest creation policy (issue-66dded389b23, issue-f7861e3563d0).
-- Native shared FFA mode owns phases, timers, scoring, winner/draw and results.
-- This Luau script owns the creation's NPC roster, loadouts, movement/camera/
-- animation motion policy and player preset grants. Native engine owners own
-- physics, collision, hitscan, camera rendering, pose evaluation and
-- server-confirmed head-only damage via the mode actor preset.
local CONFIG = {
    actor_count = 8,
    behavior = "balanced",
    difficulty = 1.0,
    npc_refresh_ticks = 30,
    human_weapon = "ffatest_sniper",
    npc_weapons = {"ffatest_sniper", "ffatest_rifle"},
}

-- Editable slower Counter Strike style policy. Saving this script in the in-game
-- Luau editor re-validates and activates a new revision without a C++ rebuild.
local POLICY = {
    movement = {
        mode = "source",
        ground_speed = 20.0,
        air_speed = 20.0,
        ground_acceleration = 7.0,
        ground_deceleration = 12.0,
        friction = 6.0,
        stopspeed = 2.0,
        air_acceleration = 1.2,
        air_max_wishspeed = 1.2,
        air_control = 0.0,
        air_speed_gain_multiplier = 1.0,
        jump_velocity = 7.5,
        gravity = -20.0,
        max_fall_speed = 45.0,
        jump_buffer_time = 0.08,
        coyote_time = 0.05,
        max_air_jumps = 0,
        crouch_speed = 3.0,
        air_strafing = true,
        auto_bhop = false,
        dash = false,
        down_dash = false,
        freeze = false,
    },
    camera = {
        base_fov = 95.0,
        -- aim_fov_scale = 0.7,
        aim_fov_scale = 0.35,
        aim_transition_seconds = 0.25,
        transition_seconds = 0.22,
        aim_input = "right_mouse",
        easing = "ease_in_out",
    },
    animation = {
        procedural = {
            enabled = true,
            neutral = {
                head = { rotation = {0.05, 2.29, -2.29}, translation = {0.11, -0.03, -0.01}, scale = {1, 1, 1} },
                torso = { rotation = {0.10, 3.44, -3.45}, translation = {0.04, 0.01, 0.01}, scale = {1, 1, 1} },
                leftArm = { rotation = {-1.11, 1.18, -3.43}, translation = {0.01, -0.03, 0.01}, scale = {1, 0.99, 0.99} },
                rightArm = { rotation = {-76.65, -83.31, -74.25}, translation = {0.09, -0.02, 0.0}, scale = {1, 1, 1} },
                leftLeg = { rotation = {-0.03, -1.15, -3.44}, translation = {0.0, -0.03, 0.04}, scale = {1, 1, 1} },
                rightLeg = { rotation = {0.02, 1.15, -2.29}, translation = {0.04, -0.07, 0.0}, scale = {1, 1, 1} },
            },
            look = {
                enabled = true,
                torso = { pitch_weight = 0.55, yaw_weight = 0.35, pitch_limit_deg = 40, yaw_limit_deg = 35, smoothing_seconds = 0.18 },
                head = { pitch_weight = 0.85, yaw_weight = 0.85, pitch_limit_deg = 55, yaw_limit_deg = 60, smoothing_seconds = 0.08 },
                leftArm = { pitch_weight = 0.30, yaw_weight = 0.45, pitch_limit_deg = 45, yaw_limit_deg = 50, smoothing_seconds = 0.14 },
                rightArm = { pitch_weight = 0.30, yaw_weight = 0.45, pitch_limit_deg = 45, yaw_limit_deg = 50, smoothing_seconds = 0.14 },
            },
            foot_ik = {
                enabled = true,
                step_distance_m = 0.35,
                lift_height_m = 0.16,
                step_seconds = 0.07,
                max_reach_m = 0.78,
                ground_offset_m = 0.0,
                max_step_height_m = 0.35,
                response_seconds = 0.0,
                max_hip_angle_deg = 70,
            },
            ragdoll = { enabled = true, mode = "hybrid" },
        },
    },
}

local policy_revision = mimita.motion.set_policy(POLICY)
if policy_revision <= 0 then
    mimita.log.error("ffatest motion policy rejected by native validator")
end

local spawned = {}
local local_tick = 0
local next_spawn_tick = 0
local next_move_tick = 0
local rng_state = 1337
local granted_players = {}
local grant_retry_players = {}
local next_grant_tick = 0
local announced = false

local function next_random()
    rng_state = (rng_state * 1103515245 + 12345) % 2147483648
    return rng_state
end

local function random_float(lo, hi)
    local unit = next_random() / 2147483648.0
    return lo + (hi - lo) * unit
end

local function living_npcs()
    local ids = mimita.world.find_actors({ kind = "npc" })
    local alive = {}
    for _, id in ipairs(ids) do
        local state = mimita.actor.get_state(id)
        if state and state.alive then
            table.insert(alive, id)
        end
    end
    return alive
end

local function spawn_npcs(players)
    local total = #players + #living_npcs()
    if total >= CONFIG.actor_count then
        return
    end
    local anchor = { x = 0.0, y = -8.0, z = 2.0 }
    if #players > 0 then
        local pstate = mimita.actor.get_state(players[1])
        if pstate then
            anchor = { x = pstate.x, y = pstate.y, z = pstate.z + 1.0 }
        end
    end
    for index = 1, CONFIG.actor_count - total do
        local angle = (index / CONFIG.actor_count) * math.pi * 2.0
        local radius = 4.0 + (index % 3) * 1.5
        local id = mimita.actor.spawn({
            name = "ffatest_npc_" .. tostring(index),
            position = {
                x = anchor.x + math.cos(angle) * radius,
                y = anchor.y + math.sin(angle) * radius,
                z = anchor.z + 0.5,
            },
            behavior = CONFIG.behavior,
            hp = 100,
            difficulty = CONFIG.difficulty,
            loadout = CONFIG.npc_weapons,
            weapon = CONFIG.npc_weapons[1],
        })
        if id and id ~= 0 then
            spawned[id] = true
            mimita.npc.set_behavior(id, CONFIG.behavior)
            mimita.npc.set_loadout(id, CONFIG.npc_weapons, CONFIG.npc_weapons[1])
            mimita.log.warn("ffatest spawned npc " .. tostring(id) .. " behavior=" .. CONFIG.behavior)
        end
    end
end

local function grant_human_weapons(players, tick)
    if tick < next_grant_tick then
        return
    end
    local pending = false
    for _, id in ipairs(players) do
        if not granted_players[id] then
            local ok_sniper = mimita.player.grant_weapon(id, "ffatest_sniper", {
                ammo = 999,
                reserve_ammo = 9999,
            })
            local ok_rifle = mimita.player.grant_weapon(id, "ffatest_rifle", {
                ammo = 30,
                reserve_ammo = 9999,
            })
            if ok_sniper and ok_rifle then
                mimita.player.equip_weapon(id, CONFIG.human_weapon)
                granted_players[id] = true
                mimita.log.warn("ffatest granted weapons to player " .. tostring(id))
            else
                pending = true
            end
        end
    end
    if pending then
        next_grant_tick = tick + 60
    end
end

local function refresh_npc_movement()
    local ids = living_npcs()
    for _, id in ipairs(ids) do
        local x = random_float(-1.0, 1.0)
        local y = random_float(-1.0, 1.0)
        local length = math.sqrt(x * x + y * y)
        if length > 0.001 then
            x = x / length
            y = y / length
        else
            x = 1.0
            y = 0.0
        end
        local look_pitch = (math.floor(local_tick / 90) % 2 == 0) and 35.0 or -35.0
        mimita.npc.set_move_input(id, {
            x = x,
            y = y,
            jump = (next_random() % 7) == 0,
            crouch = (next_random() % 5) == 0,
            look_pitch_deg = look_pitch,
            look_yaw_deg = math.sin(local_tick * 0.03) * 20.0,
            duration_seconds = 0.75,
        })
    end
end

mimita.on_tick(function()
    local_tick = local_tick + 1
    local players = mimita.world.find_actors({ kind = "player" })
    local tick = local_tick
    if not announced and (#players > 0 or tick > 120) then
        announced = true
        mimita.log.warn("ffatest policy active actors_target=" .. tostring(CONFIG.actor_count) ..
            " behavior=" .. CONFIG.behavior .. " motion_revision=" .. tostring(policy_revision))
    end
    grant_human_weapons(players, tick)
    if tick >= next_spawn_tick then
        next_spawn_tick = tick + 60
        spawn_npcs(players)
    end
    if tick >= next_move_tick then
        next_move_tick = tick + CONFIG.npc_refresh_ticks
        refresh_npc_movement()
    end
end)
