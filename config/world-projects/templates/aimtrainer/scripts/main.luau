-- @bind world
-- @capabilities actor.get_state, entity.remove_part, entity.spawn_part, environment.set, interaction.add, interaction.on_activate, log.error, log.warn, on_attack, part.apply_force, part.get_state, player.input, player.weapon_state, project.file_read, project.file_write, session.state, ui.announce, world.find_actors, world.get_time, world.raycast, world.return_to_spawn, world.set_spawn
-- Luau-authored Aim Trainer creation. Server-authoritative shared arena: targets
-- are physical parts, movement is Luau force control, hits come from the shared
-- camera-origin world.raycast, and every player owns an individual score record.
-- No C++ or networking changes are required by this script.

local TICK_RATE = 60
local DT = 1.0 / TICK_RATE
local CONFIG_PATH = "aim_trainer/config.json"
local SPAWN = { x = 0.0, y = -12.0, z = 1.0 }
local ARENA_CENTER = { x = 0.0, y = -6.0 }
local FORWARD = { minX = -9.0, maxX = 9.0, minY = -9.0, maxY = 4.0, minZ = 1.7, maxZ = 4.8 }
local AROUND = { minX = -11.0, maxX = 11.0, minY = -20.0, maxY = 8.0, minZ = 1.7, maxZ = 4.8 }
local TARGET_MODELS = {
    white = "assets/objects/things/aimtrainer/target_white.glb",
    red = "assets/objects/things/aimtrainer/target_red.glb",
    green = "assets/objects/things/aimtrainer/target_green.glb",
    blue = "assets/objects/things/aimtrainer/target_blue.glb",
    yellow = "assets/objects/things/aimtrainer/target_yellow.glb",
    orange = "assets/objects/things/aimtrainer/target_orange.glb",
}
local HITBOX_MODEL = "assets/objects/things/aimtrainer/target_black.glb"
-- Existing world.raycast starts at player.pos + 1.5 m while the local camera is
-- player.pos + 1.872 m. The identical view direction is therefore 0.372 m below
-- the visible aim point at the target plane. A black paired hit volume sits by
-- that amount below the white visual volume; both are the same solid target and
-- move together. The calibration is editable and reported as an API limitation.
local AIM_EYE_COMPENSATION_M = 0.372

local PRESET_SCALES = {
    beginner = { size = 1.30, speed = 0.72, accel = 0.72, interval = 1.30 },
    intermediate = { size = 1.00, speed = 1.00, accel = 1.00, interval = 1.00 },
    advanced = { size = 0.78, speed = 1.35, accel = 1.28, interval = 0.76 },
}
local PRESET_ORDER = { "beginner", "intermediate", "advanced" }

local SCENARIO_ORDER = {
    "static_micro_headshots",
    "dynamic_headshots",
    "reactive_3d_tracking",
    "target_switching_360",
    "chaos_3d",
}
local SCENARIOS = {
    static_micro_headshots = {
        title = "Static Micro Headshots", shape = "sphere",
        diameter = 0.22, count = 1, distanceMin = 6.0, distanceMax = 14.0,
        speed = 0.0, accel = 0.0, interval = 2.0,
        horizontal = false, vertical = false, depth = false,
        automatic = false, fireRateHz = 4.0, headshotOnly = true,
        oneShot = true, respawnTicks = 0, crouch = false,
        spawnMode = "forward", bounds = FORWARD, child = "headsphere",
    },
    dynamic_headshots = {
        title = "Dynamic Headshots", shape = "humanoid",
        diameter = 0.22, count = 1, distanceMin = 7.0, distanceMax = 11.0,
        speed = 2.6, accel = 8.0, interval = 1.05,
        horizontal = true, vertical = false, depth = false,
        automatic = false, fireRateHz = 4.0, headshotOnly = true,
        oneShot = true, respawnTicks = 10, crouch = true,
        spawnMode = "forward", bounds = FORWARD, child = "humanoid",
    },
    reactive_3d_tracking = {
        title = "Reactive 3D Tracking", shape = "capsule",
        diameter = 0.36, count = 1, distanceMin = 7.0, distanceMax = 10.0,
        speed = 5.2, accel = 16.0, interval = 0.50,
        horizontal = true, vertical = true, depth = true,
        automatic = true, fireRateHz = 12.0, headshotOnly = false,
        oneShot = false, respawnTicks = 0, crouch = false,
        spawnMode = "forward", bounds = FORWARD, child = "capsule",
    },
    target_switching_360 = {
        title = "360 Target Switching", shape = "sphere",
        diameter = 0.30, count = 4, distanceMin = 7.0, distanceMax = 11.0,
        speed = 3.0, accel = 10.0, interval = 0.80,
        horizontal = true, vertical = true, depth = true,
        automatic = false, fireRateHz = 4.0, headshotOnly = false,
        oneShot = true, respawnTicks = 6, crouch = false,
        spawnMode = "ring", bounds = AROUND, child = "sphere",
    },
    chaos_3d = {
        title = "Chaos 3D", shape = "sphere",
        diameter = 0.20, count = 5, distanceMin = 5.0, distanceMax = 14.0,
        speed = 5.8, accel = 22.0, interval = 0.36,
        horizontal = true, vertical = true, depth = true,
        automatic = false, fireRateHz = 5.0, headshotOnly = false,
        oneShot = true, respawnTicks = 4, crouch = false,
        spawnMode = "volume", bounds = AROUND, child = "sphere",
    },
}

