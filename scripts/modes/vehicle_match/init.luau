-- @bind world
-- @capabilities vehicle.list, vehicle.observe, vehicle.claim_controller, vehicle.release_controller, vehicle.set_controls, vehicle.set_input_gate, vehicle.set_boost_policy, vehicle.reset, vehicle.spawn, vehicle.despawn, vehicle.pads, vehicle.bot_config, ball.observe, ball.reset, team.set, team.roster, score.get, score.set, mode.commit, mode.read, ui.announce, log.info, log.warn, world.get_time, world.set_labels
-- Lua-owned Vehicle Match state machine (issue-e861af9f7a13).
-- Owns default roster, phases, timers, scoring, kickoff, overtime, winner
-- determination, continuous round progression, roster staging and HUD state.
-- Native owns physics, controller ownership, inference, touch/goal sensors and
-- reliable replicated mode state.

local PHASE_INTERMISSION = "INTERMISSION"
local PHASE_KICKOFF = "KICKOFF"
local PHASE_ACTIVE = "ACTIVE"
local PHASE_GOAL = "GOAL_ANNOUNCEMENT"
local PHASE_ROUND_COMPLETE = "ROUND_COMPLETE"

local INTERMISSION_TICKS = 10 * 60
local KICKOFF_TICKS = 3 * 60
local GOAL_TICKS = 1 * 60
local ROUND_COMPLETE_TICKS = 3 * 60
local REGULATION_TICKS = 5 * 60 * 60

-- Lua-owned floating vehicle nametag presentation configuration
-- (issue-e861af9f7a13 VM-UI-06..14). Native rendering stays generic: it
-- resolves entity attachment, projects the anchor through the existing
-- player-nameplate projection path, clamps size with distance and draws
-- outlined text through the shared UI text batch. Internal team id "orange"
-- keeps its protocol/command compatibility and is presented in red.
local NAMETAG_CONFIG = {
    enabled = true,
    outline = true,
    outline_color = {0.0, 0.0, 0.0, 1.0},
    height_m = 1.85,
    font_scale_near = 0.34,
    font_scale_far = 0.40,
    near_distance_m = 12.0,
    far_distance_m = 95.0,
    max_distance_m = 260.0,
    fade_start_distance_m = 190.0,
    fade_end_distance_m = 260.0,
    min_alpha = 0.90,
    hide_local_vehicle = true,
    teams = {
        blue = {color = {0.25, 0.58, 1.0, 1.0}},
        orange = {color = {1.0, 0.18, 0.16, 1.0}},
    },
}

-- rl_arena authored bounds/goals (world metres) matching config/maps/rl_arena.json.
local BALL_SPAWN = {0.0, 0.0, 0.9525}
local BLUE_GOAL_X = -52.36124038696289
local ORANGE_GOAL_X = 52.31351089477539
local GOAL_HALF_Y = 8.927550315856934
local GOAL_HALF_Z = 3.2138750553131104
local GOAL_CENTER_Z = 3.2138750553131104

local function clamp(x, lo, hi)
    if x < lo then return lo elseif x > hi then return hi else return x end
end

local function round3(x)
    return math.floor(x * 1000.0 + 0.5) / 1000.0
end

local function vecJson(v)
    return {round3(v[1] or 0.0), round3(v[2] or 0.0), round3(v[3] or 0.0)}
end

local function teamNameFromIdx(i)
    if i == 0 then return "blue" elseif i == 1 then return "orange" end
    return "spectator"
end

local function modelLabel(modelId)
    if modelId == "whiskers_v5" then return "Whiskers V5" end
    return modelId or "AI"
end

local function currentTick()
    local t = tonumber(mimita.world.get_time()) or 0.0
    return math.floor(t * 60.0 + 0.5)
end

-- Stable bot display names and model ids derived from the native roster config
-- and the bot controller owner id (blue=1000+slot, orange=2000+slot, legacy=1001).
local function botIdentity(ownerId, cfg)
    local team = "blue"
    local slot = ownerId - 1000
    if ownerId >= 2000 then
        team = "orange"
        slot = ownerId - 2000
    elseif ownerId == 1001 and cfg and cfg.auto then
        team = "orange"
        slot = 1
    end
    local model = "whiskers_v5"
    if cfg then
        local tc = cfg[team]
        if tc and tc.model then model = tc.model end
    end
    local label = modelLabel(model)
    local side = (team == "orange") and "Orange" or "Blue"
    return string.format("%s %s %d", label, side, math.max(1, slot)), model, team
end

local function vehicleTeam(obs)
    if not obs then return "spectator" end
    if obs.team == "blue" then return "blue" end
    if obs.team == "orange" then return "orange" end
    return "spectator"
end

local function controllerKind(obs)
    local ctl = obs and obs.controller
    if ctl and ctl.kind and ctl.kind ~= "none" then return ctl.kind end
    if obs and tonumber(obs.driver_actor_id) and tonumber(obs.driver_actor_id) > 0 then
        return "human"
    end
    return "none"
end

local function controllerName(obs, cfg)
    if not obs then return "Unknown", 0, "none", "unknown" end
    local kind = controllerKind(obs)
    local ctl = obs.controller or {}
    local id = tonumber(ctl.id) or tonumber(obs.driver_actor_id) or 0
    if kind == "bot" then
        local name, model = botIdentity(id, cfg)
        return name, id, "bot", model
    end
    if kind == "human" then
        local nm = obs.controller_name
        if nm == nil or nm == "" then nm = obs.driver_name end
        if nm == nil or nm == "" then nm = "Player " .. tostring(id) end
        return tostring(nm), id, "human", ""
    end
    return obs.driver_name or ("Vehicle " .. tostring(obs.id or 0)), id, "none", ""
end

local function botConfigKey(cfg)
    if not cfg then return "none" end
    local function part(k)
        local tc = cfg[k]
        return string.format("%s:%d:%s", k, tonumber(tc and tc.count) or 0,
            tostring(tc and tc.model or ""))
    end
    return string.format("auto=%s|%s|%s", tostring(cfg.auto == true), part("blue"), part("orange"))
end

local function kickoffSpot(team, index)
    -- Slot 1 is the canonical kickoff. Further slots form rows parallel to the
    -- goal line: lateral 0,+3,-3,+6,-6..., depth 40,43.5,47...
    local idx = index - 1
    local depth = 40.0 + math.floor(idx / 2) * 3.5
    local lateral = 0.0
    if idx >= 1 then
        local row = math.floor((idx + 1) / 2)
        local k = math.ceil(row / 2)
        lateral = ((row % 2) == 1) and (k * 3.0) or (-k * 3.0)
    end
    local x = (team == "blue") and (-depth) or depth
    local yaw = (team == "blue") and 0.0 or math.pi
    return {x = x, y = lateral, z = 0.35, pitch = 0.0, yaw = yaw, roll = 0.0}
end

local function isShotOnGoal(pos, vel, defendingTeam)
    -- True when the ball is moving toward defendingTeam's goal mouth with
    -- enough speed to cross the plane inside the mouth. Returns threat, time.
    local goalX = (defendingTeam == "blue") and BLUE_GOAL_X or ORANGE_GOAL_X
    local vx = vel[1] or 0.0
    if defendingTeam == "blue" then
        if vx >= -1.0 then return false, 0.0 end
    else
        if vx <= 1.0 then return false, 0.0 end
    end
    local dx = goalX - (pos[1] or 0.0)
    local tt = dx / vx
    if tt < 0.0 or tt > 4.0 then return false, 0.0 end
    local y = (pos[2] or 0.0) + (vel[2] or 0.0) * tt
    local z = (pos[3] or 0.0) + (vel[3] or 0.0) * tt - 0.5 * 6.5 * tt * tt
    -- A ball rolling on the arena floor stays at its rest height (~radius)
    -- instead of following a free-fall parabola below the floor.
    if z < 0.9125 then z = 0.9125 end
    if math.abs(y) <= GOAL_HALF_Y and z <= GOAL_CENTER_Z + GOAL_HALF_Z then
        return true, tt
    end
    return false, 0.0
