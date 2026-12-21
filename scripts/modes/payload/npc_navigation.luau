-- @bind world
-- @capabilities actor.get_state, npc.request_goal, objective.get_state, world.find_actors, world.get_time
-- R-PAYLOAD-LUAU-NAV-01 / issue-676d43d88c5a.
-- Server Luau owns Payload NPC role and destination decisions. The engine
-- validates the request, computes routes and executes shared physics/collision.
local REPLAN_SECONDS = 1.0
local GOAL_SECONDS = 2.5
local LEVEL_BAND = 4.0
local LOOKAHEAD = 12.0
local PUSH_RADIUS = 1.2
local DEFENDER_RADIUS = 4.5
local nextPlan = 0.0

local function destination(actor, objective, slot, count, role)
    local cart = objective.position
    if math.abs(actor.z - cart.z) <= LEVEL_BAND then
        local radius = role == "attacker_push" and PUSH_RADIUS or DEFENDER_RADIUS
        local angle = (math.pi * 2.0) * (slot % math.max(1, count)) / math.max(1, count)
        -- Attacker and defender roles choose distinct spacing around the cart.
        if role == "defender_contest" then angle = angle + math.pi / math.max(1, count) end
        return {
            x = cart.x + math.cos(angle) * radius,
            y = cart.y + math.sin(angle) * radius,
            z = cart.z,
            label = role,
        }
    end

    -- Prefer the nearest authored route point on the actor's level, then move
    -- along the route toward the cart instead of aiming straight through a floor.
    local route = objective.route
    local best, bestDistance, onLevel = nil, math.huge, false
    for i = 1, #route do
        local p = route[i]
        local sameLevel = math.abs(p.z - actor.z) <= LEVEL_BAND
        local dx, dy, dz = p.x - actor.x, p.y - actor.y, p.z - actor.z
        local d = dx * dx + dy * dy + dz * dz
        if best == nil or (sameLevel and not onLevel)
            or (sameLevel == onLevel and d < bestDistance) then
            best, bestDistance, onLevel = i, d, sameLevel
        end
    end
    if best == nil then
        return { x = cart.x, y = cart.y, z = cart.z, label = role .. "_return" }
    end
    local entry = route[best]
    local sign = entry.distance <= objective.distance and 1 or -1
    local wanted = math.clamp(entry.distance + sign * LOOKAHEAD, 0, objective.total_distance)
    for i = 2, #route do
        local a, b = route[i - 1], route[i]
        if wanted <= b.distance then
            local span = b.distance - a.distance
            local t = span > 0 and math.clamp((wanted - a.distance) / span, 0, 1) or 0
            return {
                x = a.x + (b.x - a.x) * t,
                y = a.y + (b.y - a.y) * t,
                z = a.z + (b.z - a.z) * t,
                label = role .. "_return",
            }
        end
    end
    return {
        x = route[#route].x,
        y = route[#route].y,
        z = route[#route].z,
        label = role .. "_return",
    }
end

mimita.on_tick(function()
    local now = mimita.world.get_time()
    if now < nextPlan then return end
    nextPlan = now + REPLAN_SECONDS
    local objective = mimita.objective.get_state()
    if not objective or objective.kind ~= "payload" then return end
    local actors = mimita.world.find_actors({ kind = "npc" })
    local teams = {}
    for i = 1, #actors do
        local id = actors[i]
        local actor = mimita.actor.get_state(id)
        if actor and actor.alive and actor.team ~= nil then
            local key = tostring(actor.team)
            teams[key] = teams[key] or {}
            table.insert(teams[key], id)
        end
    end
    for key, ids in pairs(teams) do
        table.sort(ids)
        local team = tonumber(key)
        local role = nil
        if team == objective.attacker_team then
            role = "attacker_push"
        elseif team == objective.defender_team then
            role = "defender_contest"
        end
        if role then
            for slot = 1, #ids do
                local id = ids[slot]
                local actor = mimita.actor.get_state(id)
                if actor and actor.alive and actor.team == team then
                    local goal = destination(actor, objective, slot - 1, #ids, role)
                    mimita.npc.request_goal(id, {
                        kind = "reach",
                        x = goal.x,
                        y = goal.y,
                        z = goal.z,
                        tolerance = 0.0001,
                        duration_seconds = GOAL_SECONDS,
                        label = goal.label,
                    })
                end
            end
        end
    end
end)