-- Minimal JSON codec. Configuration and presets are project files, so no host
-- JSON binding is required.
local function json_decode(text)
    local pos = 1
    local length = #text
    local function skip()
        while pos <= length do
            local c = string.byte(text, pos)
            if c == 32 or c == 9 or c == 10 or c == 13 then pos = pos + 1 else break end
        end
    end
    local parse_value
    local function parse_string()
        pos = pos + 1
        local out = {}
        while pos <= length do
            local c = string.sub(text, pos, pos)
            pos = pos + 1
            if c == '"' then return table.concat(out) end
            if c == "\\" then
                local e = string.sub(text, pos, pos)
                pos = pos + 1
                if e == '"' or e == "\\" or e == "/" then table.insert(out, e)
                elseif e == "b" then table.insert(out, "\b")
                elseif e == "f" then table.insert(out, "\f")
                elseif e == "n" then table.insert(out, "\n")
                elseif e == "r" then table.insert(out, "\r")
                elseif e == "t" then table.insert(out, "\t")
                elseif e == "u" then
                    local hex = string.sub(text, pos, pos + 3)
                    local code = tonumber(hex, 16)
                    pos = pos + 4
                    if code and code >= 32 and code < 127 then table.insert(out, string.char(code)) else table.insert(out, "?") end
                else return nil, "invalid string escape" end
            else
                if string.byte(c) < 32 then return nil, "control byte in string" end
                table.insert(out, c)
            end
        end
        return nil, "unterminated string"
    end
    local function parse_number()
        local start = pos
        while pos <= length do
            local c = string.sub(text, pos, pos)
            if (c >= "0" and c <= "9") or c == "-" or c == "+" or c == "." or c == "e" or c == "E" then pos = pos + 1 else break end
        end
        local value = tonumber(string.sub(text, start, pos - 1))
        if value == nil or value ~= value or value == math.huge or value == -math.huge then return nil, "invalid number" end
        return value
    end
    local function parse_array()
        pos = pos + 1
        local out = {}
        skip()
        if string.sub(text, pos, pos) == "]" then pos = pos + 1 return out end
        while true do
            local value, err = parse_value()
            if value == nil and err then return nil, err end
            table.insert(out, value)
            skip()
            local c = string.sub(text, pos, pos)
            if c == "]" then pos = pos + 1 return out end
            if c ~= "," then return nil, "expected ',' or ']' in array" end
            pos = pos + 1
            skip()
        end
    end
    local function parse_object()
        pos = pos + 1
        local out = {}
        skip()
        if string.sub(text, pos, pos) == "}" then pos = pos + 1 return out end
        while true do
            skip()
            if string.sub(text, pos, pos) ~= '"' then return nil, "expected object key" end
            local key, err = parse_string()
            if not key then return nil, err end
            skip()
            if string.sub(text, pos, pos) ~= ":" then return nil, "expected ':' after object key" end
            pos = pos + 1
            skip()
            local value, verr = parse_value()
            if value == nil and verr then return nil, verr end
            out[key] = value
            skip()
            local c = string.sub(text, pos, pos)
            if c == "}" then pos = pos + 1 return out end
            if c ~= "," then return nil, "expected ',' or '}' in object" end
            pos = pos + 1
            skip()
        end
    end
    parse_value = function()
        skip()
        local c = string.sub(text, pos, pos)
        if c == '"' then return parse_string() end
        if c == "{" then return parse_object() end
        if c == "[" then return parse_array() end
        if c == "t" and string.sub(text, pos, pos + 3) == "true" then pos = pos + 4 return true end
        if c == "f" and string.sub(text, pos, pos + 4) == "false" then pos = pos + 5 return false end
        if c == "n" and string.sub(text, pos, pos + 3) == "null" then pos = pos + 4 return nil end
        if c == "-" or (c >= "0" and c <= "9") then return parse_number() end
        return nil, "unexpected character at byte " .. tostring(pos)
    end
    local value, err = parse_value()
    if value == nil and err then return nil, err end
    skip()
    if pos <= length then return nil, "trailing data at byte " .. tostring(pos) end
    return value
end

local function json_encode(value)
    local kind = type(value)
    if kind == "nil" then return "null" end
    if kind == "boolean" then return value and "true" or "false" end
    if kind == "number" then
        if value ~= value or value == math.huge or value == -math.huge then return "0" end
        if math.floor(value) == value then return string.format("%d", value) end
        local s = string.format("%.6f", value)
        s = string.gsub(s, "0+$", "")
        s = string.gsub(s, "%.$", "")
        return s
    end
    if kind == "string" then
        local escaped = string.gsub(value, "\\", "\\\\")
        escaped = string.gsub(escaped, '"', '\\"')
        escaped = string.gsub(escaped, "\n", "\\n")
        escaped = string.gsub(escaped, "\r", "\\r")
        escaped = string.gsub(escaped, "\t", "\\t")
        return '"' .. escaped .. '"'
    end
    if kind == "table" then
        local isArray = #value > 0
        if isArray then
            local parts = {}
            for i = 1, #value do parts[i] = json_encode(value[i]) end
            return "[" .. table.concat(parts, ",") .. "]"
        end
        local keys = {}
        for key in pairs(value) do
            if type(key) == "string" then table.insert(keys, key) end
        end
        table.sort(keys)
        local parts = {}
        for _, key in ipairs(keys) do
            table.insert(parts, json_encode(key) .. ":" .. json_encode(value[key]))
        end
        return "{" .. table.concat(parts, ",") .. "}"
    end
    return "null"
end

local function finite(value)
    return type(value) == "number" and value == value and value ~= math.huge and value ~= -math.huge
end
local function clamp(value, lo, hi)
    if value < lo then return lo end
    if value > hi then return hi end
    return value
end

local function default_config(scenarioKey, presetKey)
    local s = SCENARIOS[scenarioKey]
    local p = PRESET_SCALES[presetKey]
    local diameter = s.diameter * p.size
    local speed = s.speed * p.speed
    local accel = s.accel * p.accel
    local interval = s.interval * p.interval
    return {
        schema_version = 1,
        scenario = scenarioKey,
        preset = presetKey,
        duration_seconds = 60.0,
        difficulty = 1.0,
        target = {
            shape = s.shape,
            diameter_m = diameter,
            color = "white",
            headshot_only = s.headshotOnly,
            simultaneous_count = s.count,
            distance_min_m = s.distanceMin,
            distance_max_m = s.distanceMax,
            spawn_spacing_m = 1.4,
        },
        movement = {
            speed_mps = speed,
            acceleration_mps2 = accel,
            direction_change_seconds = interval,
            horizontal = s.horizontal,
            vertical = s.vertical,
            depth = s.depth,
            seed = 12345,
        },
        weapon = {
            automatic = s.automatic,
            fire_rate_hz = s.fireRateHz,
            spread_deg = 0.0,
            tracer = "off",
        },
        adaptive = {
            enabled = false,
            window_shots = 20,
            high_accuracy = 0.80,
            low_accuracy = 0.35,
            hysteresis = 0.05,
            min_interval_seconds = 5.0,
            step = 0.08,
            min_difficulty = 0.65,
            max_difficulty = 1.45,
        },
        environment = {
            ambient_intensity = 1.25,
            background_color = "#000000",
        },
        _one_shot = s.oneShot,
        _respawn_ticks = s.respawnTicks,
        _crouch = s.crouch,
        _spawn_mode = s.spawnMode,
        _child = s.child,
        _fire_rate_hz = s.fireRateHz,
        _automatic = s.automatic,
        _headshot_only = s.headshotOnly,
        _shape = s.shape,
        _title = s.title,
    }
end

