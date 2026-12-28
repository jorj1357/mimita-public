-- @bind world
-- @capabilities actor.get_state, animation.claim, animation.rig_info, animation.set_pose, game.mode, game.on_round_phase, game.request_map, game.round, log.error, log.info, log.warn, motion.set_policy, npc.set_move_input, world.find_actors
-- Luau-authored Team Deathmatch control slice (issue-734b62c71cd1).
-- Slice 1 owns shared movement policy, NPC target/move decisions and full rig
-- pose ownership for players and NPCs. Native code supplies the shared
-- movement kernel, collision, validation and final skeleton writer. Lifecycle,
-- scoring and weapons remain native until their migration slices.

local CONFIG = {
    movement = {
        mode = "mimita",
        ground_speed = 18.0,
        ground_acceleration = 140.0,
        ground_deceleration = 90.0,
        friction = 0.25,
        air_control = 0.35,
        air_acceleration = 55.0,
        jump_velocity = 19.5,
        gravity = -58.0,
        max_fall_speed = 400.0,
        crouch_speed = 9.0,
        dash = true,
        down_dash = true,
    },
    npc_refresh_ticks = 6,
    pose_refresh_ticks = 2,
    engage_distance_m = 4.5,
    separate_distance_m = 1.8,
    input_seconds = 0.35,
    jump_period_ticks = 180,
    strafe_turn_ticks = 90,
    limb_amplitude_deg = 12.0,
    -- Editable TDM map picker rotation. The script requests the next map at
    -- each intermission through the native validated map-change owner.
    maps = {"atdm", "funworld", "dust2cyberiav4", "mimita-duels-map-v3"},
}

local POSE_NODES = {
    "head", "torso", "leftArm", "rightArm", "leftLeg", "rightLeg",
}

local tick = 0
local policyRevision = 0
local nextDecisionTick = 0
local nextPoseTick = 0
local targets = {}
local claimed = {}
local rigNodes = {}
local loggedReady = false

local function clamp(v, lo, hi)
    if v < lo then return lo elseif v > hi then return hi end
    return v
end

local function ensurePolicy()
    if policyRevision > 0 then return end
    policyRevision = mimita.motion.set_policy({ movement = CONFIG.movement })
    if policyRevision <= 0 then
        mimita.log.error("TDM Luau movement policy rejected")
    else
        mimita.log.info("TDM Luau movement policy active revision=" .. tostring(policyRevision))
    end
end

