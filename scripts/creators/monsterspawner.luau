-- @bind world
-- @context server
-- @capabilities actor.spawn, actor.get_state, trigger.add, trigger.on_touch
-- R-MONSTER-SPAWNER-01
-- Copy into a world's ServerScriptService as monsterspawner.

-- Reusable definitions. A role supplies native defaults. A template can also
-- supply an authored NPC appearance. Supported fields can be overridden here.
local monsters = {
    goblin = {
        name = "Camp Goblin",
        role = "goblin",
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
        name = monster.name or config.monster,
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
    return true
end

local triggers = {}
for _, config in ipairs(spawners) do
    local state = {
        config = config, alive = {}, sequence = 0, due = {},
        count = math.max(1, math.floor(config.count or 1)),
        delay = math.max(1, math.floor(config.respawn_ticks or 60)),
        activated = false, retry = 0,
    }
    table.insert(states, state)
    if config.mode == "proximity" then
        local trigger = mimita.trigger.add({
            tag = config.id, position = config.position, radius = config.radius or 12,
        })
        triggers[trigger] = state
    end
end

mimita.trigger.on_touch(function(event)
    local state = triggers[event.trigger]
    if state and event.actor_type == "player" and state.sequence < state.count then
        state.activated = true
    end
end)

mimita.on_tick(function()
    tick = tick + 1
    for _, state in ipairs(states) do
        local population = state.config.mode == "population"
        if population or state.activated then
            local living = 0
            for id in pairs(state.alive) do
                local actor = mimita.actor.get_state(id)
                if actor and actor.alive then
                    living = living + 1
                else
                    state.alive[id] = nil
                    if population then table.insert(state.due, tick + state.delay) end
                end
            end
            if tick >= state.retry then
                -- Initial fill is immediate. Replacements wait for their own deadline.
                while living < state.count and (population or state.sequence < state.count) do
                    local pending = #state.due
                    if population and pending > 0 and state.due[1] > tick then break end
                    if not spawn(state) then
                        state.retry = tick + state.delay
                        break
                    end
                    living = living + 1
                    if population and pending > 0 then table.remove(state.due, 1) end
                end
            end
            -- Proximity mode activates once and never replaces defeated monsters.
            if not population and state.activated then
                local spawned = state.sequence
                if spawned >= state.count then state.activated = false end
            end
        end
    end
end)