local function validate_config(raw)
    if type(raw) ~= "table" then return nil, "config root must be an object" end
    local scenarioKey = raw.scenario
    if type(scenarioKey) ~= "string" or not SCENARIOS[scenarioKey] then return nil, "unknown scenario" end
    local presetKey = raw.preset
    if presetKey == nil then presetKey = "intermediate" end
    if type(presetKey) ~= "string" or not PRESET_SCALES[presetKey] then return nil, "unknown preset" end
    local cfg = default_config(scenarioKey, presetKey)
    local errors = {}
    local function numberAt(tbl, key, fallback, lo, hi, path)
        if tbl == nil or tbl[key] == nil then return fallback end
        local value = tbl[key]
        if not finite(value) or value < lo or value > hi then
            table.insert(errors, path .. "." .. key .. " out of range")
            return fallback
        end
        return value
    end
    local function boolAt(tbl, key, fallback, path)
        if tbl == nil or tbl[key] == nil then return fallback end
        if type(tbl[key]) ~= "boolean" then
            table.insert(errors, path .. "." .. key .. " must be boolean")
            return fallback
        end
        return tbl[key]
    end
    local function enumAt(tbl, key, fallback, allowed, path)
        if tbl == nil or tbl[key] == nil then return fallback end
        local value = tbl[key]
        if type(value) ~= "string" or not allowed[value] then
            table.insert(errors, path .. "." .. key .. " has unsupported value")
            return fallback
        end
        return value
    end
    local duration = numberAt(raw, "duration_seconds", cfg.duration_seconds, 10.0, 900.0, "config")
    local difficulty = numberAt(raw, "difficulty", cfg.difficulty, 0.25, 3.0, "config")
    local target = type(raw.target) == "table" and raw.target or {}
    local movement = type(raw.movement) == "table" and raw.movement or {}
    local weapon = type(raw.weapon) == "table" and raw.weapon or {}
    local adaptive = type(raw.adaptive) == "table" and raw.adaptive or {}
    local environment = type(raw.environment) == "table" and raw.environment or {}
    if raw.target ~= nil and type(raw.target) ~= "table" then table.insert(errors, "target must be object") end
    if raw.movement ~= nil and type(raw.movement) ~= "table" then table.insert(errors, "movement must be object") end
    if raw.weapon ~= nil and type(raw.weapon) ~= "table" then table.insert(errors, "weapon must be object") end
    if raw.adaptive ~= nil and type(raw.adaptive) ~= "table" then table.insert(errors, "adaptive must be object") end
    if raw.environment ~= nil and type(raw.environment) ~= "table" then table.insert(errors, "environment must be object") end

    cfg.duration_seconds = duration
    cfg.difficulty = difficulty
    cfg.target.shape = enumAt(target, "shape", cfg.target.shape, { sphere = true, capsule = true, humanoid = true }, "target")
    cfg.target.diameter_m = numberAt(target, "diameter_m", cfg.target.diameter_m, 0.06, 0.36, "target")
    cfg.target.color = enumAt(target, "color", cfg.target.color, TARGET_MODELS, "target")
    cfg.target.headshot_only = boolAt(target, "headshot_only", cfg.target.headshot_only, "target")
    cfg.target.simultaneous_count = math.floor(numberAt(target, "simultaneous_count", cfg.target.simultaneous_count, 1, 12, "target"))
    cfg.target.distance_min_m = numberAt(target, "distance_min_m", cfg.target.distance_min_m, 2.0, 25.0, "target")
    cfg.target.distance_max_m = numberAt(target, "distance_max_m", cfg.target.distance_max_m, 2.0, 28.0, "target")
    cfg.target.spawn_spacing_m = numberAt(target, "spawn_spacing_m", cfg.target.spawn_spacing_m, 0.2, 8.0, "target")
    if cfg.target.distance_max_m < cfg.target.distance_min_m then
        table.insert(errors, "target.distance_max_m < distance_min_m")
    end
    cfg.movement.speed_mps = numberAt(movement, "speed_mps", cfg.movement.speed_mps, 0.0, 20.0, "movement")
    cfg.movement.acceleration_mps2 = numberAt(movement, "acceleration_mps2", cfg.movement.acceleration_mps2, 0.0, 80.0, "movement")
    cfg.movement.direction_change_seconds = numberAt(movement, "direction_change_seconds", cfg.movement.direction_change_seconds, 0.08, 10.0, "movement")
    cfg.movement.horizontal = boolAt(movement, "horizontal", cfg.movement.horizontal, "movement")
    cfg.movement.vertical = boolAt(movement, "vertical", cfg.movement.vertical, "movement")
    cfg.movement.depth = boolAt(movement, "depth", cfg.movement.depth, "movement")
    cfg.movement.seed = math.floor(numberAt(movement, "seed", cfg.movement.seed, 1, 2147483647, "movement"))
    cfg.weapon.automatic = boolAt(weapon, "automatic", cfg.weapon.automatic, "weapon")
    cfg.weapon.fire_rate_hz = numberAt(weapon, "fire_rate_hz", cfg.weapon.fire_rate_hz, 0.5, 30.0, "weapon")
    local spread = numberAt(weapon, "spread_deg", 0.0, 0.0, 5.0, "weapon")
    if spread ~= 0.0 then table.insert(errors, "weapon.spread_deg unsupported by world.raycast; use 0") end
    cfg.weapon.spread_deg = 0.0
    cfg.weapon.tracer = enumAt(weapon, "tracer", cfg.weapon.tracer, { off = true, subtle = true, visible = true }, "weapon")
    cfg.adaptive.enabled = boolAt(adaptive, "enabled", false, "adaptive")
    cfg.adaptive.window_shots = math.floor(numberAt(adaptive, "window_shots", cfg.adaptive.window_shots, 4, 200, "adaptive"))
    cfg.adaptive.high_accuracy = numberAt(adaptive, "high_accuracy", cfg.adaptive.high_accuracy, 0.5, 1.0, "adaptive")
    cfg.adaptive.low_accuracy = numberAt(adaptive, "low_accuracy", cfg.adaptive.low_accuracy, 0.0, 0.9, "adaptive")
    cfg.adaptive.hysteresis = numberAt(adaptive, "hysteresis", cfg.adaptive.hysteresis, 0.0, 0.3, "adaptive")
    cfg.adaptive.min_interval_seconds = numberAt(adaptive, "min_interval_seconds", cfg.adaptive.min_interval_seconds, 0.5, 60.0, "adaptive")
    cfg.adaptive.step = numberAt(adaptive, "step", cfg.adaptive.step, 0.01, 0.5, "adaptive")
    cfg.adaptive.min_difficulty = numberAt(adaptive, "min_difficulty", cfg.adaptive.min_difficulty, 0.25, 2.0, "adaptive")
    cfg.adaptive.max_difficulty = numberAt(adaptive, "max_difficulty", cfg.adaptive.max_difficulty, 0.25, 3.0, "adaptive")
    if cfg.adaptive.max_difficulty < cfg.adaptive.min_difficulty then table.insert(errors, "adaptive.max_difficulty < min_difficulty") end
    if cfg.adaptive.high_accuracy - cfg.adaptive.hysteresis < cfg.adaptive.low_accuracy + cfg.adaptive.hysteresis then
        table.insert(errors, "adaptive thresholds overlap after hysteresis")
    end
    cfg.environment.ambient_intensity = numberAt(environment, "ambient_intensity", cfg.environment.ambient_intensity, 0.1, 4.0, "environment")
    if #errors > 0 then return nil, table.concat(errors, "; ") end
    return cfg
end

local function write_project_file(path, text)
    local ok, err = mimita.project.file_write(path, text)
    if not ok then mimita.log.warn("aim.config.write_failed path=" .. path .. " error=" .. tostring(err)) end
    return ok
end

