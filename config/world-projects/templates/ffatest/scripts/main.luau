-- @bind world
-- ffatest creation policy (issue-66dded389b23).
-- Native shared FFA mode owns phases, timers, scoring, winner/draw and results.
-- This Luau script owns the creation's NPC roster, loadouts, movement policy
-- and player preset grants; native engine owners own physics, hitscan and
-- server-confirmed head-only damage via the mode actor preset.
local CONFIG = {
    actor_count = 8,
    behavior = "balanced",
    difficulty = 1.0,
    npc_refresh_ticks = 30,
    human_weapon = "ffatest_sniper",
    npc_weapons = {"ffatest_sniper", "ffatest_rifle"},
}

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
        mimita.npc.set_move_input(id, {
            x = x,
            y = y,
            jump = (next_random() % 7) == 0,
            crouch = (next_random() % 5) == 0,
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
            " behavior=" .. CONFIG.behavior)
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