end

local function freshTeamStats()
    return {
        blue = {touches = 0, goals = 0, saves = 0, pass_attempts = 0, passes = 0,
                double_commits = 0, recoveries = 0, attack_touches = 0, defense_touches = 0},
        orange = {touches = 0, goals = 0, saves = 0, pass_attempts = 0, passes = 0,
                  double_commits = 0, recoveries = 0, attack_touches = 0, defense_touches = 0},
    }
end

-- Runtime state (the committed JSON document lives in `state`).
local revision = 0
local state = nil
local lastTick = nil
local epoch = 0
local initialized = false
local lastConfigKey = nil
local lastBoostPolicy = nil
local lastTouchPollTick = 0
local lastGoalSerial = 0
local lastTouch = nil
local touchSerial = 0
local lastShotThreat = nil
local passAttempt = nil
local stats = freshTeamStats()
local teamSnapshot = {}
local participantSet = {}
local lastTeamSeen = {}
local lastTeamLogTick = 0
local lastHudLogTick = 0
local initializedEventPending = false
local waitingForHumanLogged = false
local labApplied = ""
local previousBall = nil
local lastNametagKey = nil

local function vehicleKey(h)
    return tostring(h.id) .. ":" .. tostring(h.generation)
end

local function getStats(team)
    if team ~= "blue" and team ~= "orange" then team = "blue" end
    if not stats then stats = freshTeamStats() end
    return stats[team]
end