local function ensure_defaults()
    local presetMap = {}
    for _, name in ipairs(PRESET_ORDER) do presetMap[name] = PRESET_SCALES[name] end
    local text = mimita.project.file_read("aim_trainer/presets.json")
    if text == nil then
        write_project_file("aim_trainer/presets.json", json_encode(presetMap))
    end
    local configText = mimita.project.file_read(CONFIG_PATH)
    if configText == nil then
        local cfg = default_config("static_micro_headshots", "beginner")
        write_project_file(CONFIG_PATH, json_encode(cfg))
        return cfg
    end
    local ok, decoded = pcall(json_decode, configText)
    if not ok or decoded == nil then
        mimita.log.error("aim.config.parse_failed using defaults")
        return default_config("static_micro_headshots", "beginner")
    end
    local valid, err = validate_config(decoded)
    if not valid then
        mimita.log.error("aim.config.invalid error=" .. tostring(err) .. " using defaults")
        return default_config("static_micro_headshots", "beginner")
    end
    return valid
end

local config = ensure_defaults()
local configError = nil
if config.weapon.tracer ~= "off" then
    mimita.log.warn("aim.unsupported capability=server_presentation.tracer requested=" .. tostring(config.weapon.tracer) .. " applied=off")
end
if config.environment.background_color ~= "#000000" then
    mimita.log.warn("aim.unsupported capability=environment.background_color requested=" .. tostring(config.environment.background_color) .. " applied=map_black")
end

-- Environment runtime override uses the existing environment owner. The map is
-- already black; this applies ambient intensity without touching gameplay.
mimita.environment.set({
    present = true,
    day_night = false,
    ambient_color = { 1.0, 1.0, 1.0 },
    ambient_intensity = config.environment.ambient_intensity,
    fog = true,
    fog_color = { 0.0, 0.0, 0.0 },
    fog_start = 25.0,
    fog_end = 80.0,
    fog_density = 0.015,
    rain = false,
})

local nextGroupId = 1
local partToTarget = {}
local activeTargets = {}
local players = {}
local recentShots = {}
local session = {
    serial = 0,
    active = false,
    results = false,
    startTick = 0,
    endTick = 0,
    resultsUntilTick = 0,
    tick = 0,
    nextTargetSpawn = 0,
}
local pendingRestart = false
local pendingScenario = false
local pendingPreset = false
local pendingSavePreset = false
local tickCount = 0

local function logWarn(message) mimita.log.warn(message) end
local function logError(message) mimita.log.error(message) end

local rngStates = {}
local function seedFor(tag)
    local s = (config.movement.seed + tag * 7919) % 2147483647
    if s <= 0 then s = 1 end
    rngStates[tag] = s
end
local function rand(tag)
    local s = rngStates[tag] or 1
    s = (s * 1103515245 + 12345) % 2147483648
    rngStates[tag] = s
    return s / 2147483648.0
end
local function randRange(tag, lo, hi) return lo + (hi - lo) * rand(tag) end

local function newStats(playerId)
    return {
        player = playerId,
        shots = 0, hits = 0, misses = 0, headshots = 0, eliminations = 0,
        eligibleTicks = 0, onTargetTicks = 0,
        acqSumTicks = 0, acqCount = 0,
        reacqSumTicks = 0, reacqCount = 0, reacqFailed = 0,
        pendingReacq = {},
        lastFireTick = -10000,
        attackEdge = false,
        lastMagazine = nil,
        weaponMissingLogged = false,
        weaponCleared = false,
        firstTick = tickCount,
    }
end

local function ensurePlayer(playerId)
    local rec = players[playerId]
    if not rec then
        rec = newStats(playerId)
        players[playerId] = rec
    end
    return rec
end

local function accuracy(rec)
    if rec.shots <= 0 then return 0.0 end
    return rec.hits / rec.shots
end
local function trackingPct(rec)
    if rec.eligibleTicks <= 0 then return 0.0 end
    return rec.onTargetTicks / rec.eligibleTicks
end

local function effectiveDifficulty()
    return config.difficulty
end
local function sizeScale()
    return 1.0 / clamp(effectiveDifficulty(), 0.25, 3.0)
end
local function speedScale()
    return clamp(effectiveDifficulty(), 0.25, 3.0)
end

local function modelFor(color)
    return TARGET_MODELS[color] or TARGET_MODELS.white
end

local function spawnPart(x, y, z, hx, hy, hz, shape, model, region)
    local id = mimita.entity.spawn_part({
        x = x, y = y, z = z,
        hx = hx, hy = hy, hz = hz,
        shape = shape,
        model = model,
        density = 1.0,
        friction = 0.0,
        restitution = 0.0,
        damping = 0.0,
        angular_damping = 0.0,
        gravity = 0.0,
        anchored = false,
        replicate = true,
    })
    if type(id) ~= "number" or id <= 0 then return nil end
    return { id = id, region = region }
end

local function removeTarget(target)
    if not target or target.removed then return end
    target.removed = true
    for _, part in ipairs(target.parts) do
        partToTarget[part.id] = nil
        mimita.entity.remove_part(part.id)
    end
    activeTargets[target.id] = nil
    -- Pending reacquisition for a removed target is censored, never a success.
    for _, rec in pairs(players) do
        if rec.pendingReacq[target.id] ~= nil then
            rec.pendingReacq[target.id] = nil
            rec.reacqFailed = rec.reacqFailed + 1
        end
    end
end

local function removeAllTargets()
    local ids = {}
    for id in pairs(activeTargets) do table.insert(ids, id) end
    for _, id in ipairs(ids) do removeTarget(activeTargets[id]) end
    activeTargets = {}
    partToTarget = {}
end

local function targetDistance2D(x1, y1, x2, y2)
    local dx = x1 - x2
    local dy = y1 - y2
    return math.sqrt(dx * dx + dy * dy)
end

local function farFromTargets(x, y, spacing)
    for _, t in pairs(activeTargets) do
        if targetDistance2D(x, y, t.x, t.y) < spacing then return false end
    end
    return true
end

local function chooseSpawn(tag, s, isFirst)
    local spacing = config.target.spawn_spacing_m
    if config._spawn_mode == "forward" then
        if config._shape == "sphere" and config._headshot_only and isFirst then
            -- Stable first engagement for creators and deterministic launches.
            return false, 0.0, SPAWN.y + math.max(6.0, config.target.distance_min_m), 2.2
        end
        local x = randRange(tag, -6.5, 6.5)
        local dist = randRange(tag, config.target.distance_min_m, config.target.distance_max_m)
        local y = SPAWN.y + dist
        local z = randRange(tag, 2.0, 4.2)
        for _ = 1, 24 do
            if farFromTargets(x, y, spacing) then break end
            x = randRange(tag, -6.5, 6.5)
            dist = randRange(tag, config.target.distance_min_m, config.target.distance_max_m)
            y = SPAWN.y + dist
            z = randRange(tag, 2.0, 4.2)
        end
        return false, x, y, z
    end
    if config._spawn_mode == "ring" then
        for _ = 1, 32 do
            local angle = rand(tag) * math.pi * 2.0
            local radius = randRange(tag, config.target.distance_min_m, config.target.distance_max_m)
            local x = ARENA_CENTER.x + math.cos(angle) * radius
            local y = ARENA_CENTER.y + math.sin(angle) * radius
            local z = randRange(tag, 2.0, 4.3)
            if farFromTargets(x, y, spacing) then return false, x, y, z end
        end
        return false, 0.0, SPAWN.y + 8.0, 2.5
    end
    -- Volume spawn for Chaos 3D.
    for _ = 1, 48 do
        local x = randRange(tag, AROUND.minX + 1.0, AROUND.maxX - 1.0)
        local y = randRange(tag, AROUND.minY + 1.0, AROUND.maxY - 1.0)
        local z = randRange(tag, AROUND.minZ + 0.5, AROUND.maxZ - 0.5)
        if farFromTargets(x, y, spacing) then return false, x, y, z end
    end
    return false, 0.0, SPAWN.y + 8.0, 2.5
