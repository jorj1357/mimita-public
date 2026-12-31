-- @bind world
-- @context server
-- @capabilities actor.get_state, actor.spawn, log.event, on_tick, world.find_actors
-- R-MONSTER-SPAWNER-01
-- Attach this server Script to an anchored map Part. Project scripts may
-- also supply explicit positions in the spawners table below.

-- Reusable definitions. A role supplies native defaults. A template can also
-- supply an authored NPC appearance. Supported fields can be overridden here.
local monsters = {
    goblin = {
        name = "Camp Goblin",
        role = "goblin",
        team = 1, -- RPG monsters; players are team 0.
        -- template = "your_npc_template_id",
        -- hp = 100,
        -- behavior = "your_behavior_profile",
        -- difficulty = 1,
    },
}

local spawners = {
    {
        id = "rpg2012_goblin_camp",
        mode = "proximity", -- "proximity" or "population"
        monster = "goblin",
        position = { x = 0, y = -30, z = 4.150003433227539 },
        radius = 12,
        count = 1,
        respawn_ticks = 60,
        -- Optional existing monster_zone for kill rewards.
        spawn_zone = "rpg2012_goblin_reward_10",
    },
    -- Add another entry with mode = "population" to keep count alive anywhere.
}

-- A copied Part and Script automatically use the copied Part's position.
if script and script.parent then
    spawners = {{
        id = script.parent.id,
        mode = "proximity",
        monster = "goblin",
        position = { x = script.parent.x, y = script.parent.y, z = script.parent.z },
        radius = 30,
        count = 10,
        respawn_ticks = 180,
    }}
end

local states = {}
local tick = 0

local function spawn(state)
    local config = state.config
    local monster = monsters[config.monster]
    if not monster then return false end
    local p = config.position
    local slot = state.sequence % state.count
    local angle = slot * 2.399963229728653
    local distance = 2 + math.sqrt(slot) * 1.5
    local id = mimita.actor.spawn({
        name = state.actorName,
        role = monster.role,
        template = monster.template,
        hp = monster.hp,
        behavior = monster.behavior,
        difficulty = monster.difficulty,
        team = monster.team,
        position = {
            x = p.x + math.cos(angle) * distance,
            y = p.y + math.sin(angle) * distance,
            z = p.z,
        },
        spawn_zone = config.spawn_zone,
    })
    if not id or id <= 0 then return false end
    state.alive[id] = true
    state.sequence = state.sequence + 1
    return id
end

for _, config in ipairs(spawners) do
    local monster = monsters[config.monster]
    local actorName = (monster and monster.name or config.monster) .. " [" .. config.id .. "]"
    local state = {
        config = config, alive = {}, sequence = 0,
        count = math.max(1, math.floor(config.count or 1)),
        delay = math.max(60, math.floor(config.respawn_ticks or 60)),
        nextSpawn = 0, status = "", actorName = actorName,
    }
    -- Adopt this spawner's surviving actors after a script reload.
    for _, id in ipairs(mimita.world.find_actors({ kind = "npc", name = actorName })) do
        local actor = mimita.actor.get_state(id)
        if actor and actor.alive and actor.name == actorName then
            state.alive[id] = true
            state.sequence = state.sequence + 1
        end
    end
    table.insert(states, state)
end

local function nearest_player(p)
    local nearest = math.huge
    for _, id in ipairs(mimita.world.find_actors({ kind = "player" })) do
        local actor = mimita.actor.get_state(id)
        if actor and actor.alive then
            local dx, dy, dz = actor.x - p.x, actor.y - p.y, actor.z - p.z
            nearest = math.min(nearest, math.sqrt(dx*dx + dy*dy + dz*dz))
        end
    end
    return nearest
end

mimita.on_tick(function()
    tick = tick + 1
    -- Check once per second. A single server script owns each population.
    if tick % 60 ~= 0 then return end
    for _, state in ipairs(states) do
        local config = state.config
        local living = 0
        for id in pairs(state.alive) do
            local actor = mimita.actor.get_state(id)
            if actor and actor.alive then
                living = living + 1
            else
                state.alive[id] = nil
            end
        end
        local distance = nearest_player(config.position)
        local inRange = config.mode == "population" or distance <= (config.radius or 12)
        local status = not inRange and "outside" or
            (living >= state.count and "at_limit" or "active")
        if status ~= state.status then
            state.status = status
            mimita.log.event("monster-spawner.status", {
                spawner = config.id, status = status, living = living,
                limit = state.count, radius = config.radius or 12,
                nearest_distance = distance < math.huge and distance or -1,
            })
        end
        if inRange and living < state.count and tick >= state.nextSpawn then
            local id = spawn(state)
            state.nextSpawn = tick + state.delay
            if id then
                mimita.log.event("monster-spawner.spawned", {
                    spawner = config.id, actor = id, living = living + 1,
                    limit = state.count, nearest_distance = distance < math.huge and distance or -1,
                })
            end
        end
    end
end)