local function livingActors()
    local ids = mimita.world.find_actors({ kind = "actor" })
    local living = {}
    local states = {}
    for i = 1, #ids do
        local id = ids[i]
        local state = mimita.actor.get_state(id)
        if state and state.alive then
            living[#living + 1] = id
            states[id] = state
        end
    end
    return living, states
end

local function nearestHostile(actor, living, states)
    local bestId = nil
    local bestDistance = math.huge
    local team = actor.team
    if team == nil or team < 0 then return nil end
    for i = 1, #living do
        local id = living[i]
        local other = states[id]
        if other and other.id ~= actor.id and other.team ~= nil and other.team >= 0 and
            other.team ~= team then
            local dx = other.x - actor.x
            local dy = other.y - actor.y
            local d = dx * dx + dy * dy
            if d < bestDistance then
                bestDistance = d
                bestId = id
            end
        end
    end
    return bestId
end

local function updateNpcDecisions(living, states)
    for i = 1, #living do
        local id = living[i]
        local actor = states[id]
        if actor and actor.kind == "npc" then
            local targetId = targets[id]
            local target = targetId and states[targetId] or nil
            if not target or target.team == actor.team then
                targetId = nearestHostile(actor, living, states)
                targets[id] = targetId
                target = targetId and states[targetId] or nil
            end
            if target then
                local dx = target.x - actor.x
                local dy = target.y - actor.y
                local distance = math.sqrt(dx * dx + dy * dy)
                if distance < 0.001 then distance = 0.001 end
                local ux = dx / distance
                local uy = dy / distance
                local moveX, moveY = ux, uy
                if distance <= CONFIG.engage_distance_m then
                    -- Orbit the target and step away when bodies overlap.
                    local sign = ((tick + id) % (CONFIG.strafe_turn_ticks * 2) < CONFIG.strafe_turn_ticks) and 1.0 or -1.0
                    moveX = -uy * sign
                    moveY = ux * sign
                    if distance < CONFIG.separate_distance_m then
                        moveX = moveX - ux * 0.8
                        moveY = moveY - uy * 0.8
                    end
                    local len = math.sqrt(moveX * moveX + moveY * moveY)
                    if len > 0.001 then
                        moveX = moveX / len
                        moveY = moveY / len
                    end
                end
                local jump = ((tick + id * 17) % (CONFIG.jump_period_ticks + (id % 41) * 5)) == 0
                mimita.npc.set_move_input(id, {
                    x = clamp(moveX, -1.0, 1.0),
                    y = clamp(moveY, -1.0, 1.0),
                    jump = jump,
                    look_pitch_deg = -4.0,
                    look_yaw_deg = 0.0,
                    duration_seconds = CONFIG.input_seconds,
                })
            end
        end
    end
end

local function ensureClaims(living)
    -- Spread claims across ticks so a full roster spawn never exceeds the
    -- script phase budget in one tick.
    local claimsThisTick = 0
    for i = 1, #living do
        if claimsThisTick >= 2 then break end
        local id = living[i]
        if not claimed[id] then
            local info = mimita.animation.rig_info(id)
            if info and info.nodes then
                local present = {}
                for n = 1, #info.nodes do
                    local nodeName = info.nodes[n]
                    if type(nodeName) == "table" then nodeName = nodeName.name end
                    present[nodeName] = true
                end
                local names = {}
                for n = 1, #POSE_NODES do
                    local nodeName = POSE_NODES[n]
                    if present[nodeName] then
                        names[#names + 1] = nodeName
                    end
                end
                if #names > 0 then
                    local revision = mimita.animation.claim(id)
                    if revision > 0 then
                        claimed[id] = revision
                        rigNodes[id] = names
                        claimsThisTick = claimsThisTick + 1
                    end
                end
            end
        end
    end
end

local poseCursor = 0
local function applyLimbPoses(living)
    if #living == 0 then return end
    local wave = math.sin(tick * 0.12)
    local budget = math.min(3, #living)
    for step = 1, budget do
        poseCursor = (poseCursor % #living) + 1
        local id = living[poseCursor]
        local names = rigNodes[id]
        if claimed[id] and names then
            local parts = {}
            for n = 1, #names do
                local nodeName = names[n]
                local phase = tick * 0.12 + (id % 5) * 0.4 + n * 0.6
                local amount = CONFIG.limb_amplitude_deg * math.sin(phase)
                if nodeName == "leftArm" then
                    parts[nodeName] = { rotation = { 0.0, 0.0, amount } }
                elseif nodeName == "rightArm" then
                    parts[nodeName] = { rotation = { 0.0, 0.0, -amount } }
                elseif nodeName == "leftLeg" then
                    parts[nodeName] = { rotation = { amount * 0.7, 0.0, 0.0 } }
                elseif nodeName == "rightLeg" then
                    parts[nodeName] = { rotation = { -amount * 0.7, 0.0, 0.0 } }
                elseif nodeName == "head" then
                    parts[nodeName] = { rotation = { amount * 0.25, wave * 3.0, 0.0 } }
                elseif nodeName == "torso" then
                    parts[nodeName] = { rotation = { 0.0, 0.0, wave * 2.0 } }
                end
            end
            if next(parts) ~= nil then
                mimita.animation.set_pose(id, { parts = parts })
            end
        end
    end
end

local mapPickIndex = 0
local lastMapRound = nil
local function pickMapForPhase(phase)
    if not phase or phase.phase ~= "intermission" then return end
    local round = tonumber(phase.round) or 0
    if lastMapRound == round then return end
    lastMapRound = round
    if #CONFIG.maps == 0 then return end
    mapPickIndex = (mapPickIndex % #CONFIG.maps) + 1
    local chosen = CONFIG.maps[mapPickIndex]
    local applied = mimita.game.request_map(chosen)
    mimita.log.info("TDM Luau map pick " .. tostring(chosen) ..
        " round=" .. tostring(round) .. " applied=" .. tostring(applied))
end
mimita.game.on_round_phase(function(phase)
    if mimita.game.mode() ~= "tdm" then return end
    pickMapForPhase(phase)
end)

mimita.on_tick(function()
    if mimita.game.mode() ~= "tdm" then return end
    tick = tick + 1
    -- Catch the intermission already in progress when the script first loads.
    pickMapForPhase(mimita.game.round())
    ensurePolicy()
    local living, states = livingActors()
    if not loggedReady and #living > 0 and policyRevision > 0 then
        loggedReady = true
        mimita.log.info("TDM Luau control active actors=" .. tostring(#living) ..
            " policy_revision=" .. tostring(policyRevision))
    end
    if tick >= nextDecisionTick then
        nextDecisionTick = tick + CONFIG.npc_refresh_ticks
        updateNpcDecisions(living, states)
    end
    ensureClaims(living)
    if tick >= nextPoseTick then
        nextPoseTick = tick + CONFIG.pose_refresh_ticks
        applyLimbPoses(living)
    end
end)