end

local function createTarget(isFirst)
    local groupId = nextGroupId
    nextGroupId = nextGroupId + 1
    local s = SCENARIOS[config.scenario]
    local scale = sizeScale()
    local radius = (config.target.diameter_m * 0.5) * scale
    -- The visual volume and its offset hit volume must not physically overlap;
    -- this bounds diameter to 0.36 m so the pair stays separated by 0.372 m.
    radius = clamp(radius, 0.03, 0.18)
    seedFor(groupId)
    local _, sx, sy, sz = chooseSpawn(groupId, s, isFirst)
    if config._spawn_mode == "forward" and config._shape == "sphere" and config._headshot_only and isFirst then
        sx, sy, sz = 0.0, SPAWN.y + math.max(6.0, config.target.distance_min_m), 2.2
    end
    local visualModel = modelFor(config.target.color)
    local parts = {}
    local shape = config.target.shape
    local target = {
        id = groupId, removed = false, spawnTick = tickCount, engageTick = tickCount,
        x = sx, y = sy, z = sz, baseZ = sz,
        vx = 0.0, vy = 0.0, vz = 0.0,
        dirX = 0.0, dirY = 0.0, dirZ = 0.0,
        crouch = 0.0, crouchTarget = 0.0,
        nextTurnTick = tickCount + math.max(1, math.floor(config.movement.direction_change_seconds * TICK_RATE)),
        bounds = s.bounds, parts = parts, visible = false, eliminated = false,
        oneShot = config._one_shot,
        respawnTicks = config._respawn_ticks or 0,
    }

    local function addPart(px, py, pz, hx, hy, hz, pshape, pmid, pregion, ox, oy, oz)
        local p = spawnPart(px, py, pz, hx, hy, hz, pshape, pmid, pregion)
        if not p then return false end
        p.offsetX, p.offsetY, p.offsetZ = ox, oy, oz
        p.hx, p.hy, p.hz = hx, hy, hz
        table.insert(parts, p)
        partToTarget[p.id] = target
        return true
    end

    local hx, hy, hz = radius, radius, radius
    -- Box lets the replicated packet carry the authored GLB (raw generated
    -- spheres replicate a textured primitive); the collision/ray volume is the
    -- same half-extent box in either case.
    local pshape = "box"
    if shape == "capsule" or shape == "humanoid" then
        hz = math.min(radius * 1.35, 0.18)
    end
    target.z = math.max(sz, s.bounds.minZ + hz)
    local region = config.target.headshot_only and "head" or "body"
    local ok = addPart(sx, sy, target.z, hx, hy, hz, pshape, visualModel, "visual", 0.0, 0.0, 0.0)
        and addPart(sx, sy, target.z - AIM_EYE_COMPENSATION_M, hx, hy, hz, pshape, HITBOX_MODEL, region, 0.0, 0.0, -AIM_EYE_COMPENSATION_M)
    target.baseZ = target.z
    if not ok then
        for _, p in ipairs(parts) do
            partToTarget[p.id] = nil
            mimita.entity.remove_part(p.id)
        end
        logError("aim.target.spawn_failed scenario=" .. config.scenario)
        return nil
    end

    -- Initial random direction, with axis flags honoured.
    local function randomDir()
        local dx, dy, dz = 0.0, 0.0, 0.0
        if config.movement.horizontal then dx = rand(groupId) * 2.0 - 1.0 end
        if config.movement.depth then dy = rand(groupId) * 2.0 - 1.0 end
        if config.movement.vertical then dz = rand(groupId) * 2.0 - 1.0 end
        local len = math.sqrt(dx * dx + dy * dy + dz * dz)
        if len < 0.001 then
            if config.movement.horizontal then dx = 1.0 else dy = 1.0 end
            len = 1.0
        end
        target.dirX, target.dirY, target.dirZ = dx / len, dy / len, dz / len
        target.nextTurnTick = tickCount + math.max(1, math.floor(config.movement.direction_change_seconds * TICK_RATE))
    end
    if config.scenario == "dynamic_headshots" then
        target.dirX = (rand(groupId) < 0.5) and -1.0 or 1.0
        target.dirY = 0.0
        target.dirZ = 0.0
    elseif config.scenario == "reactive_3d_tracking" or config.scenario == "target_switching_360" or config.scenario == "chaos_3d" then
        randomDir()
    end
    target.nextCrouchTick = tickCount + 90
    target.randomDir = randomDir
    activeTargets[groupId] = target
    target.visible = true
    logWarn(string.format("aim.target.spawn target=%d scenario=%s parts=%d x=%.3f y=%.3f z=%.3f diameter=%.3f",
        groupId, config.scenario, #parts, target.x, target.y, target.z, radius * 2.0))
    return target
end

local function spawnInitialTargets()
    local count = math.max(1, math.floor(config.target.simultaneous_count or 1))
    for i = 1, count do createTarget(i == 1) end
end

local function reverseTarget(target)
    target.dirX = -target.dirX
    target.dirY = -target.dirY
    target.dirZ = -target.dirZ
    local now = tickCount
    for _, rec in pairs(players) do
        if rec.pendingReacq[target.id] ~= nil then rec.reacqFailed = rec.reacqFailed + 1 end
        rec.pendingReacq[target.id] = now
    end
    logWarn(string.format("aim.target.reversal target=%d tick=%d dir=%.3f,%.3f,%.3f",
        target.id, now, target.dirX, target.dirY, target.dirZ))
end

local function updateTargetMotion(target)
    if target.removed then return end
    local s = SCENARIOS[config.scenario]
    local speed = config.movement.speed_mps * speedScale()
    if config.scenario == "static_micro_headshots" or speed <= 0.0001 then
        target.vx, target.vy, target.vz = 0.0, 0.0, 0.0
        return
    end
    local accel = math.max(0.1, config.movement.acceleration_mps2 * speedScale())
    local now = tickCount
    if config.scenario == "dynamic_headshots" then
        if now >= target.nextTurnTick then
            local roll = rand(target.id + 101)
            local newDir = target.dirX
            if roll < 0.55 then
                newDir = -target.dirX
                reverseTarget(target)
                target.nextTurnTick = now + math.max(1, math.floor(config.movement.direction_change_seconds * TICK_RATE))
            elseif roll < 0.80 then
                -- stop briefly, then resume in the same direction
                target.stopUntilTick = now + 24
                target.nextTurnTick = now + math.max(1, math.floor(config.movement.direction_change_seconds * TICK_RATE * 0.6))
            else
                target.nextTurnTick = now + math.max(1, math.floor(config.movement.direction_change_seconds * TICK_RATE))
            end
            if newDir ~= target.dirX and roll >= 0.80 then target.dirX = newDir end
        end
        local desiredVx = 0.0
        if target.stopUntilTick == nil or now >= target.stopUntilTick then desiredVx = target.dirX * speed end
        local dvx = desiredVx - target.vx
        local limit = accel * DT
        target.vx = target.vx + clamp(dvx, -limit, limit)
        target.vy = target.vy + clamp(-target.vy, -limit, limit)
        target.vz = target.vz + clamp(-target.vz, -limit, limit)
        local nx = target.x + target.vx * DT
        if nx < target.bounds.minX then nx = target.bounds.minX; target.x = nx; target.vx = math.abs(target.vx); target.dirX = 1.0
        elseif nx > target.bounds.maxX then nx = target.bounds.maxX; target.x = nx; target.vx = -math.abs(target.vx); target.dirX = -1.0
        else target.x = nx end
        -- Keep the shared arena range so a target cannot walk into the player row.
        if target.y < target.bounds.minY then target.y = target.bounds.minY; target.vy = math.abs(target.vy)
        elseif target.y > target.bounds.maxY then target.y = target.bounds.maxY; target.vy = -math.abs(target.vy)
        else target.y = target.y + target.vy * DT end
        local step = 2.4 * DT
        if config._crouch then
            if now >= (target.nextCrouchTick or 0) then
                target.crouchTarget = (target.crouchTarget == 0.0) and 1.0 or 0.0
                target.nextCrouchTick = now + 75 + math.floor(rand(target.id + 211) * 60)
            end
            target.crouch = target.crouch + clamp(target.crouchTarget - target.crouch, -step, step)
        end
        local desiredZ = target.baseZ - target.crouch * 0.28
        if config.movement.vertical then
            if target.dirZ == 0.0 then target.dirZ = 1.0 end
            local vTarget = target.dirZ * speed * 0.55
            target.vz = target.vz + clamp(vTarget - target.vz, -limit, limit)
            local nz = target.z + target.vz * DT
            if nz < target.bounds.minZ + 0.5 then nz = target.bounds.minZ + 0.5; target.vz = math.abs(target.vz); target.dirZ = 1.0
            elseif nz > target.bounds.maxZ - 0.5 then nz = target.bounds.maxZ - 0.5; target.vz = -math.abs(target.vz); target.dirZ = -1.0 end
            target.z = nz
        else
            target.z = target.z + clamp(desiredZ - target.z, -step, step)
            target.vz = 0.0
        end
        return
    end

    -- Reactive tracking, 360 switching and Chaos: independent 3D velocity.
    if now >= target.nextTurnTick then
        if rand(target.id + 307) < 0.72 then reverseTarget(target) end
        target.randomDir(target)
        target.nextTurnTick = now + math.max(1, math.floor(config.movement.direction_change_seconds * TICK_RATE * (0.65 + rand(target.id + 401) * 0.7)))
    end
    local wx, wy, wz = target.dirX * speed, target.dirY * speed, target.dirZ * speed
    local limit = accel * DT
    target.vx = target.vx + clamp(wx - target.vx, -limit, limit)
    target.vy = target.vy + clamp(wy - target.vy, -limit, limit)
    target.vz = target.vz + clamp(wz - target.vz, -limit, limit)
    local function bounce(pos, vel, dir, lo, hi, margin)
        local n = pos + vel * DT
        if n < lo + margin then
            n = lo + margin
            vel = math.abs(vel)
            if dir < 0 then dir = -dir end
        elseif n > hi - margin then
            n = hi - margin
            vel = -math.abs(vel)
            if dir > 0 then dir = -dir end
        end
        return n, vel, dir
    end
    local b = target.bounds
    target.x, target.vx, target.dirX = bounce(target.x, target.vx, target.dirX, b.minX, b.maxX, 0.5)
    target.y, target.vy, target.dirY = bounce(target.y, target.vy, target.dirY, b.minY, b.maxY, 0.5)
    target.z, target.vz, target.dirZ = bounce(target.z, target.vz, target.dirZ, b.minZ, b.maxZ, 0.6)
end

local function applyTargetForces(target)
    if target.removed then return end
    local posK = 8.0
    local velK = 0.42
    for _, part in ipairs(target.parts) do
        local st = mimita.part.get_state(part.id)
        if st then
            local desiredX = target.x + part.offsetX
            local desiredY = target.y + part.offsetY
            local desiredZ = target.z + part.offsetZ
            local wantVx = target.vx + clamp((desiredX - st.x) * posK, -8.0, 8.0)
            local wantVy = target.vy + clamp((desiredY - st.y) * posK, -8.0, 8.0)
            local wantVz = target.vz + clamp((desiredZ - st.z) * posK, -8.0, 8.0)
            local mass = st.mass or 0.01
            if mass < 0.0001 then mass = 0.0001 end
            local fx = (wantVx - st.vx) * velK * TICK_RATE * mass
            local fy = (wantVy - st.vy) * velK * TICK_RATE * mass
            local fz = (wantVz - st.vz) * velK * TICK_RATE * mass
            mimita.part.apply_force(part.id, fx, fy, fz)
        end
    end
end

local function targetFromHit(hit)
    if not hit or hit.kind ~= "part" then return nil, nil end
    local target = partToTarget[hit.id]
    if not target or target.removed then return nil, nil end
    local part = nil
    for _, p in ipairs(target.parts) do
        if p.id == hit.id then part = p break end
    end
    return target, part
end

local function validRegion(region)
    if config.target.headshot_only then return region == "head" end
    return region == "head" or region == "body"
end

local function onReversalForAll(target)
    -- Kept for clarity: reverseTarget already opens every player's window.
end

local function updatePlayersList()
    local ids = mimita.world.find_actors({ kind = "player" })
    local seen = {}
    for _, id in ipairs(ids) do
        seen[id] = true
        local state = mimita.actor.get_state(id)
        if state and state.alive then
            local rec = ensurePlayer(id)
            if not rec.spawnPlaced then
                mimita.world.set_spawn({ x = 0.0, y = -12.0, z = 1.0 })
                mimita.world.return_to_spawn(id)
                rec.spawnPlaced = true
                rec.weaponCleared = false
                logWarn("aim.player.spawn_placed player=" .. tostring(id))
            end
            -- The mode's normal weapon loadout supplies client fire edges. The
            -- trainer never trusts native weapon damage or weapon hit events.
            rec.weaponCleared = true
        end
    end
    -- Do not retain departed players in the live session.
    for id in pairs(players) do
        if not seen[id] then players[id] = nil end
    end
end

local function finishTargetAcquisitionIfNeeded(rec, target)
    if rec.acqByTarget == nil then rec.acqByTarget = {} end
    if rec.acqByTarget[target.id] == nil then
        rec.acqByTarget[target.id] = true
        rec.acqSumTicks = rec.acqSumTicks + math.max(0, tickCount - target.engageTick)
        rec.acqCount = rec.acqCount + 1
    end
end

local function recordShot(rec, playerId, didFire, target, part)
    if not didFire then return end
    rec.shots = rec.shots + 1
    local hit = target ~= nil and part ~= nil and validRegion(part.region)
    if hit then
        rec.hits = rec.hits + 1
        if part.region == "head" then rec.headshots = rec.headshots + 1 end
        finishTargetAcquisitionIfNeeded(rec, target)
        if target.oneShot then rec.eliminations = rec.eliminations + 1 end
        logWarn(string.format("aim.shot player=%d target=%d region=%s hit=1 shot=%d hits=%d acc=%.3f",
            playerId, target.id, part.region, rec.shots, rec.hits, accuracy(rec)))
    else
        rec.misses = rec.misses + 1
        if rec.shots <= 40 or rec.shots % 30 == 0 then
            logWarn(string.format("aim.shot player=%d hit=0 shot=%d misses=%d acc=%.3f",
                playerId, rec.shots, rec.misses, accuracy(rec)))
        end
    end
    recentShots[#recentShots + 1] = hit and 1.0 or 0.0
    while #recentShots > config.adaptive.window_shots do table.remove(recentShots, 1) end
end

local function evaluateAdaptive(now)
    if not config.adaptive.enabled then return end
    if #recentShots < config.adaptive.window_shots then return end
    if now < (session.nextAdaptiveTick or 0) then return end
    local sum = 0.0
    for _, v in ipairs(recentShots) do sum = sum + v end
    local avg = sum / #recentShots
    local old = config.difficulty
    local new = old
    if avg >= config.adaptive.high_accuracy + config.adaptive.hysteresis then
        new = math.min(config.adaptive.max_difficulty, old + config.adaptive.step)
    elseif avg <= config.adaptive.low_accuracy - config.adaptive.hysteresis then
        new = math.max(config.adaptive.min_difficulty, old - config.adaptive.step)
    end
    if math.abs(new - old) > 0.0001 then
        config.difficulty = new
        session.nextAdaptiveTick = now + math.floor(config.adaptive.min_interval_seconds * TICK_RATE)
        logWarn(string.format("aim.adaptive avg=%.3f old=%.3f new=%.3f window=%d", avg, old, new, #recentShots))
    end
end

local function detectWeaponShot(rec, playerId)
    -- Generic attack callbacks are drained before the script phase in the current
    -- host; the existing weapon_state read model still exposes each accepted
    -- native shot as a magazine decrement. This is a reusable Luau-only input
    -- adapter; hit decisions never use native weapon damage.
    local ws = mimita.player.weapon_state(playerId)
    if not ws or not ws.equipped or ws.equipped == "" then
        if not rec.weaponMissingLogged and tickCount > 600 then
            rec.weaponMissingLogged = true
            logWarn("aim.input.no_weapon player=" .. tostring(playerId) .. " hint=equip_normal_hotbar_weapon")
        end
        rec.lastMagazine = nil
        return false
    end
    local runtime = ws.runtimes and ws.runtimes[ws.equipped]
    local magazine = runtime and runtime.magazine or nil
    if magazine == nil then return false end
    local shot = false
    if rec.lastMagazine ~= nil and magazine < rec.lastMagazine then shot = true end
    rec.lastMagazine = magazine
    rec.weaponMissingLogged = false
    return shot
end

local function processShotAndTracking(playerId, rec, now)
    local input = mimita.player.input(playerId)
    local weaponShot = detectWeaponShot(rec, playerId)
    local hit = mimita.world.raycast(playerId, 80.0)
    local target, part = targetFromHit(hit)
    local valid = target ~= nil and part ~= nil and validRegion(part.region)
    if session.active then
        rec.eligibleTicks = rec.eligibleTicks + 1
        if valid then rec.onTargetTicks = rec.onTargetTicks + 1 end
        if valid and rec.pendingReacq[target.id] ~= nil then
            local started = rec.pendingReacq[target.id]
            rec.pendingReacq[target.id] = nil
            rec.reacqSumTicks = rec.reacqSumTicks + math.max(0, now - started)
            rec.reacqCount = rec.reacqCount + 1
        end
    end
    if not session.active then return end
    local fireTickInterval = math.max(1, math.floor(TICK_RATE / math.max(0.5, config.weapon.fire_rate_hz) + 0.5))
    local ready = now - rec.lastFireTick >= fireTickInterval
    local pressed = (input.attack_pressed == true) or rec.attackEdge or weaponShot
    rec.attackEdge = false
    local didFire = false
    if config.weapon.automatic then
        didFire = (weaponShot or input.attack_held or pressed) and ready
    else
        didFire = pressed and ready
    end
    if pressed then
        logWarn(string.format("aim.input.attack player=%d weapon_shot=%s held=%s pressed=%s automatic=%s ready=%s",
            playerId, tostring(weaponShot), tostring(input.attack_held), tostring(pressed), tostring(config.weapon.automatic), tostring(ready)))
    end
    if didFire then
        rec.lastFireTick = now
        recordShot(rec, playerId, true, target, valid and part or nil)
        if valid and target.oneShot then
            local dead = target
            removeTarget(dead)
            session.nextTargetSpawn = now  -- replacement is handled on the next tick
        end
        evaluateAdaptive(now)
    end
end

local function formatMs(ticksValue, count)
    if count <= 0 then return -1.0 end
    return (ticksValue / TICK_RATE) * 1000.0
end

local function logSummary()
    logWarn(string.format("aim.session.end scenario=%s serial=%d difficulty=%.3f targets=%d",
        config.scenario, session.serial, config.difficulty, config.target.simultaneous_count))
    local announceParts = {}
    for playerId, rec in pairs(players) do
        local acq = formatMs(rec.acqSumTicks, rec.acqCount)
        local reacq = formatMs(rec.reacqSumTicks, rec.reacqCount)
        local summary = string.format(
            "aim.stats player=%d scenario=%s shots=%d hits=%d misses=%d accuracy=%.3f headshots=%d eliminations=%d tracking_pct=%.3f eligible_ticks=%d on_target_ticks=%d acquisitions=%d acquisition_avg_ms=%.1f reacq=%d reacq_avg_ms=%.1f reacq_failed=%d difficulty=%.3f duration_s=%.1f",
            playerId, config.scenario, rec.shots, rec.hits, rec.misses, accuracy(rec), rec.headshots, rec.eliminations,
            trackingPct(rec), rec.eligibleTicks, rec.onTargetTicks, rec.acqCount, acq, rec.reacqCount, reacq, rec.reacqFailed,
            config.difficulty, math.max(0, session.endTick - session.startTick) / TICK_RATE)
        logWarn(summary)
        if #announceParts < 3 then table.insert(announceParts, string.format("P%d shots %d hit %d acc %.0f%% track %.0f%%", playerId, rec.shots, rec.hits, accuracy(rec) * 100.0, trackingPct(rec) * 100.0)) end
    end
    if #announceParts > 0 then
        mimita.ui.announce("Aim Trainer " .. config._title .. " | " .. table.concat(announceParts, " | "), 5.0)
    end
end

local function startSession()
    removeAllTargets()
    players = {}
    recentShots = {}
    pendingRestart = false
    session.serial = session.serial + 1
    session.active = true
    session.results = false
    session.startTick = tickCount
    session.endTick = tickCount + math.max(1, math.floor(config.duration_seconds * TICK_RATE))
    session.nextTargetSpawn = tickCount
    session.nextAdaptiveTick = tickCount + math.floor(config.adaptive.min_interval_seconds * TICK_RATE)
    seedFor(1)
    updatePlayersList()
    spawnInitialTargets()
    logWarn(string.format("aim.session.start scenario=%s preset=%s serial=%d duration_s=%.1f difficulty=%.3f count=%d",
        config.scenario, config.preset, session.serial, config.duration_seconds, config.difficulty, config.target.simultaneous_count))
end

local function finishSession()
    if not session.active then return end
    logSummary()
    removeAllTargets()
    session.active = false
    session.results = true
    session.endTick = tickCount
    session.resultsUntilTick = tickCount + 5 * TICK_RATE
end

local function cycleScenario()
    local nextIndex = 1
    for i, key in ipairs(SCENARIO_ORDER) do
        if key == config.scenario then nextIndex = (i % #SCENARIO_ORDER) + 1 break end
    end
    config = default_config(SCENARIO_ORDER[nextIndex], config.preset)
    write_project_file(CONFIG_PATH, json_encode(config))
    logWarn("aim.config.scenario=" .. config.scenario .. " preset=" .. config.preset)
    startSession()
end

local function cyclePreset()
    local nextIndex = 1
    for i, key in ipairs(PRESET_ORDER) do
        if key == config.preset then nextIndex = (i % #PRESET_ORDER) + 1 break end
    end
    local scenario = config.scenario
    config = default_config(scenario, PRESET_ORDER[nextIndex])
    write_project_file(CONFIG_PATH, json_encode(config))
    logWarn("aim.config.preset=" .. config.preset .. " scenario=" .. config.scenario)
    startSession()
end

local function saveCustomPreset()
    local path = string.format("aim_trainer/presets/%s_%s_custom.json", config.scenario, config.preset)
    write_project_file(path, json_encode(config))
    logWarn("aim.config.saved path=" .. path)
end

mimita.interaction.add({ position = { x = -2.0, y = -10.0, z = 0.9 }, radius = 5.25, tag = "aim_restart", label = "Aim Trainer: Restart session" })
mimita.interaction.add({ position = { x = 0.0, y = -10.0, z = 0.9 }, radius = 5.25, tag = "aim_next_scenario", label = "Aim Trainer: Next scenario" })
mimita.interaction.add({ position = { x = 2.0, y = -10.0, z = 0.9 }, radius = 5.25, tag = "aim_next_preset", label = "Aim Trainer: Next difficulty preset" })
mimita.interaction.add({ position = { x = 4.0, y = -10.0, z = 0.9 }, radius = 5.25, tag = "aim_save_preset", label = "Aim Trainer: Save custom preset" })
mimita.on_attack(function(playerId)
    local rec = players[playerId]
    if rec then rec.attackEdge = true end
end)

mimita.interaction.on_activate(function(info)
    local tag = info.tag
    if tag == "aim_restart" then
        pendingRestart = true
    elseif tag == "aim_next_scenario" then
        pendingScenario = true
    elseif tag == "aim_next_preset" then
        pendingPreset = true
    elseif tag == "aim_save_preset" then
        pendingSavePreset = true
    end
    logWarn(string.format("aim.pad.activate tag=%s player=%d", tostring(tag), tonumber(info.player) or 0))
end)

mimita.on_tick(function()
    tickCount = tickCount + 1
    session.tick = tickCount
    -- Multiplayer controller guard: scripts/multiplayer.luau owns the shared
    -- four-mode arena policy when its schema-2 state is published. Yield the
    -- legacy five-scenario loop and release legacy targets so both controllers
    -- never simulate or replicate competing target sets.
    local mpStateActive = false
    if mimita.session ~= nil and type(mimita.session.state) == "function" then
        local okState, stateDoc = pcall(mimita.session.state)
        if okState and type(stateDoc) == "table" and type(stateDoc.state) == "table"
            and stateDoc.state.schema == 2 and stateDoc.state.controller == "aimtrainer_mp" then
            mpStateActive = true
        end
    end
    if mpStateActive then
        if next(activeTargets) ~= nil or session.active or session.results then
            session.active = false
            session.results = false
            removeAllTargets()
            logWarn("aim.session.cleaned reason=multiplayer_controller_active")
        end
        return
    end
    updatePlayersList()

    if pendingSavePreset then
        pendingSavePreset = false
        saveCustomPreset()
    end
    if pendingScenario then
        pendingScenario = false
        cycleScenario()
        return
    end
    if pendingPreset then
        pendingPreset = false
        cyclePreset()
        return
    end
    if pendingRestart then
        pendingRestart = false
        startSession()
        return
    end

    if not session.active and not session.results then
        if next(players) ~= nil then startSession() end
        return
    end
    if session.results then
        if tickCount >= session.resultsUntilTick and next(players) ~= nil then startSession() end
        return
    end
    if not session.active then return end
    if tickCount >= session.endTick then
        finishSession()
        return
    end

    -- Advance shared targets once per fixed tick and apply smooth force tracking.
    for _, target in pairs(activeTargets) do
        updateTargetMotion(target)
        applyTargetForces(target)
    end

    -- Spawn replacements after one-shot eliminations.
    if tickCount >= session.nextTargetSpawn then
        local desired = math.max(1, math.floor(config.target.simultaneous_count))
        local live = 0
        for _ in pairs(activeTargets) do live = live + 1 end
        if live < desired then
            for _ = live + 1, desired do createTarget(false) end
        end
        session.nextTargetSpawn = tickCount + math.max(1, 60)
    end

    for playerId, rec in pairs(players) do
        processShotAndTracking(playerId, rec, tickCount)
    end

    -- Bounded pose diagnostics for alignment and long-session evidence.
    if tickCount % 60 == 0 then
        local targetCount = 0
        for _ in pairs(activeTargets) do targetCount = targetCount + 1 end
        local playerCount = 0
        for pid, rec in pairs(players) do
            playerCount = playerCount + 1
            local st = mimita.actor.get_state(pid)
            if st then
                logWarn(string.format("aim.pose.player player=%d x=%.3f y=%.3f z=%.3f", pid, st.x, st.y, st.z))
            end
        end
        for tid, target in pairs(activeTargets) do
            for _, p in ipairs(target.parts) do
                local st = mimita.part.get_state(p.id)
                if st then
                    logWarn(string.format("aim.pose.target target=%d part=%d region=%s x=%.3f y=%.3f z=%.3f vx=%.3f vy=%.3f vz=%.3f",
                        tid, p.id, p.region, st.x, st.y, st.z, st.vx, st.vy, st.vz))
                end
            end
        end
        if tickCount % 600 == 0 then
            logWarn(string.format("aim.session.sample tick=%d scenario=%s targets=%d players=%d difficulty=%.3f",
                tickCount, config.scenario, targetCount, playerCount, config.difficulty))
        end
    end
end)