local function emit(events, name, fields)
    events[#events + 1] = {type = name, fields = fields or {}}
end

local function readAllVehicles(cfg)
    local list = {}
    local handles = mimita.vehicle.list() or {}
    for _, h in ipairs(handles) do
        local obs = mimita.vehicle.observe(h)
        if obs then
            local name, pid, ctlKind, model = controllerName(obs, cfg)
            local ctl = obs.controller or {}
            list[#list + 1] = {
                handle = h, key = vehicleKey(h), id = h.id, obs = obs,
                team = vehicleTeam(obs), name = name, participant_id = pid,
                controller = ctlKind, controller_id = tonumber(ctl.id) or 0,
                model = model,
                pos = obs.position or {0, 0, 0}, vel = obs.velocity or {0, 0, 0},
            }
        end
    end
    table.sort(list, function(a, b) return a.id < b.id end)
    return list
end

local function splitParticipants(vehicles)
    local blue, orange = {}, {}
    for _, v in ipairs(vehicles) do
        -- Unowned authored cars (for example after a human disconnects) are
        -- not match participants and must not be placed, frozen or scored as a
        -- phantom team member. A controller that joins later re-enters here.
        if v.controller ~= "none" then
            if v.team == "blue" then blue[#blue + 1] = v
            elseif v.team == "orange" then orange[#orange + 1] = v end
        end
    end
    return blue, orange
end

local function setGates(participants, frozen)
    for _, v in ipairs(participants) do
        mimita.vehicle.set_input_gate(v.handle, frozen)
    end
end

local function setBoostPolicyAll(participants, policy, events, round, phase)
    local ids = {}
    for _, v in ipairs(participants) do
        if mimita.vehicle.set_boost_policy(v.handle, policy) then
            ids[#ids + 1] = v.id
        end
    end
    if #ids > 0 and lastBoostPolicy ~= policy then
        lastBoostPolicy = policy
        emit(events, "vehicle.match.boost_policy_changed", {
            round = round, phase = phase, policy = policy,
            vehicle_ids = ids, vehicle_count = #ids,
        })
    end
end

local function snapshotState()
    local out = {}
    for k, v in pairs(state) do out[k] = v end
    return out
end

local function commit(events, tick)
    local newState = snapshotState()
    newState.phase_timer_seconds = round3((tonumber(state.phase_timer_ticks) or 0) / 60.0)
    newState.regulation_seconds = round3((tonumber(state.regulation_ticks) or 0) / 60.0)
    newState.overtime_seconds = round3((tonumber(state.overtime_ticks) or 0) / 60.0)
    if mimita.mode.commit(revision, newState, events) then
        revision = revision + 1
        state = newState
        return true
    end
    local mr = mimita.mode.read()
    if mr then revision = tonumber(mr.revision) or revision end
    return false
end

local function enterPhase(newPhase, durationTicks, tick, events, reason)
    local from = state.phase
    local previousStart = tonumber(state.phase_tick) or tick
    state.phase = newPhase
    state.phase_timer_ticks = durationTicks
    state.phase_tick = tick
    epoch = epoch + 1
    state.epoch = epoch
    emit(events, "vehicle.match.phase_changed", {
        round = state.round, from = from, to = newPhase,
        epoch = epoch, tick = tick, reason = reason or "timer",
        elapsed_ticks = tick - previousStart,
        phase_timer_seconds = round3(durationTicks / 60.0),
    })
end

local function announce(events, text, seconds, tick, kind, extra)
    state.announcement = text
    state.announcement_timer = seconds
    local fields = {round = state.round, phase = state.phase, tick = tick,
                    text = text, seconds = seconds, kind = kind or "info"}
    if extra then
        for k, v in pairs(extra) do fields[k] = v end
    end
    emit(events, "vehicle.match.announcement", fields)
    mimita.ui.announce(text, seconds)
end

local function initState()
    state = {
        match_mode = "vehicle_match",
        map = "rl_arena",
        round = 1,
        epoch = 0,
        phase = PHASE_INTERMISSION,
        phase_timer_ticks = INTERMISSION_TICKS,
        phase_timer_seconds = INTERMISSION_TICKS / 60.0,
        phase_tick = 0,
        blue_score = 0,
        orange_score = 0,
        regulation_ticks = REGULATION_TICKS,
        regulation_seconds = REGULATION_TICKS / 60.0,
        overtime = false,
        overtime_ticks = 0,
        overtime_seconds = 0.0,
        winner_team = "",
        winner_reason = "",
        announcement = "",
        announcement_timer = 0.0,
        round_complete_seconds = 3.0,
        blue_participants = 0,
        orange_participants = 0,
        last_goal_id = "",
        last_scorer = "",
    }
    epoch = 0
    stats = freshTeamStats()
    lastBoostPolicy = nil
    lastTouch = nil
    lastTouchPollTick = 0
    lastGoalSerial = 0
    touchSerial = 0
    lastShotThreat = nil
    passAttempt = nil
    teamSnapshot = {}
    participantSet = {}
    lastTeamSeen = {}
    initializedEventPending = true
end

local function loadOrInit()
    local mr = mimita.mode.read()
    local saved = mr and mr.state
    revision = mr and tonumber(mr.revision) or 0
    if type(saved) == "table" and type(saved.phase) == "string" then
        state = saved
        state.round = tonumber(state.round) or 1
        state.blue_score = tonumber(state.blue_score) or 0
        state.orange_score = tonumber(state.orange_score) or 0
        state.regulation_ticks = tonumber(state.regulation_ticks) or REGULATION_TICKS
        state.overtime = state.overtime == true
        state.overtime_ticks = tonumber(state.overtime_ticks) or 0
        state.phase_timer_ticks = tonumber(state.phase_timer_ticks) or INTERMISSION_TICKS
        state.epoch = tonumber(state.epoch) or 0
        state.match_mode = "vehicle_match"
        state.map = "rl_arena"
        if state.phase == PHASE_ROUND_COMPLETE then
            state.phase = PHASE_INTERMISSION
            state.phase_timer_ticks = INTERMISSION_TICKS
            state.phase_tick = 0
        end
        epoch = state.epoch
        stats = freshTeamStats()
        initialized = true
    else
        initState()
        initialized = true
    end
end

local function beginIntermission(tick, events, reason)
    enterPhase(PHASE_INTERMISSION, INTERMISSION_TICKS, tick, events, reason or "round_reset")
    state.phase_timer_ticks = INTERMISSION_TICKS
    state.announcement = ""
    state.announcement_timer = 0.0
    local vehicles = readAllVehicles(mimita.vehicle.bot_config())
    local blue, orange = splitParticipants(vehicles)
    local participants = {}
    for _, v in ipairs(blue) do participants[#participants + 1] = v end
    for _, v in ipairs(orange) do participants[#participants + 1] = v end
    setBoostPolicyAll(participants, "infinite", events, state.round, PHASE_INTERMISSION)
    setGates(participants, false)
    state.blue_participants = #blue
    state.orange_participants = #orange
    if tick > 0 then
        emit(events, "vehicle.match.round_started", {
            round = state.round, tick = tick,
            blue_participants = #blue, orange_participants = #orange,
        })
    end
end

local function placeKickoff(tick, events)
    local cfg = mimita.vehicle.bot_config()
    local vehicles = readAllVehicles(cfg)
    local blue, orange = splitParticipants(vehicles)
    teamSnapshot = {}
    participantSet = {}
    local participants, blueHandles, orangeHandles = {}, {}, {}
    for i, v in ipairs(blue) do
        local spot = kickoffSpot("blue", i)
        mimita.vehicle.reset(v.handle, spot)
        mimita.vehicle.set_input_gate(v.handle, true)
        teamSnapshot[v.key] = "blue"
        participantSet[v.key] = true
        participants[#participants + 1] = v
        blueHandles[#blueHandles + 1] = v.id
    end
    for i, v in ipairs(orange) do
        local spot = kickoffSpot("orange", i)
        mimita.vehicle.reset(v.handle, spot)
        mimita.vehicle.set_input_gate(v.handle, true)
        teamSnapshot[v.key] = "orange"
        participantSet[v.key] = true
        participants[#participants + 1] = v
        orangeHandles[#orangeHandles + 1] = v.id
    end
    mimita.ball.reset({position = BALL_SPAWN})
    lastTouch = nil
    passAttempt = nil
    lastShotThreat = nil
    lastTouchPollTick = 0
    setBoostPolicyAll(participants, "normal", events, state.round, PHASE_KICKOFF)
    state.blue_participants = #blue
    state.orange_participants = #orange
    return participants, blue, orange, blueHandles, orangeHandles
end

local function startKickoff(tick, events, reason)
    local cfg = mimita.vehicle.bot_config()
    local vehicles = readAllVehicles(cfg)
    local blue, orange = splitParticipants(vehicles)
    if #blue == 0 and #orange == 0 then
        emit(events, "vehicle.match.kickoff_waiting", {
            round = state.round, tick = tick, reason = "no_participants",
        })
        beginIntermission(tick, events, "waiting_for_participants")
        return false
    end
    local participants, _, _, blueHandles, orangeHandles = placeKickoff(tick, events)
    state.kickoff_regulation_ticks = tonumber(state.regulation_ticks) or 0
    state.kickoff_overtime_ticks = tonumber(state.overtime_ticks) or 0
    enterPhase(PHASE_KICKOFF, KICKOFF_TICKS, tick, events, reason or "kickoff")
    state.phase_timer_ticks = KICKOFF_TICKS
    emit(events, "vehicle.match.kickoff_started", {
        round = state.round, epoch = epoch, tick = tick,
        overtime = state.overtime == true,
        blue_participants = #blue, orange_participants = #orange,
        participants = #participants,
        blue_handles = blueHandles, orange_handles = orangeHandles,
        phase_timer_seconds = round3(KICKOFF_TICKS / 60.0),
        regulation_ticks = tonumber(state.regulation_ticks) or 0,
        regulation_seconds = round3((tonumber(state.regulation_ticks) or 0) / 60.0),
        frozen = true,
    })
    return true
end

local function applyLabSetup(tick, events, blue, orange, cfg)
    local mr = mimita.mode.read()
    local lab = mr and tostring(mr.lab_setup or "") or ""
    if lab == "" or lab == labApplied then return end
    labApplied = lab
    local function botIn(list, ownerId)
        for _, v in ipairs(list) do
            if tonumber(v.controller_id) == ownerId then return v end
        end
        return list[1]
    end
    local scoring = string.sub(lab, 1, 5) == "score"
    local defending = string.sub(lab, 1, 4) == "save"
    local adaptive = string.sub(lab, 1, 5) == "adapt"
    if not scoring and not defending and not adaptive then return end
    local target = nil
    local counterfactual = string.sub(lab, 1, 12) == "save_counter"
    if not counterfactual then
        target = botIn(orange, 2001)
    end
    -- Isolate the controlled scenario from other participants: keep every
    -- non-target vehicle away from the ball corridor, then place the single
    -- active vehicle/ball pair. Never applies after ACTIVE begins.
    local function parkOthers(skip, sideY, baseX)
        for i, v in ipairs(blue) do
            if v ~= skip then
                mimita.vehicle.reset(v.handle, {
                    x = baseX, y = sideY + i * 4.0, z = 0.35,
                    pitch = 0.0, yaw = 0.0, roll = 0.0,
                })
            end
        end
        for i, v in ipairs(orange) do
            if v ~= skip then
                mimita.vehicle.reset(v.handle, {
                    x = baseX, y = sideY - i * 4.0, z = 0.35,
                    pitch = 0.0, yaw = math.pi, roll = 0.0,
                })
            end
        end
    end
    if scoring and target then
        parkOthers(target, 22.0, 8.0)
        mimita.vehicle.reset(target.handle, {
            x = -45.0, y = 0.0, z = 0.35, pitch = 0.0, yaw = math.pi, roll = 0.0,
        })
        mimita.ball.reset({
            position = {-48.5, 0.0, 0.9525},
            velocity = {0.0, 0.0, 0.0},
        })
    elseif defending and target then
        parkOthers(target, 22.0, 8.0)
        mimita.vehicle.reset(target.handle, {
            x = 44.0, y = 0.0, z = 0.35, pitch = 0.0, yaw = math.pi, roll = 0.0,
        })
        mimita.ball.reset({
            position = {20.0, 0.0, 0.9525},
            velocity = {22.0, 0.0, 0.0},
        })
    elseif adaptive and target then
        -- Paired dynamic-adaptation initial conditions: different ball
        -- position/velocity and distinct teammate/opponent positions while
        -- the target Whiskers V5 bot starts from the same pose.
        if lab == "adapt_a" then
            parkOthers(target, 24.0, 8.0)
        else
            parkOthers(target, -24.0, -8.0)
        end
        mimita.vehicle.reset(target.handle, {
            x = -45.0, y = 0.0, z = 0.35, pitch = 0.0, yaw = math.pi, roll = 0.0,
        })
        if lab == "adapt_a" then
            mimita.ball.reset({
                position = {-48.5, 1.5, 0.9525},
                velocity = {0.0, 0.0, 0.0},
            })
        else
            mimita.ball.reset({
                position = {-47.0, 2.5, 0.9525},
                velocity = {0.5, 0.0, 0.0},
            })
        end
    elseif counterfactual then
        -- Same threat trajectory, no orange defender on the path.
        parkOthers(nil, 22.0, -40.0)
        mimita.ball.reset({
            position = {20.0, 0.0, 0.9525},
            velocity = {22.0, 0.0, 0.0},
        })
    end
    lastTouch = nil
    passAttempt = nil
    lastShotThreat = nil
    lastTouchPollTick = 0
    emit(events, "vehicle.match.lab_applied", {
        round = state.round, phase = state.phase, tick = tick, preset = lab,
        team = target and target.team or "none",
        scorer_vehicle_id = target and target.id or 0,
        scorer_name = target and target.name or "",
        model_id = target and target.model or "",
    })
end

local function releaseKickoff(tick, events)
    local cfg = mimita.vehicle.bot_config()
    local vehicles = readAllVehicles(cfg)
    local blue, orange = splitParticipants(vehicles)
    applyLabSetup(tick, events, blue, orange, cfg)
    local released = {}
    for _, v in ipairs(vehicles) do
        if participantSet[v.key] then
            if mimita.vehicle.set_input_gate(v.handle, false) then
                released[#released + 1] = v.id
            end
        end
    end
    for _, v in ipairs(vehicles) do
        if not participantSet[v.key] and (v.team == "blue" or v.team == "orange") then
            mimita.vehicle.set_input_gate(v.handle, false)
        end
    end
    state.phase_timer_ticks = 0
    local releasedEpoch = epoch + 1
    emit(events, "vehicle.match.kickoff_released", {
        round = state.round, epoch = releasedEpoch, tick = tick,
        release_tick = tick, same_tick = true,
        overtime = state.overtime == true, participants = #released,
        handles = released,
        regulation_ticks_unchanged =
            (tonumber(state.kickoff_regulation_ticks) or 0) ==
            (tonumber(state.regulation_ticks) or 0),
        overtime_ticks_unchanged =
            (tonumber(state.kickoff_overtime_ticks) or 0) ==
            (tonumber(state.overtime_ticks) or 0),
        regulation_seconds = round3((tonumber(state.regulation_ticks) or 0) / 60.0),
    })
    enterPhase(PHASE_ACTIVE, 0, tick, events,
        state.overtime and "overtime_kickoff_go" or "kickoff_go")
    state.phase_timer_ticks = 0
end

local lastHudBlue, lastHudOrange, lastHudRound = nil, nil, nil
local lastHudPhase, lastHudOvertime = nil, nil

local function logHudSnapshot(events, tick)
    local signatureChanged = state.phase ~= lastHudPhase or
        state.blue_score ~= lastHudBlue or state.orange_score ~= lastHudOrange or
        state.round ~= lastHudRound or (state.overtime == true) ~= lastHudOvertime
    if tick - lastHudLogTick < 60 and not signatureChanged then return end
    lastHudLogTick = tick
    lastHudPhase = state.phase
    lastHudBlue = state.blue_score
    lastHudOrange = state.orange_score
    lastHudRound = state.round
    lastHudOvertime = state.overtime == true
    emit(events, "vehicle.match.hud_snapshot", {
        round = state.round, phase = state.phase, epoch = epoch, tick = tick,
        blue_score = state.blue_score, orange_score = state.orange_score,
        regulation_seconds = round3((tonumber(state.regulation_ticks) or 0) / 60.0),
        phase_timer_seconds = round3((tonumber(state.phase_timer_ticks) or 0) / 60.0),
        overtime = state.overtime == true,
        overtime_seconds = round3((tonumber(state.overtime_ticks) or 0) / 60.0),
        announcement = state.announcement or "",
        winner_team = state.winner_team or "",
        blue_participants = state.blue_participants or 0,
        orange_participants = state.orange_participants or 0,
        blue_stats = stats.blue,
        orange_stats = stats.orange,
    })
end

local function logTeamState(tick, events, vehicles, ballObs)
    if tick - lastTeamLogTick < 60 then return end
    lastTeamLogTick = tick
    local bp = ballObs.position or {0, 0, 0}
    local bluePos, orangePos = {}, {}
    for _, v in ipairs(vehicles) do
        if v.team == "blue" or v.team == "orange" then
            local p = v.pos or {0, 0, 0}
            local dx = (bp[1] or 0.0) - (p[1] or 0.0)
            local dy = (bp[2] or 0.0) - (p[2] or 0.0)
            local dz = (bp[3] or 0.0) - (p[3] or 0.0)
            local bd = math.sqrt(dx*dx + dy*dy + dz*dz)
            local nearest = -1.0
            for _, m in ipairs(vehicles) do
                if m.id ~= v.id and m.team == v.team then
                    local q = m.pos or {0, 0, 0}
                    local tx = (p[1] or 0.0) - (q[1] or 0.0)
                    local ty = (p[2] or 0.0) - (q[2] or 0.0)
                    local tz = (p[3] or 0.0) - (q[3] or 0.0)
                    local d = math.sqrt(tx*tx + ty*ty + tz*tz)
                    if nearest < 0.0 or d < nearest then nearest = d end
                end
            end
            local entry = {
                vehicle_id = v.id, participant_id = v.participant_id,
                name = v.name, controller_type = v.controller,
                model_id = v.model or "", position = vecJson(p),
                distance_to_ball_m = round3(bd),
                nearest_teammate_distance_m = nearest >= 0.0 and round3(nearest) or -1.0,
            }
            if v.team == "blue" then bluePos[#bluePos + 1] = entry
            else orangePos[#orangePos + 1] = entry end
        end
    end
    emit(events, "vehicle.match.team_positioning", {
        round = state.round, phase = state.phase, tick = tick,
        ball_position = vecJson(bp), blue = bluePos, orange = orangePos,
    })
    emit(events, "vehicle.match.team_stats", {
        round = state.round, phase = state.phase, tick = tick, snapshot = true,
        blue = stats.blue, orange = stats.orange,
    })
end

local function processTouch(tick, vehicles, ballObs, events, prevBall)
    if state.phase ~= PHASE_ACTIVE then return end
    local netId = tonumber(ballObs.last_touched_vehicle_network_id) or 0
    local touchTick = tonumber(ballObs.last_touch_tick) or 0
    if touchTick <= 0 or netId == 0 or touchTick == lastTouchPollTick then return end
    lastTouchPollTick = touchTick
    local toucher = nil
    for _, v in ipairs(vehicles) do
        local cn = tonumber(v.obs.chassis_network_id) or 0
        if cn == netId then toucher = v break end
    end
    if not toucher then return end
    if teamSnapshot[toucher.key] == nil then return end
    local activeTeam = teamSnapshot[toucher.key]
    if activeTeam ~= "blue" and activeTeam ~= "orange" then return end
    touchSerial = touchSerial + 1
    local pos = vecJson(ballObs.position or {0, 0, 0})
    local vel = vecJson(ballObs.velocity or {0, 0, 0})
    local speed = math.sqrt((vel[1]*vel[1]) + (vel[2]*vel[2]) + (vel[3]*vel[3]))
    emit(events, "vehicle.ball.touch", {
        round = state.round, phase = state.phase, tick = tick,
        touch_id = touchSerial, vehicle_id = toucher.id,
        participant_id = toucher.participant_id, team = activeTeam,
        controller_owner = toucher.controller_id, controller_type = toucher.controller,
        model_id = toucher.model or "", name = toucher.name,
        ball_id = "arena-ball", ball_position = pos, ball_velocity = vel,
    })
    local st = getStats(activeTeam)
    st.touches = st.touches + 1
    local prev = lastTouch
    local bx = (ballObs.position and ballObs.position[1]) or 0.0
    local ownDirection = (activeTeam == "blue") and 1.0 or -1.0
    if bx * ownDirection >= 0.0 then
        st.attack_touches = st.attack_touches + 1
    else
        st.defense_touches = st.defense_touches + 1
    end
    -- Recovery: possession regained from the opposing team.
    if prev and prev.team ~= activeTeam then
        st.recoveries = st.recoveries + 1
    end
    -- Double commit: another teammate is also contesting the ball at this touch.
    for _, mate in ipairs(vehicles) do
        if mate.id ~= toucher.id and teamSnapshot[mate.key] == activeTeam then
            local bp = ballObs.position or {0, 0, 0}
            local mp = mate.obs.position or {0, 0, 0}
            local dx = (bp[1] or 0.0) - (mp[1] or 0.0)
            local dy = (bp[2] or 0.0) - (mp[2] or 0.0)
            local dz = (bp[3] or 0.0) - (mp[3] or 0.0)
            if (dx*dx + dy*dy + dz*dz) <= 25.0 then
                st.double_commits = st.double_commits + 1
                break
            end
        end
    end
    -- Pass completion happens when a different teammate receives the attempt.
    if passAttempt and passAttempt.team == activeTeam and
       passAttempt.to_vehicle == toucher.id and
       (tick - passAttempt.tick) <= 180 then
        st.passes = st.passes + 1
        emit(events, "vehicle.match.pass", {
            round = state.round, phase = state.phase, tick = tick,
            result = "completed", pass_attempt_id = passAttempt.id,
            from_vehicle_id = passAttempt.from_vehicle, to_vehicle_id = toucher.id,
            team = activeTeam, from_name = passAttempt.from_name, to_name = toucher.name,
            age_ticks = tick - passAttempt.tick,
        })
        passAttempt = nil
    elseif passAttempt and (tick - passAttempt.tick) > 180 then
        passAttempt = nil
    end
    -- New pass attempt: teammate touched after a teammate's prior touch and a
    -- different teammate is within 14 m of the new ball position.
    if prev and prev.team == activeTeam and prev.vehicle_id ~= toucher.id then
        local receiver = nil
        local bestD = 196.0
        local bp = ballObs.position or {0, 0, 0}
        for _, mate in ipairs(vehicles) do
            if mate.id ~= toucher.id and teamSnapshot[mate.key] == activeTeam then
                local mp = mate.obs.position or {0, 0, 0}
                local dx = (bp[1] or 0.0) - (mp[1] or 0.0)
                local dy = (bp[2] or 0.0) - (mp[2] or 0.0)
                local dz = (bp[3] or 0.0) - (mp[3] or 0.0)
                local d2 = dx*dx + dy*dy + dz*dz
                if d2 < bestD then bestD = d2; receiver = mate end
            end
        end
        if receiver then
            st.pass_attempts = st.pass_attempts + 1
            passAttempt = {
                id = "pass-" .. tostring(state.round) .. "-" .. tostring(touchSerial),
                team = activeTeam, from_vehicle = toucher.id,
                from_name = toucher.name, to_vehicle = receiver.id,
                tick = tick,
            }
            emit(events, "vehicle.match.pass", {
                round = state.round, phase = state.phase, tick = tick,
                result = "attempt", pass_attempt_id = passAttempt.id,
                from_vehicle_id = toucher.id, to_vehicle_id = receiver.id,
                team = activeTeam, from_name = toucher.name, to_name = receiver.name,
            })
        end
    end
    -- Shot on target and save detection from real ball trajectory.
    local oppDefender = (activeTeam == "blue") and "orange" or "blue"
    local threat, timeToGoal = isShotOnGoal(ballObs.position or {0,0,0},
        ballObs.velocity or {0,0,0}, oppDefender)
    if threat then
        emit(events, "vehicle.match.shot_on_target", {
            round = state.round, phase = state.phase, tick = tick,
            shot_id = touchSerial, touch_id = touchSerial,
            vehicle_id = toucher.id, participant_id = toucher.participant_id,
            team = activeTeam, controller_type = toucher.controller,
            controller_owner = toucher.controller_id, model_id = toucher.model or "",
            name = toucher.name, ball_position = pos, ball_velocity = vel,
            time_to_goal_seconds = round3(timeToGoal),
            blue_score = state.blue_score, orange_score = state.orange_score,
        })
        lastShotThreat = {team = activeTeam, tick = tick, speed = round3(speed),
                          vehicle_id = toucher.id, shot_id = touchSerial}
    else
        -- Defensive save: the ball's real pre-contact trajectory from the
        -- previous observed physics state (or a recent opposing shot threat)
        -- was heading into this team's goal and after contact is not.
        local incomingFromSnapshot = prevBall ~= nil and
            isShotOnGoal(prevBall.position or {0, 0, 0},
                         prevBall.velocity or {0, 0, 0}, activeTeam)
        local incomingFromTouch = lastShotThreat ~= nil and
            lastShotThreat.team ~= activeTeam and
            (tick - lastShotThreat.tick) <= 180
        if incomingFromSnapshot or incomingFromTouch then
            local stillThreat = isShotOnGoal(ballObs.position or {0,0,0},
                ballObs.velocity or {0,0,0}, activeTeam)
            if not stillThreat then
                local incomingSpeed = 0.0
                if prevBall and prevBall.velocity then
                    local pv = prevBall.velocity
                    incomingSpeed = math.sqrt((pv[1] or 0)^2 + (pv[2] or 0)^2 + (pv[3] or 0)^2)
                end
                st.saves = st.saves + 1
                emit(events, "vehicle.match.save", {
                    round = state.round, phase = state.phase, tick = tick,
                    save_id = touchSerial, touch_id = touchSerial,
                    vehicle_id = toucher.id, participant_id = toucher.participant_id,
                    team = activeTeam, controller_type = toucher.controller,
                    controller_owner = toucher.controller_id, model_id = toucher.model or "",
                    name = toucher.name, ball_position = pos, ball_velocity = vel,
                    incoming_team = (activeTeam == "blue") and "orange" or "blue",
                    incoming_tick = prevBall and prevBall.tick or
                        (lastShotThreat and lastShotThreat.tick or tick),
                    incoming_position = prevBall and prevBall.position or nil,
                    incoming_velocity = prevBall and prevBall.velocity or nil,
                    incoming_vehicle_id = lastShotThreat and lastShotThreat.vehicle_id or 0,
                    original_speed_mps = round3(incomingSpeed > 0 and incomingSpeed or
                        (lastShotThreat and lastShotThreat.speed or 0.0)),
                    resulting_speed_mps = round3(speed),
                })
                lastShotThreat = nil
            end
        end
    end
    if lastShotThreat and (tick - lastShotThreat.tick) > 240 then
        lastShotThreat = nil
    end
    lastTouch = {
        vehicle_id = toucher.id, participant_id = toucher.participant_id,
        name = toucher.name, team = activeTeam, controller = toucher.controller,
        controller_id = toucher.controller_id, model = toucher.model,
        tick = tick, touch_id = touchSerial,
    }
end

local function processGoal(tick, ballObs, events)
    local serial = tonumber(ballObs.goal_serial) or 0
    if serial <= lastGoalSerial then return false end
    lastGoalSerial = serial
    local goalId = tostring(ballObs.goal_id or "")
    local scoringTeamIdx = tonumber(ballObs.goal_scoring_team) or -1
    local scoringTeam = teamNameFromIdx(scoringTeamIdx)
    local goalTeamIdx = tonumber(ballObs.goal_team) or -1
    local goalTeam = teamNameFromIdx(goalTeamIdx)
    local pos = vecJson(ballObs.position or {0, 0, 0})
    local vel = vecJson(ballObs.velocity or {0, 0, 0})
    if goalId ~= "blue_goal" and goalId ~= "orange_goal" then
        emit(events, "vehicle.goal.rejected", {
            round = state.round, phase = state.phase, tick = tick,
            goal_id = goalId, scoring_team = scoringTeam, goal_team = goalTeam,
            reason = "unknown_goal_id", phase_epoch = epoch + 1,
            ball_position = pos, ball_velocity = vel,
        })
        return false
    end
    if state.phase ~= PHASE_ACTIVE then
        emit(events, "vehicle.goal.rejected", {
            round = state.round, phase = state.phase, tick = tick,
            goal_id = goalId, scoring_team = scoringTeam, goal_team = goalTeam,
            reason = "phase_not_active", phase_epoch = epoch + 1,
            ball_position = pos, ball_velocity = vel,
        })
        if state.phase == PHASE_INTERMISSION then
            mimita.ball.reset({position = BALL_SPAWN})
        end
        return false
    end
    if scoringTeamIdx ~= 0 and scoringTeamIdx ~= 1 then
        emit(events, "vehicle.goal.rejected", {
            round = state.round, phase = state.phase, tick = tick,
            goal_id = goalId, scoring_team = scoringTeam, goal_team = goalTeam,
            reason = "invalid_goal_team", phase_epoch = epoch + 1,
        })
        return false
    end
    local scorerName = "Unknown"
    local scorerVehicleId, scorerParticipantId = 0, 0
    local scorerTeam, scorerController, scorerModel = "", "none", ""
    local ownGoal, touchId = false, 0
    if lastTouch then
        scorerName = lastTouch.name or scorerName
        scorerVehicleId = lastTouch.vehicle_id or 0
        scorerParticipantId = lastTouch.participant_id or 0
        scorerTeam = lastTouch.team or ""
        scorerController = lastTouch.controller or "none"
        scorerModel = lastTouch.model or ""
        touchId = lastTouch.touch_id or 0
        ownGoal = (scorerTeam ~= "" and scorerTeam ~= scoringTeam)
    end
    if scoringTeamIdx == 0 then
        state.blue_score = (tonumber(state.blue_score) or 0) + 1
    else
        state.orange_score = (tonumber(state.orange_score) or 0) + 1
    end
    state.last_goal_id = goalId
    state.last_scorer = scorerName
    local st = getStats(scoringTeam)
    if not ownGoal then st.goals = st.goals + 1 end
    local display = ownGoal and (scorerName .. " (OWN GOAL)") or scorerName
    emit(events, "vehicle.goal.accepted", {
        round = state.round, phase = state.phase, tick = tick,
        goal_id = goalId, goal_team = goalTeam,
        scoring_team = scoringTeam, scorer_name = scorerName,
        scorer_vehicle_id = scorerVehicleId,
        scorer_participant_id = scorerParticipantId,
        scorer_team = scorerTeam, scorer_controller = scorerController,
        model_id = scorerModel, own_goal = ownGoal, touch_id = touchId,
        phase_epoch = epoch + 1,
        blue_score = state.blue_score, orange_score = state.orange_score,
        ball_position = pos, ball_velocity = vel,
    })
    emit(events, "vehicle.match.goal", {
        round = state.round, phase = state.phase, tick = tick,
        goal_id = goalId, scoring_team = scoringTeam, scorer_name = scorerName,
        scorer_vehicle_id = scorerVehicleId, own_goal = ownGoal,
        touch_id = touchId, blue_score = state.blue_score,
        orange_score = state.orange_score, phase_epoch = epoch + 1,
    })
    local winnerNow = state.overtime == true
    announce(events, display .. " SCORED!", 1.0, tick, "goal", {
        scoring_team = scoringTeam, scorer_name = scorerName, own_goal = ownGoal,
    })
    enterPhase(PHASE_GOAL, GOAL_TICKS, tick, events, "goal")
    state.phase_timer_ticks = GOAL_TICKS
    state.pending_overtime_winner = winnerNow
    state.pending_scoring_team = scoringTeam
    state.announcement_timer = 1.0
    return true
end

local function finishRound(winnerTeam, reason, tick, events)
    state.winner_team = winnerTeam or ""
    state.winner_reason = reason or "regulation"
    local finalBlue = tonumber(state.blue_score) or 0
    local finalOrange = tonumber(state.orange_score) or 0
    emit(events, "vehicle.match.winner", {
        round = state.round, tick = tick, winner_team = state.winner_team,
        blue_score = finalBlue, orange_score = finalOrange,
        reason = state.winner_reason, overtime = state.overtime == true,
    })
    local winnerLabel = (winnerTeam == "blue" and "BLUE") or
        ((winnerTeam == "orange" and "ORANGE") or "DRAW")
    announce(events, "ROUND " .. tostring(state.round) .. " COMPLETE - " ..
        winnerLabel .. " WINS " .. tostring(finalBlue) .. "-" .. tostring(finalOrange),
        3.0, tick, "winner", {
        winner_team = state.winner_team, blue_score = finalBlue, orange_score = finalOrange,
    })
    emit(events, "vehicle.match.team_stats", {
        round = state.round, tick = tick, blue = stats.blue, orange = stats.orange,
    })
    enterPhase(PHASE_ROUND_COMPLETE, ROUND_COMPLETE_TICKS, tick, events, reason)
    state.phase_timer_ticks = ROUND_COMPLETE_TICKS
    state.round_complete_seconds = 3.0
    state.announcement_timer = 3.0
end

local function advanceIntermission(dt, tick, events, cfg)
    local vehicles = readAllVehicles(cfg)
    local blue, orange = splitParticipants(vehicles)
    local participants = {}
    for _, v in ipairs(blue) do participants[#participants + 1] = v end
    for _, v in ipairs(orange) do participants[#participants + 1] = v end
    setBoostPolicyAll(participants, "infinite", events, state.round, PHASE_INTERMISSION)
    state.blue_participants = #blue
    state.orange_participants = #orange
    -- Default Vehicle Match is 1 human blue vs 1 Whiskers orange. Hold the
    -- 10 s intermission clock until the local human is actually seated so a
    -- slow client startup cannot miss the first kickoff/intermission window.
    if cfg and (cfg.auto == true or cfg.wait_for_human == true) then
        local humanSeen = false
        for _, v in ipairs(vehicles) do
            if v.controller == "human" then humanSeen = true break end
        end
        if not humanSeen then
            if not waitingForHumanLogged then
                waitingForHumanLogged = true
                emit(events, "vehicle.match.waiting_for_human", {
                    round = state.round, tick = tick,
                    reason = "default_1v1_human_not_seated",
                    blue_participants = #blue, orange_participants = #orange,
                })
            end
            return
        end
        waitingForHumanLogged = false
    end
    state.phase_timer_ticks = (tonumber(state.phase_timer_ticks) or 0) - dt
    if state.phase_timer_ticks <= 0 then
        setBoostPolicyAll(participants, "normal", events, state.round, PHASE_KICKOFF)
        startKickoff(tick, events, "intermission_expired")
    end
end

local function advanceKickoff(dt, tick, events)
    state.phase_timer_ticks = (tonumber(state.phase_timer_ticks) or 0) - dt
    if state.phase_timer_ticks <= 0 then
        releaseKickoff(tick, events)
    end
end

local function advanceActive(dt, tick, events, vehicles, ballObs, cfg, soakUntilRound, prevBall)
    processTouch(tick, vehicles, ballObs, events, prevBall)
    if processGoal(tick, ballObs, events) then return end
    if soakUntilRound > 0 and state.round <= soakUntilRound and
       soakLaunchRound ~= state.round then
        -- Accelerated continuous-round verification only: launch the ball from a
        -- controlled starting pose toward alternating goals. Native physics
        -- must still carry it across the goal boundary for Lua to accept a goal.
        soakLaunchRound = state.round
        -- Launch toward the orange goal so blue scores (deterministic one-goal
        -- round cycling; blue_goal scoring is covered by the AI scoring lab).
        local pose = {position = {51.9, 0.0, 2.0}, velocity = {30.0, 0.0, 0.0}}
        mimita.ball.reset(pose)
        emit(events, "vehicle.match.soak_ball_launch", {
            round = state.round, tick = tick,
            target_team = "blue",
            soak_until_round = soakUntilRound,
        })
    end
    if state.overtime then
        state.overtime_ticks = (tonumber(state.overtime_ticks) or 0) + dt
    else
        state.regulation_ticks = (tonumber(state.regulation_ticks) or REGULATION_TICKS) - dt
        if state.regulation_ticks < 0 then state.regulation_ticks = 0 end
        if state.regulation_ticks <= 0 then
            local b = tonumber(state.blue_score) or 0
            local o = tonumber(state.orange_score) or 0
            if b > o then
                finishRound("blue", "regulation_time", tick, events)
            elseif o > b then
                finishRound("orange", "regulation_time", tick, events)
            else
                state.overtime = true
                state.overtime_ticks = 0
                state.regulation_ticks = 0
                emit(events, "vehicle.match.overtime_started", {
                    round = state.round, tick = tick,
                    blue_score = b, orange_score = o,
                    regulation_ticks = 0, phase_epoch = epoch + 1,
                })
                announce(events, "OVERTIME", 2.0, tick, "overtime")
                startKickoff(tick, events, "overtime_start")
                state.phase_timer_ticks = KICKOFF_TICKS
            end
        end
    end
end

local function advanceGoal(dt, tick, events, ballObs)
    local serial = tonumber(ballObs.goal_serial) or 0
    if serial > lastGoalSerial then
        lastGoalSerial = serial
        local rejectedId = tostring(ballObs.goal_id or "")
        emit(events, "vehicle.goal.rejected", {
            round = state.round, phase = state.phase, tick = tick,
            goal_id = rejectedId,
            scoring_team = teamNameFromIdx(tonumber(ballObs.goal_scoring_team) or -1),
            reason = (rejectedId ~= "blue_goal" and rejectedId ~= "orange_goal")
                and "unknown_goal_id" or "goal_announcement_active",
            phase_epoch = epoch + 1,
        })
    end
    state.phase_timer_ticks = (tonumber(state.phase_timer_ticks) or 0) - dt
    state.announcement_timer = math.max(0.0, state.phase_timer_ticks / 60.0)
    if state.phase_timer_ticks <= 0 then
        local wasOvertimeWinner = state.pending_overtime_winner == true
        local scoringTeam = state.pending_scoring_team or ""
        state.pending_overtime_winner = false
        state.pending_scoring_team = ""
        state.announcement = ""
        state.announcement_timer = 0.0
        if wasOvertimeWinner then
            finishRound(scoringTeam, "overtime_goal", tick, events)
        else
            startKickoff(tick, events, "goal_reset")
            state.phase_timer_ticks = KICKOFF_TICKS
        end
    end
end

local function advanceRoundComplete(dt, tick, events)
    state.phase_timer_ticks = (tonumber(state.phase_timer_ticks) or 0) - dt
    state.announcement_timer = math.max(0.0, state.phase_timer_ticks / 60.0)
    if state.phase_timer_ticks <= 0 then
        local completedRound = tonumber(state.round) or 1
        local completedWinner = state.winner_team or ""
        local completedBlue = tonumber(state.blue_score) or 0
        local completedOrange = tonumber(state.orange_score) or 0
        emit(events, "vehicle.match.round_completed", {
            round = completedRound, tick = tick,
            winner_team = completedWinner,
            blue_score = completedBlue, orange_score = completedOrange,
            reason = state.winner_reason or "regulation",
        })
        if completedRound >= 4294967295 then
            emit(events, "vehicle.match.round_limit_reached", {
                round = completedRound, tick = tick, fault = true,
            })
            state.phase_timer_ticks = ROUND_COMPLETE_TICKS
            return
        end
        state.round = completedRound + 1
        state.blue_score = 0
        state.orange_score = 0
        state.regulation_ticks = REGULATION_TICKS
        state.overtime = false
        state.overtime_ticks = 0
        state.winner_team = ""
        state.winner_reason = ""
        state.announcement = ""
        state.announcement_timer = 0.0
        state.last_goal_id = ""
        state.last_scorer = ""
        stats = freshTeamStats()
        lastTouch = nil
        passAttempt = nil
        lastShotThreat = nil
        beginIntermission(tick, events, "round_reset")
        emit(events, "vehicle.match.round_reset", {
            round = state.round, tick = tick,
            blue_score = state.blue_score, orange_score = state.orange_score,
        })
    end
end

local function stageRosterChanges(tick, events, cfg)
    local key = botConfigKey(cfg)
    if lastConfigKey ~= nil and key ~= lastConfigKey then
        local blueCount = tonumber(cfg.blue and cfg.blue.count) or 0
        local orangeCount = tonumber(cfg.orange and cfg.orange.count) or 0
        local staged = (state.phase ~= PHASE_INTERMISSION and state.phase ~= PHASE_KICKOFF)
        local msg = string.format("Roster %s: BLUE %d bots, ORANGE %d bots",
            staged and "staged for next kickoff" or "applied", blueCount, orangeCount)
        emit(events, "vehicle.match.roster_staged", {
            round = state.round, phase = state.phase, tick = tick,
            blue_bots = blueCount, orange_bots = orangeCount,
            blue_model = tostring(cfg.blue and cfg.blue.model or ""),
            orange_model = tostring(cfg.orange and cfg.orange.model or ""),
            boundary = staged and "next_kickoff" or "intermission",
            applied = not staged,
        })
        mimita.ui.announce(msg, 2.0)
    end
    lastConfigKey = key
end

local function enforceStagedVehicles(tick, events, vehicles)
    if state.phase == PHASE_ACTIVE or state.phase == PHASE_GOAL then
        for _, v in ipairs(vehicles) do
            if (v.team == "blue" or v.team == "orange") and teamSnapshot[v.key] == nil then
                local ctl = controllerKind(v.obs)
                if ctl == "bot" or ctl == "human" then
                    if mimita.vehicle.set_input_gate(v.handle, true) then
                        emit(events, "vehicle.match.roster_staged", {
                            round = state.round, phase = state.phase, tick = tick,
                            vehicle_id = v.id, team = v.team,
                            controller_type = ctl, name = v.name,
                            model_id = v.model or "", boundary = "next_kickoff",
                            applied = false, reason = "added_mid_round",
                        })
                    end
                end
            end
        end
    end
end

local function reflectTeamChanges(tick, events, vehicles)
    for _, v in ipairs(vehicles) do
        local prev = lastTeamSeen[v.key]
        if prev ~= nil and prev ~= v.team then
            local boundaryApply = (state.phase == PHASE_INTERMISSION or
                                   state.phase == PHASE_KICKOFF)
            if not boundaryApply and participantSet[v.key] then
                -- Team switch during active play stages until next kickoff.
                mimita.vehicle.set_input_gate(v.handle, true)
            end
            emit(events, "vehicle.match.team_changed", {
                round = state.round, phase = state.phase, tick = tick,
                vehicle_id = v.id, from = prev, to = v.team,
                name = v.name, controller_type = v.controller,
                model_id = v.model or "", boundary = "next_kickoff",
                applied = boundaryApply,
            })
            if state.phase == PHASE_ACTIVE or state.phase == PHASE_GOAL then
                emit(events, "vehicle.match.roster_staged", {
                    round = state.round, phase = state.phase, tick = tick,
                    vehicle_id = v.id, team = v.team,
                    controller_type = v.controller, name = v.name,
                    model_id = v.model or "", boundary = "next_kickoff",
                    applied = false, reason = "team_changed_mid_round",
                })
            end
            mimita.ui.announce(string.format("%s joined %s", v.name,
                string.upper(v.team)), 2.0)
        end
        lastTeamSeen[v.key] = v.team
    end
end

local function syncNametagLabels(vehicles)
    local labels = {}
    local keys = {}
    for _, v in ipairs(vehicles) do
        local team = v.team
        if (team == "blue" or team == "orange") and v.controller ~= "none" then
            local teamCfg = NAMETAG_CONFIG.teams[team] or NAMETAG_CONFIG.teams.blue
            local chassisId = tonumber(v.obs and v.obs.chassis_network_id) or 0
            local hideForActor = (v.controller == "human") and
                (tonumber(v.controller_id) or 0) or 0
            labels[#labels + 1] = {
                id = "vehicle:" .. tostring(v.id),
                entity_kind = "vehicle",
                entity_id = v.id,
                chassis_network_id = chassisId,
                text = tostring(v.name or ("Vehicle " .. tostring(v.id))),
                tag = team .. "|r" .. tostring(state.round or 1),
                color = teamCfg.color,
                outline = NAMETAG_CONFIG.outline,
                outline_color = NAMETAG_CONFIG.outline_color,
                visible = NAMETAG_CONFIG.enabled == true,
                height_m = NAMETAG_CONFIG.height_m,
                font_scale_near = NAMETAG_CONFIG.font_scale_near,
                font_scale_far = NAMETAG_CONFIG.font_scale_far,
                near_distance_m = NAMETAG_CONFIG.near_distance_m,
                far_distance_m = NAMETAG_CONFIG.far_distance_m,
                max_distance_m = NAMETAG_CONFIG.max_distance_m,
                fade_start_distance_m = NAMETAG_CONFIG.fade_start_distance_m,
                fade_end_distance_m = NAMETAG_CONFIG.fade_end_distance_m,
                min_alpha = NAMETAG_CONFIG.min_alpha,
                hide_for_actor_id = hideForActor,
                hide_local_vehicle = NAMETAG_CONFIG.hide_local_vehicle == true,
            }
            keys[#keys + 1] = string.format("%d:%s:%s:%s:%d:%d:%d", v.id,
                tostring(v.name or ""), team, tostring(v.controller),
                tostring(v.controller_id or 0), chassisId,
                tonumber(state.round or 1) or 1)
        end
    end
    local key = table.concat(keys, ";")
    if lastNametagKey == key then return end
    lastNametagKey = key
    local ok, err = mimita.world.set_labels(labels)
    if not ok then
        -- Retry on the next roster change; never hide gameplay on a failed
        -- presentation update. Native logs the rejection reason.
        lastNametagKey = nil
        mimita.log.warn("vehicle_match world.set_labels failed: " .. tostring(err))
    end
end

local cachedTimeScale = 1
local cachedSoakUntilRound = 0
local timeScalePollTick = -1000
local soakLaunchRound = 0
local function timeScale(tick)
    -- Poll every simulation tick: roster/timescale/soak/lab commands must
    -- take effect immediately even when accelerated phases last a few frames.
    if tick == timeScalePollTick then
        return cachedTimeScale, cachedSoakUntilRound
    end
    timeScalePollTick = tick
    local mr = mimita.mode.read()
    local scale = mr and tonumber(mr.time_scale) or 1
    if scale == nil then scale = 1 end
    if scale < 1 then scale = 1 end
    if scale > 1000 then scale = 1000 end
    cachedTimeScale = scale
    cachedSoakUntilRound = mr and tonumber(mr.soak_until_round) or 0
    if cachedSoakUntilRound == nil then cachedSoakUntilRound = 0 end
    return cachedTimeScale, cachedSoakUntilRound
end

mimita.on_tick(function()
    if not initialized then
        loadOrInit()
        if state == nil then return end
        lastTick = currentTick()
    end
    local tick = currentTick()
    local frameDt = 1
    if lastTick ~= nil then
        frameDt = tick - lastTick
        if frameDt < 0 then frameDt = 0 elseif frameDt > 5 then frameDt = 5 end
    else
        frameDt = 0
    end
    lastTick = tick
    local events = {}
    local cfg = mimita.vehicle.bot_config()
    if initializedEventPending then
        initializedEventPending = false
        local initBlueBots = tonumber(cfg and cfg.blue and cfg.blue.count) or 0
        local initOrangeBots = tonumber(cfg and cfg.orange and cfg.orange.count) or 0
        if cfg and cfg.auto == true then
            initOrangeBots = math.max(initOrangeBots, 1)
        end
        emit(events, "vehicle.match.initialized", {
            mode = "vehicle_match", map = "rl_arena", round = state.round,
            default_blue = "human", default_orange_bot = "whiskers_v5",
            regulation_seconds = 300.0, intermission_seconds = 10.0,
            preset = tostring(cfg and cfg.preset or ""),
            auto = cfg and cfg.auto == true or false,
            blue_bots = initBlueBots,
            orange_bots = initOrangeBots,
        })
        emit(events, "vehicle.match.phase_changed", {
            round = state.round, from = "", to = PHASE_INTERMISSION,
            epoch = epoch, tick = tick,
            phase_timer_seconds = round3(INTERMISSION_TICKS / 60.0),
        })
        emit(events, "vehicle.match.round_started", {round = state.round, tick = tick})
    end
    stageRosterChanges(tick, events, cfg)
    local vehicles = readAllVehicles(cfg)
    reflectTeamChanges(tick, events, vehicles)
    enforceStagedVehicles(tick, events, vehicles)
    syncNametagLabels(vehicles)
    local ballObs = mimita.ball.observe()
    if not ballObs then
        if #events > 0 then commit(events, tick) end
        return
    end
    local scale, soakUntilRound = timeScale(tick)
    local dt = frameDt * scale
    if state.phase ~= PHASE_ACTIVE and state.phase ~= PHASE_GOAL then
        local pendingSerial = tonumber(ballObs.goal_serial) or 0
        if pendingSerial > lastGoalSerial then
            processGoal(tick, ballObs, events)
        end
    end
    if dt > 0 then
        local phase = state.phase
        if phase == PHASE_INTERMISSION then
            advanceIntermission(dt, tick, events, cfg)
        elseif phase == PHASE_KICKOFF then
            advanceKickoff(dt, tick, events)
        elseif phase == PHASE_ACTIVE then
            advanceActive(dt, tick, events, vehicles, ballObs, cfg, soakUntilRound,
                previousBall)
        elseif phase == PHASE_GOAL then
            advanceGoal(dt, tick, events, ballObs)
        elseif phase == PHASE_ROUND_COMPLETE then
            advanceRoundComplete(dt, tick, events)
        end
    end
    if tonumber(state.announcement_timer) and state.announcement_timer > 0 and
       (state.phase == PHASE_INTERMISSION or state.phase == PHASE_KICKOFF or
        state.phase == PHASE_ACTIVE) then
        state.announcement_timer = math.max(0.0, state.announcement_timer - dt / 60.0)
        if state.announcement_timer <= 0.0 then state.announcement = "" end
    end
    if state.phase == PHASE_ACTIVE or state.phase == PHASE_GOAL then
        logTeamState(tick, events, vehicles, ballObs)
    end
    previousBall = {
        tick = tick,
        position = {tonumber(ballObs.position and ballObs.position[1]) or 0.0,
                    tonumber(ballObs.position and ballObs.position[2]) or 0.0,
                    tonumber(ballObs.position and ballObs.position[3]) or 0.0},
        velocity = {tonumber(ballObs.velocity and ballObs.velocity[1]) or 0.0,
                    tonumber(ballObs.velocity and ballObs.velocity[2]) or 0.0,
                    tonumber(ballObs.velocity and ballObs.velocity[3]) or 0.0},
    }
    logHudSnapshot(events, tick)
    if #events > 32 then
        local trimmed = {}
        for i = 1, 32 do trimmed[i] = events[i] end
        events = trimmed
    end
    commit(events, tick)
end)
