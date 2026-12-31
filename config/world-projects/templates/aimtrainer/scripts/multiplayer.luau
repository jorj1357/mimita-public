-- @bind world
-- @capabilities actor.get_state, actor.remove, actor.spawn, combat.apply_damage, combat.on_hit, combat.raycast, entity.remove_part, entity.spawn_part, game.on_round_phase, game.round, log.error, log.event, log.warn, metrics.configure, metrics.feedback_get, metrics.feedback_revoke, metrics.feedback_share, metrics.load_context, metrics.load_window, metrics.note_target_switch, metrics.report, motion.clear_actor_modifiers, motion.set_actor_modifiers, npc.action, npc.clear_actor, npc.clear_move_input, npc.policy_step, npc.set_behavior, npc.set_loadout, npc.set_move_input, npc.set_policy, npc.set_tuning, on_tick, part.apply_force, part.get_state, player.equip_weapon, player.grant_weapon, player.input, player.weapon_state, project.file_read, project.file_write, session.on_request, session.on_vote_resolved, session.open_vote, session.player, session.players, session.publish, session.respond, session.role, session.set_player_spawn, session.state, session.visibility, session.visibility_clear, tool.cleanup, tool.configure, tool.equip, tool.on_event, tool.set_action, tool.state, ui.announce, world.find_actors, world.raycast, world.return_to_spawn, world.set_spawn
-- Multiplayer Luau Aim Trainer server creation (issue-61d8a9f0c427).
-- Owns four practice modes, shared/private/mixed arena policy, wall targets with
-- whole-radius bounds, one-NPC duel respawn, NPC policy/tuning application,
-- independent scores, personal metrics/feedback requests, creator config and
-- cleanup. Native owners own session authority, GUI, tools, damage and physics.
-- Server script events are emitted through log.event (producer=luau_script).

local TICK_RATE = 60
local DT = 1.0 / TICK_RATE
local CONFIG_PATH = "aim_trainer/mp_config.json"
local MODE_IDS = { strafe = 1, wall_targets = 2, widowmaker = 3, hanzo_bow = 4 }
local MODE_NAMES = { [1] = "strafe", [2] = "wall_targets", [3] = "widowmaker", [4] = "hanzo_bow" }
local TOOL_IDS = { beam = true, rifle = true, scoped = true, bow = true, grapple = true }
local function npc_tool_alias(entry)
    if entry == "ffatest_rifle" or entry == "rifle" then return "rifle" end
    if entry == "ffatest_sniper" or entry == "scoped" or entry == "sniper" or entry == "widowmaker" then return "scoped" end
    if entry == "beam" or entry == "bow" or entry == "grapple" then return entry end
    return nil
end
local PLAYER_BASE = { x = 0.0, y = -12.0, z = 1.0, yaw = 90.0 }
local NPC_BASE = { x = 0.0, y = 2.0, z = 1.0, yaw = 270.0 }
local TARGET_MODEL = "assets/objects/things/aimtrainer/target_white.glb"
local TARGET_COLORS = {
    "assets/objects/things/aimtrainer/target_white.glb",
    "assets/objects/things/aimtrainer/target_red.glb",
    "assets/objects/things/aimtrainer/target_green.glb",
    "assets/objects/things/aimtrainer/target_blue.glb",
}

local function api(ns, name)
    local t = mimita[ns]
    if type(t) ~= "table" then return nil end
    local f = t[name]
    if type(f) == "function" then return f end
    return nil
end
local function call(ns, name, ...)
    local f = api(ns, name)
    if not f then return nil end
    return f(...)
end

local hasLogEvent = api("log", "event") ~= nil
local function emit(name, fields)
    if not hasLogEvent then return end
    fields = fields or {}
    local ok = pcall(api("log", "event"), name, fields)
    if not ok then
        -- Never let telemetry failure break gameplay authority.
    end
end

local function finite(v)
    return type(v) == "number" and v == v and v ~= math.huge and v ~= -math.huge
end
local function clamp(v, lo, hi)
    if v < lo then return lo end
    if v > hi then return hi end
    return v
end
local function copy(v)
    if type(v) ~= "table" then return v end
    local out = {}
    for k, x in pairs(v) do out[k] = copy(x) end
    return out
end
local function startsWith(s, prefix)
    return string.sub(s, 1, #prefix) == prefix
end
local function sanitizeId(s)
    local out = string.gsub(tostring(s), "[^%w_%-%.]", "_")
    return string.sub(out, 1, 48)
end
local function sortedKeys(t)
    local keys = {}
    for k in pairs(t) do table.insert(keys, k) end
    table.sort(keys)
    return keys
end

-- Minimal JSON decoder for creator overrides and tunable config files.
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
            if (c >= "0" and c <= "9") or c == "-" or c == "+" or c == "." or c == "e" or c == "E" then
                pos = pos + 1
            else
                break
            end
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
            if string.sub(text, pos, pos) ~= ":" then return nil, "expected ':' after key" end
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
        return nil, "unexpected character"
    end
    local value, err = parse_value()
    if value == nil and err then return nil, err end
    skip()
    if pos <= length then return nil, "trailing data" end
    return value
end

local function default_settings()
    return {
        schema = 2,
        isolation = "mixed",
        friendly_fire = false,
        forced_mode = 0,
        default_mode = 2,
        allowed_tools = { "beam", "rifle", "scoped", "bow", "grapple" },
        spawn = { separation = 2.0, player_y = PLAYER_BASE.y, npc_y = NPC_BASE.y },
        npc = {
            attacks_enabled = true,
            aim_error_deg = 2.8,
            attack_rate_hz = 0.5,
            health = 120,
            count = 1,
            loadout = { "beam" },
            movement_profile = "left_right",
            policy = "left_right",
            interval_ticks = 60,
            reaction_ticks = 6,
            speed_scale = 1.0,
        },
        npc_difficulty = 3,
        npc_attack_rate = 0.5,
        target = {
            distance_m = 50.0,
            count = 6,
            radius_m = 0.35,
            speed_mps = 2.0,
            axes = { x = true, y = false, z = true },
            seed = 12345,
            sample_ticks = 30,
            bounds = { minX = -8.0, maxX = 8.0, minY = 37.0, maxY = 38.0, minZ = 1.5, maxZ = 7.5 },
        },
        metrics = {
            sample_ticks = 2,
            window_ticks = 120,
            gap_ticks = 12,
            punch_exclusion_ticks = 8,
            target_switch_exclusion_ticks = 6,
            include_raw_samples = false,
        },
        load_sample_ticks = 120,
    }
end

local function merge_known(dst, src)
    if type(src) ~= "table" then return dst end
    for k, v in pairs(src) do
        if type(v) == "table" and type(dst[k]) == "table" then
            merge_known(dst[k], v)
        elseif dst[k] ~= nil or type(k) == "string" then
            dst[k] = v
        end
    end
    return dst
end

local settings = default_settings()
local configSource = "defaults"
local function load_config_override()
    local text = call("project", "file_read", CONFIG_PATH)
    if type(text) ~= "string" or #text == 0 then return end
    local ok, decoded = pcall(json_decode, text)
    if not ok or type(decoded) ~= "table" then
        call("log", "error", "aim.mp.config.invalid using defaults")
        configSource = "invalid_defaults"
        return
    end
    merge_known(settings, decoded)
    configSource = CONFIG_PATH
end
local configLoaded = false
local allowedSet = {}
local function normalize_settings()
    settings.schema = 2
    if not finite(settings.default_mode) or settings.default_mode < 1 or settings.default_mode > 4 then settings.default_mode = 2 end
    if not finite(settings.forced_mode) or settings.forced_mode < 0 or settings.forced_mode > 4 then settings.forced_mode = 0 end
    if type(settings.allowed_tools) ~= "table" then settings.allowed_tools = { "beam", "rifle", "scoped", "bow", "grapple" } end
    local clean = {}
    for _, id in ipairs(settings.allowed_tools) do
        if type(id) == "string" and TOOL_IDS[id] then clean[#clean + 1] = id end
    end
    if #clean == 0 then clean = { "beam", "rifle", "scoped", "bow", "grapple" } end
    settings.allowed_tools = clean
    allowedSet = {}
    for _, id in ipairs(clean) do allowedSet[id] = true end
    if type(settings.metrics) ~= "table" then
        settings.metrics = default_settings().metrics
    end
    if not finite(tonumber(settings.load_sample_ticks)) or tonumber(settings.load_sample_ticks) < 30 then
        settings.load_sample_ticks = 120
    end
end
normalize_settings()

local tickCount = 0
local players = {}
local arenas = {}
local partArena = {}
local partTarget = {}
local lastPublishedRevision = 0
local hasHost = false
local settingsFrozen = false
local pendingStatePublish = true
local pendingScorePublishTick = 0
local proposals = {}
local activeVote = nil
local toolConfigured = {}
local toolsConfiguredTick = -1
local sessionApiAvailable = api("session", "publish") ~= nil
local metricsApiAvailable = api("metrics", "configure") ~= nil
local npcPolicyApiAvailable = api("npc", "policy_step") ~= nil
local actionApiAvailable = api("npc", "action") ~= nil
local visibilityApiAvailable = api("session", "visibility") ~= nil
local scriptReadyLogged = false
local nextLoadSampleTick = 0
-- Gate 1 preservation: the multiplayer controller stays inert until the first
-- creator/menu request (or an explicit aim_trainer/mp_config.json override) so
-- the legacy five-scenario trainer keeps its exact default behavior.
local multiplayerActive = (configSource == CONFIG_PATH)
local matchReady = false
local lastRoundPhase = ""
local nextArenaSlot = 0
local freeArenaSlots = {}
local lastLoadKey = ""
local loadContextAvailable = api("metrics", "load_context") ~= nil

local function slotOffsetX(slot)
    if slot == nil or slot <= 0 then return 0.0 end
    -- Keep arena slots inside the 64x68 training room (x in [-32, 32]).
    local r = slot % 3
    if r == 1 then return 20.0 end
    if r == 2 then return -20.0 end
    return 0.0
end

local function allocateArenaSlot()
    if #freeArenaSlots > 0 then
        return table.remove(freeArenaSlots, #freeArenaSlots)
    end
    local slot = nextArenaSlot
    nextArenaSlot = nextArenaSlot + 1
    return slot
end

local function modeName(mode)
    return MODE_NAMES[mode] or "unknown"
end

local function setAllowedTools(list)
    local clean = {}
    local seen = {}
    if type(list) == "table" then
        for _, v in ipairs(list) do
            if type(v) == "string" and TOOL_IDS[v] and not seen[v] then
                seen[v] = true
                table.insert(clean, v)
            end
        end
    end
    if #clean == 0 then return nil end
    settings.allowed_tools = clean
    allowedSet = {}
    for _, id in ipairs(clean) do allowedSet[id] = true end
    return true
end

local function validate_target_config(t)
    if type(t) ~= "table" then return false, "target must be object" end
    local radius = tonumber(t.radius_m)
    if not finite(radius) or radius < 0.05 or radius > 2.0 then return false, "radius_m out of range" end
    local count = tonumber(t.count)
    if not finite(count) or count < 1 or count > 100 then return false, "count out of range" end
    local speed = tonumber(t.speed_mps)
    if not finite(speed) or speed < 0 or speed > 15 then return false, "speed_mps out of range" end
    local dist = tonumber(t.distance_m)
    if not finite(dist) or dist < 10 or dist > 120 then return false, "distance_m out of range" end
    local seed = tonumber(t.seed)
    if not finite(seed) then return false, "seed must be finite" end
    local b = t.bounds
    if type(b) ~= "table" then return false, "bounds must be object" end
    local keys = { "minX", "maxX", "minY", "maxY", "minZ", "maxZ" }
    for _, k in ipairs(keys) do
        if not finite(tonumber(b[k])) then return false, "bounds." .. k .. " must be finite" end
    end
    local minX, maxX = tonumber(b.minX), tonumber(b.maxX)
    local minY, maxY = tonumber(b.minY), tonumber(b.maxY)
    local minZ, maxZ = tonumber(b.minZ), tonumber(b.maxZ)
    if maxX - minX < radius * 2.0 - 1e-6 then return false, "bounds X width smaller than 2*radius" end
    if maxY - minY < radius * 2.0 - 1e-6 then return false, "bounds Y width smaller than 2*radius" end
    if maxZ - minZ < radius * 2.0 - 1e-6 then return false, "bounds Z width smaller than 2*radius" end
    local axes = t.axes
    if type(axes) ~= "table" then return false, "axes must be object" end
    return true, nil
end

local function validate_npc_config(n)
    if type(n) ~= "table" then return false, "npc must be object" end
    if n.attacks_enabled ~= nil and type(n.attacks_enabled) ~= "boolean" then return false, "attacks_enabled must be boolean" end
    local err = tonumber(n.aim_error_deg)
    if err == nil or not finite(err) or err < 0 or err > 45 then return false, "aim_error_deg out of range" end
    local rate = tonumber(n.attack_rate_hz)
    if rate == nil or not finite(rate) or rate < 0 or rate > 30 then return false, "attack_rate_hz out of range" end
    local health = tonumber(n.health)
    if health == nil or not finite(health) or health < 1 or health > 10000 then return false, "health out of range" end
    local count = tonumber(n.count)
    if count == nil or not finite(count) or count < 1 or count > 16 then return false, "count out of range" end
    local interval = tonumber(n.interval_ticks)
    if interval == nil or not finite(interval) or interval < 1 or interval > 3600 then return false, "interval_ticks out of range" end
    local reaction = tonumber(n.reaction_ticks)
    if reaction == nil or not finite(reaction) or reaction < 0 or reaction > 240 then return false, "reaction_ticks out of range" end
    local kind = tostring(n.policy or "left_right")
    if kind ~= "left_right" and kind ~= "mirror" and kind ~= "anti_mirror" and kind ~= "antimirror" then
        return false, "unsupported npc policy"
    end
    if type(n.loadout) ~= "table" or #n.loadout < 1 then return false, "loadout must be non-empty array" end
    if #n.loadout > 16 then return false, "loadout allows at most 16 entries" end
    for _, v in ipairs(n.loadout) do
        if type(v) ~= "string" or #v == 0 or #v > 64 then return false, "invalid loadout entry" end
        if not npc_tool_alias(v) then return false, "unsupported loadout tool " .. tostring(v) end
    end
    if n.speed_scale ~= nil then
        local sc = tonumber(n.speed_scale)
        if sc == nil or not finite(sc) or sc < 0 or sc > 2 then return false, "speed_scale out of range" end
    end
    if n.movement_profile ~= nil and (type(n.movement_profile) ~= "string" or #n.movement_profile > 64) then
        return false, "invalid movement_profile"
    end
    return true, nil
end

-- ── Tools / metrics configuration ───────────────────────────────────────
local function configure_tools(force)
    if tickCount == toolsConfiguredTick and not force then return end
    toolsConfiguredTick = tickCount
    -- Flat spec keys exactly as published by Worker B (src/tools/aim-tool-runtime.h).
    local tools = {
        beam = {
            range = 80.0, width = 0.03, damage_per_tick = 1,
            clip = 999999, reserve = 999999,
            color = { 0.45, 0.8, 1.0 },
        },
        scoped = {
            charge_ticks = 60,
            fov_scale = 0.5, sensitivity_scale = 0.5, speed_scale = 0.5,
            body_min = 15, body_max = 75, head_min = 45, head_max = 225,
            clip = 999, reserve = 9999,
        },
        bow = {
            charge_ticks = 60,
            min_speed = 10.0, max_speed = 50.0,
            body_min = 20, body_max = 80, head_min = 50, head_max = 200,
            radius = 0.15, gravity = 9.81, stuck_visual_ticks = 60,
            clip = 999, reserve = 9999,
            color = { 0.9, 0.78, 0.35 },
        },
        grapple = {
            max_speed = 50.0, hook_speed = 35.0, hook_radius = 0.15,
            gravity = 9.81, max_distance = 120.0, detach_distance = 1.25,
            color = { 0.8, 0.85, 0.95 },
        },
    }
    for _, toolId in ipairs({ "beam", "scoped", "bow", "grapple" }) do
        local f = api("tool", "configure")
        if f then
            local ok, err = f(toolId, tools[toolId])
            toolConfigured[toolId] = ok and true or false
            if not ok then
                emit("aim.tool.configure_failed", { tool = toolId, reason = tostring(err), tick = tickCount })
            end
        end
    end
end

local function configure_metrics()
    local f = api("metrics", "configure")
    if not f then return end
    local ok, err = f({
        sample_ticks = settings.metrics.sample_ticks,
        window_ticks = settings.metrics.window_ticks,
        gap_ticks = settings.metrics.gap_ticks,
        punch_exclusion_ticks = settings.metrics.punch_exclusion_ticks,
        target_switch_exclusion_ticks = settings.metrics.target_switch_exclusion_ticks,
        include_raw_samples = settings.metrics.include_raw_samples == true,
        max_players = 256,
    })
    if ok == false then
        emit("aim.metrics.configure_rejected", { reason = tostring(err or "invalid"), tick = tickCount })
    end
end

local function sanitize_settings_sections()
    local defaults = default_settings()
    if not validate_target_config(settings.target) then
        settings.target = defaults.target
        call("log", "error", "aim.mp.config.invalid_target using defaults")
    end
    if not validate_npc_config(settings.npc) then
        settings.npc = defaults.npc
        call("log", "error", "aim.mp.config.invalid_npc using defaults")
    end
    if type(settings.metrics) ~= "table" then
        settings.metrics = defaults.metrics
    end
end

local function ensure_config_loaded()
    if configLoaded then return end
    configLoaded = true
    load_config_override()
    normalize_settings()
    sanitize_settings_sections()
    if configSource == CONFIG_PATH then
        multiplayerActive = true
    end
    configure_tools(true)
    configure_metrics()
end

-- ── Session state and publishing ────────────────────────────────────────
local function build_state_table()
    -- Compact representation stays below the 16 KiB session publish limit with
    -- 100 participants + 100 private arenas. Full detail travels in script
    -- events and session responses.
    local arenaIndex = {}
    local alist = {}
    for _, key in ipairs(sortedKeys(arenas)) do
        local a = arenas[key]
        local idx = #alist + 1
        arenaIndex[key] = idx
        local viewers = 0
        for _ in pairs(a.viewers or {}) do viewers = viewers + 1 end
        alist[#alist + 1] = {
            i = idx, m = a.mode, k = a.kind,
            v = viewers, t = a.mode == 2 and #a.targets or 0,
            n = a.mode ~= 2 and (a.npcAliveCount or 0) or 0,
        }
    end
    local plist = {}
    for _, id in ipairs(sortedKeys(players)) do
        local rec = players[id]
        plist[#plist + 1] = {
            i = id,
            r = rec.role == "host" and "h" or "p",
            m = rec.mode or settings.default_mode,
            s = rec.space == "private" and "p" or "g",
            t = rec.tool_pref or "",
            a = arenaIndex[rec.arena or ""] or 0,
            c = rec.score or 0, h = rec.hits or 0, sh = rec.shots or 0,
        }
    end
    local publicSettings = copy(settings)
    publicSettings.allowed_tools = table.concat(settings.allowed_tools or {}, ",")
    publicSettings.npc_attack_rate = settings.npc and settings.npc.attack_rate_hz or 0.5
    publicSettings.npc_difficulty = settings.npc_difficulty or 3
    return {
        schema = 2,
        controller = "aimtrainer_mp",
        host_present = hasHost,
        settings_frozen = settingsFrozen,
        settings = publicSettings,
        players = plist,
        arenas = alist,
        vote = activeVote,
    }
end

local function publish_state(force)
    if not sessionApiAvailable then return end
    if not force and not pendingStatePublish then return end
    pendingStatePublish = false
    local f = api("session", "publish")
    if not f then return end
    local ok, revision = pcall(f, build_state_table())
    if ok and type(revision) == "number" then
        lastPublishedRevision = revision
        emit("aim.state.published", { revision = revision, tick = tickCount, players = #sortedKeys(players) })
    else
        call("log", "warn", "aim.mp.state_publish_failed")
    end
end

local function mark_dirty()
    pendingStatePublish = true
end

-- ── Player and arena helpers ────────────────────────────────────────────
local function new_player(id, role, name)
    return {
        id = id,
        name = name or ("player_" .. tostring(id)),
        role = role or "player",
        connected = true,
        mode_pref = nil,
        mode = settings.default_mode,
        space = (settings.isolation == "private") and "private" or "group",
        tool_pref = "",
        arena = nil,
        score = 0, shots = 0, hits = 0, misses = 0, headshots = 0, eliminations = 0,
        damage_dealt = 0,
        eligible_ticks = 0, on_target_ticks = 0,
        acquisition_sum_ticks = 0, acquisition_count = 0,
        reacquisition_sum_ticks = 0, reacquisition_count = 0, reacquisition_failed = 0,
        last_hit_target = nil,
        pending_reacq = {},
        tool = nil, tool_ready = false, tool_retry_tick = 0,
        last_magazine = nil,
        last_hit_tick = -1000,
        last_fire_tick = -1000,
        native_hit_tick = -1000,
        spawn_placed = false,
        alive = true,
        death_tick = 0,
        last_target_switch_tick = -1000,
        last_weapon_missing_log = -1000,
        last_tool_emit = "",
    }
end

local function player_list_from_session()
    local f = api("session", "players")
    if f then
        local ok, list = pcall(f)
        if ok and type(list) == "table" then return list, true end
        return {}, true
    end
    local ids = call("world", "find_actors", { kind = "player" }) or {}
    local list = {}
    for index, id in ipairs(ids) do
        list[#list + 1] = { id = id, role = (index == 1) and "host" or "player", connected = true }
    end
    return list, false
end

local function arena_scope_id(arenaId)
    return "aim_" .. sanitizeId(arenaId)
end

local function update_visibility(arena)
    if not visibilityApiAvailable then return end
    local viewers = {}
    for _, pid in ipairs(sortedKeys(arena.viewers or {})) do viewers[#viewers + 1] = pid end
    if #viewers == 0 then
        if arena.visKey ~= nil and arena.visKey ~= "" then
            local clear = api("session", "visibility_clear")
            if clear then clear(arena.scopeId) end
        end
        arena.visKey = ""
        return
    end
    local parts, actors = {}, {}
    for _, p in pairs(arena.parts or {}) do parts[#parts + 1] = p end
    for _, id in pairs(arena.actors or {}) do actors[#actors + 1] = id end
    table.sort(parts)
    table.sort(actors)
    local key = table.concat(viewers, ",") .. "|" .. table.concat(parts, ",") ..
        "|" .. table.concat(actors, ",")
    if arena.visKey == key then return end
    arena.visKey = key
    local vis = api("session", "visibility")
    if vis then
        vis(arena.scopeId, viewers, { parts = parts, actors = actors })
    end
end

local function remove_target_part(arena, partId)
    if partId then
        partArena[partId] = nil
        partTarget[partId] = nil
        if arena.parts then arena.parts[partId] = nil end
        call("entity", "remove_part", partId)
    end
end

local function clear_arena_entities(arena, reason)
    local removedParts = 0
    local removedNpcs = 0
    if arena.targets then
        for _, target in pairs(arena.targets) do
            if target.partId then
                remove_target_part(arena, target.partId)
                removedParts = removedParts + 1
            end
        end
    end
    arena.targets = {}
    if arena.parts then
        for partId in pairs(arena.parts) do
            call("entity", "remove_part", partId)
            partArena[partId] = nil
            partTarget[partId] = nil
            removedParts = removedParts + 1
        end
    end
    arena.parts = {}
    if arena.npcs then
        for _, slot in ipairs(arena.npcs) do
            if slot.actor and slot.actor > 0 then
                local cleanup = api("tool", "cleanup")
                if cleanup then pcall(cleanup, slot.actor, reason or "arena_cleanup") end
                call("npc", "clear_actor", slot.actor)
                call("npc", "clear_move_input", slot.actor)
                call("actor", "remove", slot.actor)
                removedNpcs = removedNpcs + 1
            end
        end
    end
    arena.npcs = {}
    arena.actors = {}
    arena.npcAliveCount = 0
    arena.initialized = false
    arena.targetSampleTick = 0
    emit("aim.session.cleaned", {
        arena = arena.id, reason = reason or "clear", tick = tickCount,
        parts_removed = removedParts, npcs_removed = removedNpcs,
    })
    update_visibility(arena)
end

local function cleanup_arena(arena, reason)
    clear_arena_entities(arena, reason)
    if visibilityApiAvailable then
        local clear = api("session", "visibility_clear")
        if clear then clear(arena.scopeId) end
    end
    arena.visKey = ""
    if arena.slot ~= nil then
        table.insert(freeArenaSlots, arena.slot)
        arena.slot = nil
    end
    arenas[arena.id] = nil
end

local function cleanup_player(id, reason)
    local rec = players[id]
    if not rec then return end
    local cleanup = api("tool", "cleanup")
    if cleanup then pcall(cleanup, id, reason or "disconnect") end
    emit("aim.session.cleaned", {
        player = id, arena = rec.arena or "", reason = reason or "disconnect",
        tick = tickCount, score = rec.score or 0,
    })
    if rec.arena and arenas[rec.arena] then
        arenas[rec.arena].viewers[id] = nil
    end
end

local function desired_arena_key(rec)
    local mode = rec.mode
    local iso = settings.isolation
    if iso == "private" then
        return "private_" .. tostring(rec.id) .. "_m" .. tostring(mode), "private"
    elseif iso == "shared" then
        return "shared_m" .. tostring(mode), "shared"
    else
        if rec.space == "private" then
            return "private_" .. tostring(rec.id) .. "_m" .. tostring(mode), "private"
        end
        return "shared_m" .. tostring(mode), "group"
    end
end

local function ensure_arena(key, mode, kind, firstPlayerId)
    local arena = arenas[key]
    if not arena then
        local slot = allocateArenaSlot()
        arena = {
            id = key,
            scopeId = arena_scope_id(key),
            mode = mode,
            kind = kind,
            slot = slot,
            originX = slotOffsetX(slot),
            viewers = {},
            parts = {},
            actors = {},
            targets = {},
            npcs = {},
            initialized = false,
            npcGeneration = 0,
            npcAliveCount = 0,
            targetSerial = 0,
            targetSampleTick = 0,
            spawnOwner = firstPlayerId,
            nextTargetRespawnTick = 0,
            visKey = nil,
        }
        arenas[key] = arena
    end
    arena.mode = mode
    return arena
end

local function spawn_point_for_player(arena, pid)
    local viewers = sortedKeys(arena.viewers)
    local index = 1
    for i, id in ipairs(viewers) do if id == pid then index = i break end end
    local sep = tonumber(settings.spawn and settings.spawn.separation) or 2.0
    local offset = clamp((index - 1) * sep, -4.0, 4.0)
    return {
        x = (arena.originX or 0.0) + offset,
        y = tonumber(settings.spawn and settings.spawn.player_y) or PLAYER_BASE.y,
        z = PLAYER_BASE.z,
        yaw = PLAYER_BASE.yaw,
    }
end

local function set_player_spawn_pose(pid, pose, reason)
    local f = api("session", "set_player_spawn")
    if f then
        local ok = f(pid, pose)
        if ok ~= false then return true end
    end
    local ws = api("world", "set_spawn")
    local wr = api("world", "return_to_spawn")
    if ws and wr then
        ws({ x = pose.x, y = pose.y, z = pose.z })
        wr(pid)
        return true
    end
    return false
end

local function desired_tool_for(rec)
    local mode = rec.mode
    local pref = rec.tool_pref or ""
    if mode == 1 then
        if pref == "rifle" and allowedSet["rifle"] then return "rifle" end
        if allowedSet["beam"] then return "beam" end
        if allowedSet["rifle"] then return "rifle" end
        return "none"
    elseif mode == 2 then
        if pref == "beam" and allowedSet["beam"] then return "beam" end
        if allowedSet["rifle"] then return "rifle" end
        if allowedSet["beam"] then return "beam" end
        return "none"
    elseif mode == 3 then
        return allowedSet["scoped"] and "scoped" or "none"
    else
        if pref == "grapple" and allowedSet["grapple"] then return "grapple" end
        if allowedSet["bow"] then return "bow" end
        if allowedSet["grapple"] then return "grapple" end
        return "none"
    end
end

local function equip_player_tool(rec, force)
    local desired = desired_tool_for(rec)
    if not force and rec.tool == desired and rec.tool_ready then return end
    if not force and tickCount < rec.tool_retry_tick then return end
    rec.tool_retry_tick = tickCount + 60
    if desired == "rifle" then
        local grant = api("player", "grant_weapon")
        local equip = api("player", "equip_weapon")
        if grant and equip then
            grant(rec.id, "ffatest_rifle", { ammo = 999, reserve_ammo = 9999 })
            local ok = equip(rec.id, "ffatest_rifle")
            rec.tool_equipped = ok and true or false
        end
    elseif desired == "beam" or desired == "scoped" or desired == "bow" or desired == "grapple" then
        local equip = api("tool", "equip")
        if equip then
            local ok, err = equip(rec.id, desired)
            rec.tool_equipped = ok and true or false
            if not ok then
                rec.tool_last_error = tostring(err or "equip_failed")
            end
        end
    else
        rec.tool_equipped = false
    end
    rec.tool = desired
    rec.tool_ready = rec.tool_equipped
    rec.last_magazine = nil
    if rec.tool_ready then
        emit("aim.tool.equipped", {
            actor = rec.id, actor_kind = "player", tool = desired,
            mode = rec.mode, arena = rec.arena or "", tick = tickCount,
            revision = lastPublishedRevision,
        })
    elseif desired ~= "none" then
        emit("aim.tool.equip_rejected", {
            actor = rec.id, actor_kind = "player", tool = desired,
            reason = tostring(rec.tool_last_error or "unavailable"), tick = tickCount,
        })
    end
end

local function refresh_player_arena(rec)
    local effectiveMode = settings.forced_mode > 0 and settings.forced_mode or rec.mode_pref or settings.default_mode
    rec.mode = effectiveMode
    local key, kind = desired_arena_key(rec)
    local oldKey = rec.arena
    if oldKey ~= key then
        if oldKey and arenas[oldKey] then
            arenas[oldKey].viewers[rec.id] = nil
        end
        rec.arena = key
        rec.spawn_placed = false
        rec.pending_reacq = {}
        rec.last_magazine = nil
        rec.tool = nil
        rec.tool_ready = false
        rec.tool_retry_tick = 0
        rec.session_start_tick = nil
        rec.last_hit_target = nil
        rec.last_aim_target = nil
        rec.last_hit_tick = -1000
        rec.native_hit_tick = -1000
        local arena = ensure_arena(key, rec.mode, kind, rec.id)
        arena.viewers[rec.id] = true
        emit("aim.arena.assigned", {
            player = rec.id, arena = key, mode = rec.mode, mode_name = modeName(rec.mode),
            kind = kind, isolation = settings.isolation, tick = tickCount,
            revision = lastPublishedRevision,
        })
        emit("aim.mode.started", {
            mode = rec.mode, mode_name = modeName(rec.mode), arena = key,
            owner = rec.id, session = key, tick = tickCount,
            revision = lastPublishedRevision,
        })
    elseif arenas[key] then
        arenas[key].viewers[rec.id] = true
    end
end

local function place_player_in_arena(arena, rec)
    if not rec.spawn_placed then
        local pose = spawn_point_for_player(arena, rec.id)
        rec.spawn_pose = pose
        local ok = set_player_spawn_pose(rec.id, pose, "spawn")
        rec.spawn_placed = true
        emit("aim.player.spawned", {
            actor = rec.id, actor_kind = "player", arena = arena.id,
            side = "player_side_a", position = { x = pose.x, y = pose.y, z = pose.z },
            tick = tickCount, spawn_applied = ok and true or false,
        })
    end
    equip_player_tool(rec, false)
end

-- ── Wall targets (mode 2) ───────────────────────────────────────────────
local function make_rng(seed)
    local state = math.floor(math.abs(seed)) % 2147483647
    if state <= 0 then state = 1 end
    return function()
        state = (state * 48271) % 2147483647
        return state / 2147483647.0
    end
end

local function effective_bounds(bounds, radius)
    local r = radius
    return {
        xMin = bounds.minX + r, xMax = bounds.maxX - r,
        yMin = bounds.minY + r, yMax = bounds.maxY - r,
        zMin = bounds.minZ + r, zMax = bounds.maxZ - r,
    }
end

local function arena_target_bounds(arena, tcfg)
    local b = tcfg.bounds
    local dx = arena.originX or 0.0
    return {
        minX = b.minX + dx, maxX = b.maxX + dx,
        minY = b.minY, maxY = b.maxY,
        minZ = b.minZ, maxZ = b.maxZ,
    }
end

local function spawn_wall_target(arena, slotIndex)
    local tcfg = settings.target
    local rng = make_rng(tonumber(tcfg.seed) + slotIndex * 7919)
    local radius = tonumber(tcfg.radius_m)
    local bounds = arena_target_bounds(arena, tcfg)
    local inset = effective_bounds(bounds, radius)
    local function pick(lo, hi)
        return lo + (hi - lo) * rng()
    end
    local x = pick(inset.xMin, inset.xMax)
    local y = pick(inset.yMin, inset.yMax)
    local z = pick(inset.zMin, inset.zMax)
    local axes = tcfg.axes
    local model = TARGET_COLORS[((slotIndex - 1) % #TARGET_COLORS) + 1] or TARGET_MODEL
    local partId = call("entity", "spawn_part", {
        x = x, y = y, z = z,
        hx = radius, hy = radius, hz = radius,
        shape = "box",
        model = model,
        density = 1.0, friction = 0.0, restitution = 0.0,
        damping = 0.0, angular_damping = 0.0, gravity = 0.0,
        anchored = false, replicate = true,
    })
    if type(partId) ~= "number" or partId <= 0 then
        emit("aim.target.spawn_failed", { arena = arena.id, slot = slotIndex, tick = tickCount })
        return nil
    end
    arena.targetSerial = arena.targetSerial + 1
    local target = {
        id = arena.targetSerial,
        slot = slotIndex,
        partId = partId,
        arena = arena.id,
        x = x, y = y, z = z,
        vx = 0.0, vy = 0.0, vz = 0.0,
        dirX = (rng() < 0.5) and -1.0 or 1.0,
        dirY = (rng() < 0.5) and -1.0 or 1.0,
        dirZ = (rng() < 0.5) and -1.0 or 1.0,
        radius = radius,
        bounds = bounds,
        axes = copy(tcfg.axes),
        speed = tonumber(tcfg.speed_mps),
        seed = tonumber(tcfg.seed),
        spawnTick = tickCount,
        reversalCount = 0,
    }
    if not axes.x then target.dirX = 0.0 end
    if not axes.y then target.dirY = 0.0 end
    if not axes.z then target.dirZ = 0.0 end
    arena.targets[slotIndex] = target
    arena.parts[partId] = partId
    partArena[partId] = arena.id
    partTarget[partId] = target
    emit("aim.target.spawned", {
        target = target.id, arena = arena.id, slot = slotIndex,
        part = partId, center = { x = x, y = y, z = z }, radius = radius,
        bounds = copy(bounds), axes = copy(tcfg.axes),
        speed = tcfg.speed_mps, seed = tcfg.seed, tick = tickCount,
        distance_m = math.abs(y - ((settings.spawn and settings.spawn.player_y) or PLAYER_BASE.y)),
    })
    emit("aim.target.sample", {
        target = target.id, arena = arena.id,
        center = { x = x, y = y, z = z },
        bounds = copy(bounds), radius = radius,
        axes = copy(tcfg.axes), speed = tcfg.speed_mps,
        tick = tickCount, seed = tcfg.seed,
    })
    return target
end

local function spawn_wall_targets(arena)
    local count = math.floor(tonumber(settings.target.count) or 6)
    for i = 1, count do
        local target = spawn_wall_target(arena, i)
        if not target then break end
    end
end

local function target_bounds_check_and_clamp(arena, target, nextAxis)
    local r = target.radius
    local b = target.bounds
    local checks = {
        x = { target.x, b.minX + r, b.maxX - r, "X" },
        y = { target.y, b.minY + r, b.maxY - r, "Y" },
        z = { target.z, b.minZ + r, b.maxZ - r, "Z" },
    }
    local item = checks[nextAxis]
    local value, lo, hi = item[1], item[2], item[3]
    if value < lo - 0.0001 or value > hi + 0.0001 then
        emit("aim.target.bounds_violation", {
            target = target.id, arena = arena.id, axis = item[4],
            center = { x = target.x, y = target.y, z = target.z },
            bounds = copy(b), radius = r, tick = tickCount,
            lo = lo, hi = hi,
        })
        value = clamp(value, lo, hi)
        return value
    end
    return clamp(value, lo, hi)
end

local function update_target_motion(arena, target)
    local axes = target.axes
    local speed = target.speed or 0.0
    if speed <= 0.0001 then
        target.vx, target.vy, target.vz = 0.0, 0.0, 0.0
        return false
    end
    local enabledCount = 0
    if axes.x then enabledCount = enabledCount + 1 end
    if axes.y then enabledCount = enabledCount + 1 end
    if axes.z then enabledCount = enabledCount + 1 end
    if enabledCount < 1 then
        target.vx, target.vy, target.vz = 0.0, 0.0, 0.0
        return false
    end
    local axisSpeed = speed / math.sqrt(enabledCount)
    local reversed = false
    local function stepAxis(pos, dir, enabled, lo, hi, axisName)
        if not enabled then return pos, 0.0, dir end
        local v = dir * axisSpeed
        local nextPos = pos + v * DT
        if nextPos < lo or nextPos > hi then
            -- Clamp then reverse so the whole sphere stays inside the bounds.
            nextPos = clamp(nextPos, lo, hi)
            dir = -dir
            v = dir * axisSpeed
            reversed = true
        end
        return nextPos, v, dir
    end
    -- Clamp initial centre to this target's authored radius-inset bounds.
    local nb = target.bounds
    local r = target.radius
    target.x = clamp(target.x, nb.minX + r, nb.maxX - r)
    target.y = clamp(target.y, nb.minY + r, nb.maxY - r)
    target.z = clamp(target.z, nb.minZ + r, nb.maxZ - r)
    local nx, nvx, ndx = stepAxis(target.x, target.dirX, axes.x, nb.minX + r, nb.maxX - r, "X")
    local ny, nvy, ndy = stepAxis(target.y, target.dirY, axes.y, nb.minY + r, nb.maxY - r, "Y")
    local nz, nvz, ndz = stepAxis(target.z, target.dirZ, axes.z, nb.minZ + r, nb.maxZ - r, "Z")
    target.x, target.vx, target.dirX = nx, nvx, ndx
    target.y, target.vy, target.dirY = ny, nvy, ndy
    target.z, target.vz, target.dirZ = nz, nvz, ndz
    target.x = target_bounds_check_and_clamp(arena, target, "x")
    target.y = target_bounds_check_and_clamp(arena, target, "y")
    target.z = target_bounds_check_and_clamp(arena, target, "z")
    if reversed then
        target.reversalCount = target.reversalCount + 1
        emit("aim.target.reversal", {
            target = target.id, arena = arena.id, tick = tickCount,
            count = target.reversalCount,
            center = { x = target.x, y = target.y, z = target.z },
            bounds = copy(nb), radius = r,
        })
    end
    return reversed
end

local function apply_target_force(arena, target)
    local st = call("part", "get_state", target.partId)
    if not st then return end
    local posK = 8.0
    local velK = 0.42
    local wantVx = target.vx + clamp((target.x - st.x) * posK, -8.0, 8.0)
    local wantVy = target.vy + clamp((target.y - st.y) * posK, -8.0, 8.0)
    local wantVz = target.vz + clamp((target.z - st.z) * posK, -8.0, 8.0)
    local mass = st.mass or 0.01
    if mass < 0.0001 then mass = 0.0001 end
    local fx = (wantVx - st.vx) * velK * TICK_RATE * mass
    local fy = (wantVy - st.vy) * velK * TICK_RATE * mass
    local fz = (wantVz - st.vz) * velK * TICK_RATE * mass
    call("part", "apply_force", target.partId, fx, fy, fz)
end

local function tick_wall_targets(arena)
    local sampleInterval = math.max(1, math.floor(tonumber(settings.target.sample_ticks) or 30))
    local dueSample = tickCount >= (arena.targetSampleTick or 0)
    for _, target in pairs(arena.targets) do
        local reversed = update_target_motion(arena, target)
        apply_target_force(arena, target)
        if reversed or dueSample then
            if dueSample then arena.targetSampleTick = tickCount + sampleInterval end
            emit("aim.target.sample", {
                target = target.id, arena = arena.id,
                center = { x = target.x, y = target.y, z = target.z },
                bounds = copy(target.bounds), radius = target.radius,
                axes = copy(target.axes), speed = target.speed,
                tick = tickCount, seed = target.seed,
                reversals = target.reversalCount,
            })
        end
    end
end

-- ── NPC setup, policy and actions (modes 1, 3, 4) ───────────────────────
local function npc_effective_loadout(tuning)
    local out = {}
    for _, entry in ipairs((tuning or settings.npc).loadout or {}) do
        local tool = npc_tool_alias(entry)
        if tool then out[#out + 1] = tool end
    end
    if #out == 0 then out[1] = "beam" end
    return out
end

local function npc_tool_for_mode(mode, tuning)
    if mode == 2 then return "none" end
    local loadout = npc_effective_loadout(tuning)
    local preferred = loadout[1]
    if TOOL_IDS[preferred] then return preferred end
    if mode == 3 then return "scoped" end
    if mode == 4 then return "bow" end
    return "beam"
end

local function native_loadout_for(loadout)
    -- Native NPC AI must never fire on its own (attacks_enabled=false): keep
    -- the native inventory unarmed and drive every attack through the shared
    -- scripted tool/combat path (tool.equip + tool.set_action).
    return { "nothing" }
end

local function configure_npc_actor(arena, slot, actorId)
    local tuning = settings.npc
    local tool = npc_tool_for_mode(arena.mode, tuning)
    local loadout = npc_effective_loadout(tuning)
    local nativeLoadout = native_loadout_for(loadout)
    -- Idle behavior profile (aggression 0) guarantees native NPC AI never fires
    -- on its own; all NPC attacks come from the shared scripted tool/combat path.
    call("npc", "set_behavior", actorId, "idle")
    call("npc", "set_loadout", actorId, nativeLoadout, nativeLoadout[1])
    local setTuning = api("npc", "set_tuning")
    if setTuning then
        pcall(setTuning, actorId, {
            aim_error_deg = tuning.aim_error_deg,
            attack_rate_hz = tuning.attack_rate_hz,
            attacks_enabled = tuning.attacks_enabled,
            health = tuning.health,
            movement_profile = tuning.movement_profile,
            allowed_loadout = loadout,
            allowed_tools = settings.allowed_tools,
        })
    end
    local setPolicy = api("npc", "set_policy")
    if setPolicy then
        pcall(setPolicy, actorId, {
            kind = tuning.policy,
            interval_ticks = tuning.interval_ticks,
            reaction_ticks = tuning.reaction_ticks,
            speed_scale = tuning.speed_scale,
        })
    end
    if tool == "beam" or tool == "scoped" or tool == "bow" or tool == "grapple" then
        local equip = api("tool", "equip")
        if equip then pcall(equip, actorId, tool) end
    end
    slot.tool = tool
    slot.tool_ready = tool ~= "none"
    emit("aim.npc.configured", {
        actor = actorId, actor_kind = "npc", arena = arena.id, mode = arena.mode,
        profile = tuning.movement_profile, policy = tuning.policy,
        health = tuning.health, allowed = copy(loadout), allowed_tools = copy(settings.allowed_tools),
        aim_error_deg = tuning.aim_error_deg, attack_rate_hz = tuning.attack_rate_hz,
        attacks_enabled = tuning.attacks_enabled == true,
        interval_ticks = tuning.interval_ticks, reaction_ticks = tuning.reaction_ticks,
        tool = tool, tool_ready = slot.tool_ready,
        count = math.max(1, math.floor(tonumber(tuning.count) or 1)),
        assigned_side = "npc_side_b", opposed_player_side = "player_side_a",
        spawn_position = { x = slot.spawnPose and slot.spawnPose.x or 0.0,
                           y = slot.spawnPose and slot.spawnPose.y or 0.0,
                           z = slot.spawnPose and slot.spawnPose.z or 0.0 },
        tick = tickCount,
    })
end

local function spawn_npc_slot(arena, slot, isRespawn, previousActor, deathTick)
    local tuning = settings.npc
    local count = math.max(1, math.floor(tonumber(tuning.count) or 1))
    local sep = tonumber(settings.spawn and settings.spawn.separation) or 2.0
    local npcY = tonumber(settings.spawn and settings.spawn.npc_y) or NPC_BASE.y
    local offsetX = 0.0
    local offsetY = 0.0
    if sep > 0 then
        offsetX = (slot.index - 1) * sep
    else
        -- Zero/negative lateral separation: depth-align slots so actor-pair
        -- collision never overlaps two NPCs at the same point.
        local depth = tonumber(settings.spawn and settings.spawn.npc_depth_separation_m) or 2.0
        if depth <= 0 then depth = 2.0 end
        offsetY = (slot.index - 1) * depth
    end
    local pose = {
        x = (arena.originX or 0.0) + offsetX,
        y = npcY + offsetY,
        z = NPC_BASE.z,
        yaw = NPC_BASE.yaw,
    }
    local name = "aim_" .. sanitizeId(arena.id) .. "_npc_" .. tostring(slot.index) .. "_g" .. tostring(slot.generation)
    local loadout = npc_effective_loadout(tuning)
    local nativeLoadout = native_loadout_for(loadout)
    -- Ensure one actor per slot: remove the eliminated actor before spawning the
    -- replacement so no duplicate NPC can exist even transiently.
    if previousActor and previousActor > 0 then
        call("actor", "remove", previousActor)
    end
    local id = call("actor", "spawn", {
        name = name,
        position = { x = pose.x, y = pose.y, z = pose.z },
        behavior = "idle",
        hp = tuning.health,
        difficulty = 1.0,
        loadout = nativeLoadout,
        weapon = nativeLoadout[1],
    })
    if type(id) ~= "number" or id <= 0 then
        slot.actor = nil
        slot.spawnPending = true
        emit("aim.npc.spawn_failed", { arena = arena.id, slot = slot.index, tick = tickCount })
        return false
    end
    slot.actor = id
    slot.spawnPose = pose
    slot.alive = true
    slot.spawnPending = false
    slot.spawnTick = tickCount
    slot.action = {
        phase = "idle", fireHeld = false, scopeHeld = false, grappleHeld = false,
        prevFire = false, prevScope = false, prevGrapple = false,
        phaseStart = 0, holdUntil = 0, lastEmit = "", lastAction = "",
    }
    arena.actors[id] = id
    configure_npc_actor(arena, slot, id)
    if isRespawn then
        emit("aim.respawned", {
            actor = id, previous_actor = previousActor or 0, actor_kind = "npc",
            arena = arena.id, mode = arena.mode, assigned_side = "npc_side_b",
            position = { x = pose.x, y = pose.y, z = pose.z },
            death_tick = deathTick or tickCount, spawn_tick = tickCount,
            generation = slot.generation, npc_count = #arena.npcs, tick = tickCount,
        })
    end
    return true
end

local function spawn_npcs(arena)
    local count = math.max(1, math.floor(tonumber(settings.npc.count) or 1))
    arena.npcs = {}
    arena.npcAliveCount = 0
    if arena.mode == 2 then return end
    for i = 1, count do
        local slot = {
            index = i, actor = nil, alive = false, generation = 0,
            spawnPending = true, lastPolicy = nil, lastPolicyEmitTick = -1000,
            lateralHistory = {}, lastSign = 1, lastMirrorSign = 0,
        }
        arena.npcs[i] = slot
        slot.generation = slot.generation + 1
        if spawn_npc_slot(arena, slot, false) then
            arena.npcAliveCount = arena.npcAliveCount + 1
        end
    end
end

local function local_policy_step(arena, slot, rec, npcState, pstate)
    local tuning = settings.npc
    local kind = tuning.policy or "left_right"
    local interval = math.max(1, math.floor(tonumber(tuning.interval_ticks) or 60))
    local reaction = math.max(0, math.floor(tonumber(tuning.reaction_ticks) or 6))
    local dx = pstate.x - npcState.x
    local dy = pstate.y - npcState.y
    local planar = math.sqrt(dx * dx + dy * dy)
    local dirX, dirY = 1.0, 0.0
    if planar > 0.0005 then dirX, dirY = dx / planar, dy / planar end
    local lateralX, lateralY = -dirY, dirX
    local sign = 0
    if rec and rec.alive and not string.find(kind, "mirror") then
        sign = ((math.floor(tickCount / interval) % 2) == 0) and 1 or -1
    else
        local pvx, pvy = (pstate.vx or 0.0), (pstate.vy or 0.0)
        local proj = pvx * lateralX + pvy * lateralY
        if slot.lastHistoryTick ~= tickCount then
            slot.lastHistoryTick = tickCount
            slot.lateralHistory[#slot.lateralHistory + 1] = { tick = tickCount, value = proj }
            while #slot.lateralHistory > 240 do table.remove(slot.lateralHistory, 1) end
        end
        local delayed = 0.0
        local wantTick = tickCount - reaction
        for i = #slot.lateralHistory, 1, -1 do
            if slot.lateralHistory[i].tick <= wantTick then delayed = slot.lateralHistory[i].value break end
        end
        local mirrorSign = 0
        if delayed > 0.001 then mirrorSign = 1 elseif delayed < -0.001 then mirrorSign = -1 end
        if kind == "mirror" then sign = mirrorSign else sign = -mirrorSign end
    end
    local speedScale = tonumber(tuning.speed_scale) or 1.0
    local moveX = lateralX * sign * speedScale
    local moveY = lateralY * sign * speedScale
    local len = math.sqrt(moveX * moveX + moveY * moveY)
    if len > 1.0 and len > 0.0001 then moveX, moveY = moveX / len, moveY / len end
    local attackWindow = false
    local intervalTicks = interval
    if tuning.attacks_enabled and tuning.attack_rate_hz > 0 then
        intervalTicks = math.max(1, math.floor(60.0 / tuning.attack_rate_hz + 0.5))
        attackWindow = tickCount > 0 and (tickCount % intervalTicks) == 0
    end
    local hash = (slot.index * 73856093 + tickCount * 19349663 + arena.mode * 83492791) % 10000
    local err = ((hash / 10000.0) * 2.0 - 1.0) * (tonumber(tuning.aim_error_deg) or 0.0)
    return {
        move_x = moveX, move_y = moveY,
        strafe_sign = sign,
        desired_yaw_deg = math.deg(math.atan2(dirY, dirX)),
        aim_error_yaw_deg = err,
        aim_error_pitch_deg = err * 0.5,
        attack_window = attackWindow,
        attacks_enabled = tuning.attacks_enabled == true and tuning.attack_rate_hz > 0,
        interval_ticks = intervalTicks,
        reaction_ticks = reaction,
        kind = kind,
        decision_id = tickCount,
    }
end

local function call_policy_step(arena, slot, rec, actorId, actorState, playerState)
    local f = api("npc", "policy_step")
    if f then
        local obs = {
            tick = tickCount,
            npc_x = actorState.x, npc_y = actorState.y, npc_z = actorState.z,
            player_x = playerState.x, player_y = playerState.y, player_z = playerState.z,
            player_vx = playerState.vx or 0.0, player_vy = playerState.vy or 0.0,
            player_vz = playerState.vz or 0.0,
            npc_yaw_deg = actorState.yaw or 0.0,
            npc_alive = true,
            player_alive = rec and rec.alive or false,
        }
        local ok, out = pcall(f, actorId, obs)
        if ok and type(out) == "table" then
            return {
                move_x = tonumber(out.move_x or out.moveX) or 0.0,
                move_y = tonumber(out.move_y or out.moveY) or 0.0,
                strafe_sign = tonumber(out.strafe_sign or out.strafeSign) or 0,
                desired_yaw_deg = tonumber(out.desired_yaw_deg or out.desiredYawDeg) or 0.0,
                aim_error_yaw_deg = tonumber(out.aim_error_yaw_deg or out.aimErrorYawDeg) or 0.0,
                aim_error_pitch_deg = tonumber(out.aim_error_pitch_deg or out.aimErrorPitchDeg) or 0.0,
                attack_window = out.attack_window == true or out.attackWindow == true,
                attacks_enabled = out.attacks_enabled == true or out.attacksEnabled == true,
                interval_ticks = tonumber(out.interval_ticks or out.intervalTicks) or 60,
                reaction_ticks = tonumber(out.reaction_ticks or out.reactionTicks) or 0,
                kind = tostring(out.kind or settings.npc.policy or "left_right"),
                decision_id = tonumber(out.decision_id or out.decisionId) or tickCount,
            }
        end
    end
    return local_policy_step(arena, slot, rec, actorState, playerState)
end

local function choose_arena_player_for_npc(arena)
    local ids = sortedKeys(arena.viewers or {})
    for _, id in ipairs(ids) do
        local rec = players[id]
        if rec and rec.alive then return rec end
    end
    return players[ids[1] or 0]
end

local function reset_npc_action(slot)
    if slot.action then
        slot.action.phase = "idle"
        slot.action.fireHeld = false
        slot.action.scopeHeld = false
        slot.action.grappleHeld = false
    end
end

local function emit_npc_action(arena, slot, actorId, output)
    local actionName = output.action or "idle"
    local shouldEmit = actionName ~= "idle" and
        (actionName ~= slot.action.lastEmit or tickCount % 15 == 0)
    slot.action.lastEmit = actionName
    if shouldEmit then
        emit("aim.npc.action", {
            actor = actorId, actor_kind = "npc", arena = arena.id, mode = arena.mode,
            policy = settings.npc.policy, accepted_action = actionName,
            action_id = output.action_id or 0,
            tool = output.tool_id or slot.tool,
            fire_held = output.fire_held == true,
            scope_held = output.scope_held == true,
            grapple_held = output.grapple_held == true,
            accepted = output.accepted ~= false,
            tick = tickCount, decision_id = output.decision_id or 0,
        })
    end
end

local function tick_npc_action(arena, slot, actorId, attackWindow)
    local tuning = settings.npc
    local tool = slot.tool or npc_tool_for_mode(arena.mode, tuning)
    local a = slot.action
    local attacksOn = tuning.attacks_enabled == true
    if not attacksOn then
        local wasActive = a.phase ~= "idle" or a.prevFire == true or a.prevScope == true or
            a.prevGrapple == true
        if wasActive then
            if tool ~= "none" and tool ~= "rifle" then
                local setAction = api("tool", "set_action")
                if setAction then pcall(setAction, actorId, {
                    fire_held = false, fire_pressed = false, fire_released = a.prevFire == true,
                    scope_held = false, scope_pressed = false, scope_released = a.prevScope == true,
                    grapple_held = false, grapple_pressed = false, grapple_released = a.prevGrapple == true,
                    duration_ticks = 0,
                    action_id = "aim_npc_disable_" .. tostring(actorId) .. "_" .. tostring(tickCount),
                }) end
            end
            emit("aim.npc.action", {
                actor = actorId, actor_kind = "npc", arena = arena.id, mode = arena.mode,
                policy = settings.npc.policy, accepted_action = "release",
                action_id = tickCount, tool = tool, accepted = true,
                reason = "attacks_disabled", tick = tickCount, decision_id = tickCount,
            })
            a.phase = "idle"
            a.fireHeld = false
            a.scopeHeld = false
            a.grappleHeld = false
            a.prevFire = false
            a.prevScope = false
            a.prevGrapple = false
            a.lastEmit = "release"
        end
    elseif a.phase == "idle" and attackWindow == true and tool ~= "none" then
        if tool == "beam" then
            a.phase = "firing"; a.phaseStart = tickCount; a.holdUntil = tickCount + 6
            a.fireHeld = true; a.scopeHeld = false
        elseif tool == "rifle" then
            a.phase = "firing"; a.phaseStart = tickCount; a.holdUntil = tickCount + 1
            a.fireHeld = true; a.scopeHeld = false
        elseif tool == "scoped" then
            a.phase = "charging"; a.phaseStart = tickCount; a.holdUntil = tickCount + 60
            a.fireHeld = false; a.scopeHeld = true; a.shotFired = false
        elseif tool == "bow" then
            a.phase = "charging"; a.phaseStart = tickCount; a.holdUntil = tickCount + 60
            a.fireHeld = true; a.scopeHeld = false
        elseif tool == "grapple" then
            a.phase = "grapple"; a.phaseStart = tickCount; a.holdUntil = tickCount + 30
            a.grappleHeld = true
        end
    elseif a.phase == "firing" and tickCount >= a.holdUntil then
        a.fireHeld = false
        a.phase = "idle"
    elseif a.phase == "charging" then
        if tickCount >= a.holdUntil then
            if tool == "scoped" then
                a.fireHeld = true
                a.shotFired = true
                a.phase = "shot"
                a.holdUntil = tickCount + 1
            else
                a.fireHeld = false
                a.phase = "idle"
            end
        end
    elseif a.phase == "shot" and tickCount >= a.holdUntil then
        a.fireHeld = false
        a.scopeHeld = false
        a.phase = "idle"
    elseif a.phase == "grapple" and tickCount >= a.holdUntil then
        a.grappleHeld = false
        a.phase = "idle"
    end
    local heldFire = a.fireHeld == true
    local heldScope = a.scopeHeld == true
    local heldGrapple = a.grappleHeld == true
    local prevFire = a.prevFire == true
    local prevScope = a.prevScope == true
    local prevGrapple = a.prevGrapple == true
    local firePressed = heldFire and not prevFire
    local fireReleased = (not heldFire) and prevFire
    local scopePressed = heldScope and not prevScope
    local scopeReleased = (not heldScope) and prevScope
    local grapplePressed = heldGrapple and not prevGrapple
    local grappleReleased = (not heldGrapple) and prevGrapple
    local active = heldFire or heldScope or heldGrapple or fireReleased or scopeReleased or
        grappleReleased or a.phase ~= "idle"
    if active and tool == "rifle" then
        -- Scripted NPC rifle uses the shared camera-accurate raycast + attributed
        -- damage owner (no separate damage formula, no native NPC AI fire).
        local actionName = "fire_held"
        if firePressed then actionName = "fire_pressed"
        elseif fireReleased then actionName = "fire_released" end
        local accepted = true
        local hitPlayer = 0
        if firePressed then
            local ray = call("combat", "raycast", actorId, 100.0)
            local target = nil
            if type(ray) == "table" and type(ray.actors) == "table" then
                for _, hit in ipairs(ray.actors) do
                    if hit.is_npc == false and players[tonumber(hit.actor_id) or 0] then
                        target = hit
                        break
                    end
                end
            end
            if target then
                hitPlayer = tonumber(target.actor_id) or 0
                local res = call("combat", "apply_damage", {
                    attacker_id = actorId, attacker_kind = "npc",
                    victim_id = hitPlayer, victim_kind = "player",
                    amount = 10, body_part = target.body_part or "torso",
                    hit_point = target.point or { x = 0.0, y = 0.0, z = 0.0 },
                    damage_id = "aim_npc_rifle_" .. tostring(actorId) .. "_" .. tostring(tickCount),
                    tool = "ffatest_rifle",
                    action_id = "aim_npc_action_" .. tostring(actorId) .. "_" .. tostring(tickCount),
                    dedupe = true,
                })
                if type(res) ~= "table" or res.applied ~= true then
                    accepted = type(res) == "table"
                end
            end
        end
        emit_npc_action(arena, slot, actorId, {
            tool_id = "rifle", action = actionName, fire_held = heldFire,
            accepted = accepted, action_id = tickCount, decision_id = tickCount,
            hit_player = hitPlayer,
        })
    elseif active and tool ~= "none" then
        local rawAction = {
            tool_id = tool,
            fire_held = heldFire,
            fire_pressed = firePressed,
            fire_released = fireReleased,
            scope_held = heldScope,
            scope_pressed = scopePressed,
            scope_released = scopeReleased,
            grapple_held = heldGrapple,
            grapple_pressed = grapplePressed,
            grapple_released = grappleReleased,
            cancel = false,
        }
        local output = nil
        local actionFn = api("npc", "action")
        if actionFn then
            local ok, normalized = pcall(actionFn, actorId, rawAction)
            if ok and type(normalized) == "table" then output = normalized end
        end
        local accepted = true
        local rejectReason = ""
        local setAction = api("tool", "set_action")
        if setAction then
            local callerActionId = (output and output.action_id ~= nil)
                and tostring(output.action_id)
                or ("aim_npc_" .. tostring(actorId) .. "_" .. tostring(tickCount))
            local ok, res, err = pcall(setAction, actorId, {
                fire_held = heldFire,
                fire_pressed = firePressed,
                fire_released = fireReleased,
                scope_held = heldScope,
                scope_pressed = scopePressed,
                scope_released = scopeReleased,
                grapple_held = heldGrapple,
                grapple_pressed = grapplePressed,
                grapple_released = grappleReleased,
                duration_ticks = 0,
                action_id = callerActionId,
            })
            if not ok or res == false then
                accepted = false
                rejectReason = tostring(err or res or "tool_action_rejected")
            end
        else
            accepted = false
            rejectReason = "tool_binding_unavailable"
        end
        local actionName = "idle"
        if firePressed then actionName = "fire_pressed"
        elseif fireReleased then actionName = "fire_released"
        elseif heldFire then actionName = "fire_held"
        elseif scopePressed then actionName = "scope_pressed"
        elseif scopeReleased then actionName = "scope_released"
        elseif heldScope then actionName = "scope_held"
        elseif grapplePressed then actionName = "grapple_pressed"
        elseif grappleReleased then actionName = "grapple_released"
        elseif heldGrapple then actionName = "grapple_held" end
        local out = output or {}
        out.tool_id = out.tool_id or out.toolId or tool
        out.action = out.action or actionName
        out.fire_held = heldFire
        out.scope_held = heldScope
        out.grapple_held = heldGrapple
        out.accepted = accepted and out.accepted ~= false
        out.action_id = out.action_id or out.actionId or tickCount
        out.decision_id = tickCount
        if not out.accepted then
            emit("aim.npc.action_rejected", {
                actor = actorId, arena = arena.id, tool = tool, action = actionName,
                reason = rejectReason ~= "" and rejectReason or tostring(out.reason or "rejected"),
                tick = tickCount,
            })
        end
        emit_npc_action(arena, slot, actorId, out)
    end
    a.prevFire = heldFire
    a.prevScope = heldScope
    a.prevGrapple = heldGrapple
end

local function push_player_motion_state(rec)
    local st = call("actor", "get_state", rec.id)
    if not st then return end
    local vx = tonumber(st.vx)
    local vy = tonumber(st.vy)
    local vz = tonumber(st.vz)
    if vx == nil and rec.px ~= nil then vx = (st.x - rec.px) * TICK_RATE end
    if vy == nil and rec.py ~= nil then vy = (st.y - rec.py) * TICK_RATE end
    if vz == nil and rec.pz ~= nil then vz = (st.z - rec.pz) * TICK_RATE end
    rec.vx = vx or 0.0
    rec.vy = vy or 0.0
    rec.vz = vz or 0.0
    rec.px, rec.py, rec.pz = st.x, st.y, st.z
    rec.actor_state = st
    rec.alive = st.alive ~= false and (st.health == nil or st.health > 0)
end

local function tick_arena_npcs(arena)
    if arena.mode == 2 then return end
    arena.npcAliveCount = 0
    local rec = choose_arena_player_for_npc(arena)
    local pstate = nil
    if rec then
        local st = rec.actor_state or call("actor", "get_state", rec.id)
        if st then
            pstate = {
                x = st.x, y = st.y, z = st.z,
                vx = rec.vx or tonumber(st.vx) or 0.0,
                vy = rec.vy or tonumber(st.vy) or 0.0,
                vz = rec.vz or tonumber(st.vz) or 0.0,
            }
        end
    end
    for _, slot in ipairs(arena.npcs) do
        local actorId = slot.actor
        local state = actorId and call("actor", "get_state", actorId) or nil
        local dead = false
        if not actorId or not state then
            dead = true
        elseif state.alive == false then
            dead = true
        elseif state.health ~= nil and state.health <= 0 then
            dead = true
        end
        if dead then
            local previous = slot.actor or 0
            local deathTick = slot.deathTick or tickCount
            if previous > 0 then
                local cleanup = api("tool", "cleanup")
                if cleanup then pcall(cleanup, previous, "eliminated") end
                call("npc", "clear_actor", previous)
                call("npc", "clear_move_input", previous)
                call("actor", "remove", previous)
                arena.actors[previous] = nil
            end
            slot.actor = nil
            slot.spawnPending = true
            slot.generation = slot.generation + 1
            spawn_npc_slot(arena, slot, true, previous, deathTick)
            state = slot.actor and call("actor", "get_state", slot.actor) or nil
            if state and state.alive ~= false and (state.health == nil or state.health > 0) then
                dead = false
            end
        end
        if slot.actor and state and not dead then
            arena.actors[slot.actor] = slot.actor
            arena.npcAliveCount = arena.npcAliveCount + 1
            local playerState = pstate or { x = 0.0, y = -12.0, z = 1.0, vx = 0.0, vy = 0.0, vz = 0.0 }
            local policy = call_policy_step(arena, slot, rec, slot.actor, state, playerState)
            local yaw = (policy.desired_yaw_deg or 0.0) + (policy.aim_error_yaw_deg or 0.0)
            while yaw > 180.0 do yaw = yaw - 360.0 end
            while yaw < -180.0 do yaw = yaw + 360.0 end
            -- Aim at the player torso center (root z + 0.6) from NPC eye
            -- (root z + 1.82) plus bounded aim error, matching B's camera pose.
            local npcEyeZ = (state.z or 0.0) + 1.82
            local targetZ = (playerState.z or 0.0) + 0.6
            local ddx = (playerState.x or 0.0) - (state.x or 0.0)
            local ddy = (playerState.y or 0.0) - (state.y or 0.0)
            local planar = math.sqrt(ddx * ddx + ddy * ddy)
            local aimPitch = math.deg(math.atan2(targetZ - npcEyeZ, math.max(planar, 0.001)))
            local pitch = clamp(aimPitch + (policy.aim_error_pitch_deg or 0.0), -89.0, 89.0)
            local moveInput = {
                x = policy.move_x or 0.0,
                y = policy.move_y or 0.0,
                jump = false,
                crouch = false,
                look_yaw_deg = yaw,
                look_pitch_deg = pitch,
                duration_seconds = 0.35,
            }
            local inputKey = string.format("%.2f,%.2f,%.1f,%.1f",
                moveInput.x, moveInput.y, moveInput.look_yaw_deg, moveInput.look_pitch_deg)
            if slot.lastMoveKey ~= inputKey or tickCount >= (slot.lastMoveTick or -1000) + 15 then
                slot.lastMoveKey = inputKey
                slot.lastMoveTick = tickCount
                call("npc", "set_move_input", slot.actor, moveInput)
            end
            local changed = (not slot.lastPolicy) or slot.lastPolicy.strafe_sign ~= policy.strafe_sign or
                slot.lastPolicy.kind ~= policy.kind or slot.lastPolicy.move_x ~= policy.move_x or
                slot.lastPolicy.move_y ~= policy.move_y
            if changed or tickCount >= slot.lastPolicyEmitTick + 30 then
                slot.lastPolicyEmitTick = tickCount
                slot.lastPolicy = policy
                emit("aim.npc.policy", {
                    actor = slot.actor, arena = arena.id, mode = arena.mode,
                    policy = policy.kind, strafe_sign = policy.strafe_sign or 0,
                    move_x = policy.move_x or 0.0, move_y = policy.move_y or 0.0,
                    reaction_ticks = policy.reaction_ticks or 0,
                    observed_player = rec and rec.id or 0,
                    position = { x = state.x, y = state.y, z = state.z },
                    tick = tickCount,
                })
            end
            if (tickCount % 30) == 0 then
                emit("aim.target.sample", {
                    target = slot.actor, kind = "npc", actor_kind = "npc",
                    arena = arena.id, mode = arena.mode,
                    center = { x = state.x, y = state.y, z = state.z },
                    policy = policy.kind, strafe_sign = policy.strafe_sign or 0,
                    move_x = policy.move_x or 0.0, move_y = policy.move_y or 0.0,
                    tick = tickCount,
                })
            end
            tick_npc_action(arena, slot, slot.actor, policy.attack_window)
        end
    end
end

-- ── Player tick: rifle shots, tracking, metrics report, death respawn ───
local function player_stats_table(rec)
    local accuracy = rec.shots > 0 and (rec.hits / rec.shots) or 0.0
    local tracking = rec.eligible_ticks > 0 and (rec.on_target_ticks / rec.eligible_ticks) or 0.0
    local acqMs = rec.acquisition_count > 0 and ((rec.acquisition_sum_ticks / TICK_RATE) * 1000.0) or -1.0
    local reacqMs = rec.reacquisition_count > 0 and ((rec.reacquisition_sum_ticks / TICK_RATE) * 1000.0) or -1.0
    return {
        shots = rec.shots, hits = rec.hits,
        damage_dealt = rec.damage_dealt,
        accuracy = accuracy, tracking_pct = tracking,
        acquisition_ms = acqMs, reacquisition_ms = reacqMs,
    }
end

local function report_metrics_stats(rec)
    local f = api("metrics", "report")
    if f then pcall(f, rec.id, player_stats_table(rec)) end
end

local function emit_score_changed(rec, cause, bodyPart, victim)
    emit("aim.score.changed", {
        player = rec.id, cause = cause, score = rec.score,
        hits = rec.hits, shots = rec.shots, misses = rec.misses,
        accuracy = rec.shots > 0 and (rec.hits / rec.shots) or 0.0,
        damage = rec.damage_dealt, headshots = rec.headshots,
        eliminations = rec.eliminations, body_part = bodyPart or "",
        victim = victim or 0, arena = rec.arena or "", mode = rec.mode,
        revision = lastPublishedRevision, tick = tickCount,
    })
    pendingScorePublishTick = tickCount + 30
    mark_dirty()
end

local function register_hit(rec, damage, bodyPart, victim, cause)
    rec.hits = rec.hits + 1
    rec.score = rec.score + 1
    local dmg = tonumber(damage) or 1
    if not finite(dmg) or dmg < 0 then dmg = 0 end
    rec.damage_dealt = rec.damage_dealt + dmg
    if bodyPart == "head" then rec.headshots = rec.headshots + 1 end
    rec.last_hit_tick = tickCount
    rec.native_hit_tick = tickCount
    if rec.acquisition_count == 0 or rec.last_hit_target ~= victim then
        rec.acquisition_sum_ticks = rec.acquisition_sum_ticks + math.max(0, tickCount - (rec.session_start_tick or tickCount))
        rec.acquisition_count = rec.acquisition_count + 1
        rec.last_hit_target = victim
    end
    emit_score_changed(rec, cause or "hit", bodyPart, victim)
end

local function find_arena_by_actor(actorId)
    for _, arena in pairs(arenas) do
        if arena.actors and arena.actors[actorId] then return arena end
    end
    return nil
end

-- combat.on_hit records carry numeric entity types (1=player, 2=npc) and
-- numeric body parts (0=head, 1..5=torso/limbs).
local function decodeEntityKind(value, fallback)
    if value == 1 or value == "1" or value == "player" then return "player" end
    if value == 2 or value == "2" or value == "npc" then return "npc" end
    return fallback
end

local function decodeBodyPart(value)
    if type(value) == "string" and value ~= "" then return value end
    if value == 0 or value == "0" then return "head" end
    if value == nil then return "body" end
    return "body"
end

local function on_hit_record(record)
    if type(record) ~= "table" then return end
    local attacker = tonumber(record.attacker or record.attacker_id or 0)
    local attackerKind = decodeEntityKind(record.attacker_type or record.attacker_kind, "player")
    local victim = tonumber(record.victim or record.victim_id or 0)
    local victimKind = decodeEntityKind(record.victim_type or record.victim_kind, "npc")
    if attackerKind ~= "player" or victimKind ~= "npc" then return end
    local rec = players[attacker]
    if not rec or not rec.alive then return end
    local cause = record.tool or record.tool_id or record.weapon or "hit"
    local bodyPart = decodeBodyPart(record.body_part ~= nil and record.body_part or record.region)
    local victimArena = find_arena_by_actor(victim)
    if not victimArena and victimKind == "part" then victimArena = arenas[partArena[victim] or ""] end
    if not victimArena and victimKind == "npc" then victimArena = arenas[rec.arena or ""] end
    local recArena = arenas[rec.arena or ""]
    if victimArena and recArena and victimArena.id ~= recArena.id then
        -- Cross-arena hits are rejected by isolation; never change another score.
        emit("aim.score.rejected", {
            player = attacker, reason = "cross_arena", victim = victim,
            attacker_arena = recArena.id, victim_arena = victimArena.id, tick = tickCount,
        })
        return
    end
    if not recArena then return end
    if rec.last_hit_tick == tickCount and rec.last_hit_victim == victim then
        -- Same victim/tick duplicate hit guard (one score update per accepted hit).
        return
    end
    rec.last_hit_victim = victim
    register_hit(rec, record.damage, bodyPart, victim, cause)
    if record.killed or record.lethal then
        rec.eliminations = rec.eliminations + 1
        -- Mark NPC death tick for immediate opposite-side respawn next tick.
        if victimArena then
            for _, slot in ipairs(victimArena.npcs or {}) do
                if slot.actor == victim then slot.deathTick = tickCount break end
            end
        end
    end
end

local function tick_player_rifle(rec, arena)
    if not rec.alive then return end
    if rec.tool ~= "rifle" then
        rec.last_magazine = nil
        return
    end
    local ws = call("player", "weapon_state", rec.id)
    if not ws or not ws.equipped or ws.equipped == "" then
        rec.last_magazine = nil
        return
    end
    local runtime = ws.runtimes and ws.runtimes[ws.equipped] or nil
    local magazine = runtime and runtime.magazine or nil
    if magazine == nil then return end
    local fired = false
    if rec.last_magazine ~= nil and magazine < rec.last_magazine then fired = true end
    rec.last_magazine = magazine
    if not fired then return end
    rec.shots = rec.shots + 1
    local hitPart = nil
    local hitNpc = false
    -- Prefer the camera-accurate shared query (same accepted camera pose as
    -- tools) so wall spheres align with the visible crosshair. Fall back to the
    -- legacy eye-height world.raycast when the binding is unavailable.
    local cameraRay = call("combat", "raycast", rec.id, 100.0)
    if type(cameraRay) == "table" then
        if type(cameraRay.parts) == "table" and #cameraRay.parts > 0 then
            local pid = tonumber(cameraRay.parts[1].part_id) or 0
            if pid > 0 and partArena[pid] == arena.id then hitPart = pid end
        elseif type(cameraRay.actors) == "table" and #cameraRay.actors > 0 then
            local first = cameraRay.actors[1]
            local aid = tonumber(first.actor_id) or 0
            if aid > 0 and first.is_npc == true then
                local ownerArena = find_arena_by_actor(aid)
                if ownerArena and ownerArena.id == arena.id then hitNpc = true end
            end
        end
    else
        local hit = call("world", "raycast", rec.id, 100.0)
        if hit and hit.kind == "part" and hit.id then
            local ownerArena = arenas[partArena[hit.id] or ""]
            if ownerArena and ownerArena.id == arena.id then
                hitPart = hit.id
            end
        elseif hit and hit.kind == "npc" and hit.id then
            local ownerArena = find_arena_by_actor(hit.id)
            if ownerArena and ownerArena.id == arena.id then hitNpc = true end
        end
    end
    if rec.native_hit_tick == tickCount then return end
    if hitPart then
        -- Wall sphere target parts are not damageable actors; the script scores
        -- the accepted rifle ray against the owner's arena target only.
        rec.last_hit_victim = hitPart
        register_hit(rec, 1, "body", hitPart, "ffatest_rifle")
    elseif hitNpc then
        -- Native weapon damage on an NPC routes through the shared damage owner
        -- and combat.on_hit; do not double-score or mark a miss here.
    else
        rec.misses = rec.misses + 1
        emit("aim.shot", {
            player = rec.id, hit = 0, cause = "ffatest_rifle",
            shots = rec.shots, hits = rec.hits, misses = rec.misses,
            arena = arena.id, mode = arena.mode, tick = tickCount,
        })
    end
end

local function tick_player_tracking(rec, arena)
    if not rec.alive then return end
    rec.eligible_ticks = rec.eligible_ticks + 1
    if (tickCount % 2) ~= 0 then return end
    local hit = call("world", "raycast", rec.id, 100.0)
    local onTarget = false
    local aimedId = 0
    if hit and hit.kind == "part" and hit.id then
        local ownerArena = arenas[partArena[hit.id] or ""]
        if ownerArena and ownerArena.id == arena.id then onTarget = true aimedId = hit.id end
    elseif hit and (hit.kind == "actor" or hit.kind == "npc") and hit.id then
        local ownerArena = find_arena_by_actor(hit.id)
        if ownerArena and ownerArena.id == arena.id then onTarget = true aimedId = hit.id end
    end
    if onTarget then
        rec.on_target_ticks = rec.on_target_ticks + 1
        if rec.last_aim_target ~= nil and rec.last_aim_target ~= aimedId then
            local switchFn = api("metrics", "note_target_switch")
            if switchFn then pcall(switchFn, rec.id) end
            emit("aim.target.switch", {
                player = rec.id, arena = arena.id,
                from_target = rec.last_aim_target, to_target = aimedId, tick = tickCount,
            })
        end
        rec.last_aim_target = aimedId
    end
end

local function tick_player_death_and_tools(rec, arena)
    local state = call("actor", "get_state", rec.id)
    if state then
        rec.alive = state.alive ~= false and (state.health == nil or state.health > 0)
    end
    if not rec.alive and arena.mode == 1 then
        local pose = spawn_point_for_player(arena, rec.id)
        rec.spawn_pose = pose
        local ok = set_player_spawn_pose(rec.id, pose, "respawn")
        emit("aim.respawned", {
            actor = rec.id, actor_kind = "player", arena = arena.id, mode = arena.mode,
            assigned_side = "player_side_a",
            position = { x = pose.x, y = pose.y, z = pose.z },
            death_tick = rec.death_tick, spawn_tick = tickCount,
            respawn_applied = ok and true or false, tick = tickCount,
        })
        rec.alive = true
        rec.death_tick = tickCount
        rec.pending_reacq = {}
        mark_dirty()
    elseif rec.alive then
        rec.death_tick = rec.death_tick
    end
    if not rec.alive then rec.death_tick = tickCount end
end

-- ── Arena initialization and visibility ─────────────────────────────────
local function initialize_arena(arena)
    if arena.initialized then return end
    arena.initialized = true
    arena.targets = {}
    arena.parts = {}
    arena.actors = {}
    arena.npcs = arena.npcs or {}
    if arena.mode == 2 then
        spawn_wall_targets(arena)
    else
        spawn_npcs(arena)
    end
    for id in pairs(arena.viewers) do
        local rec = players[id]
        if rec then place_player_in_arena(arena, rec) end
    end
    update_visibility(arena)
    mark_dirty()
end

local function refresh_player_session()
    -- Update connected players and roles from server-authoritative session list.
    local list, fromSession = player_list_from_session()
    local seen = {}
    for _, entry in ipairs(list) do
        local id = type(entry) == "table" and tonumber(entry.id or entry.player_id or entry.player) or tonumber(entry)
        if id and id > 0 then
            seen[id] = true
            local role = type(entry) == "table" and tostring(entry.role or "player") or "player"
            if role ~= "host" and role ~= "player" then role = "player" end
            local rec = players[id]
            if not rec then
                rec = new_player(id, role, type(entry) == "table" and entry.name or nil)
                players[id] = rec
                if not rec.mode_pref then
                    rec.mode_pref = settings.forced_mode > 0 and settings.forced_mode or settings.default_mode
                    rec.mode = rec.mode_pref
                end
                emit("aim.player.joined", {
                    player = id, role = role, mode = rec.mode, mode_name = modeName(rec.mode),
                    revision = lastPublishedRevision, tick = tickCount,
                })
                mark_dirty()
            else
                if rec.role ~= role then
                    rec.role = role
                    mark_dirty()
                end
                rec.connected = true
            end
        end
    end
    if not fromSession then
        -- fallback already listed world players
    end
    for id, rec in pairs(players) do
        if not seen[id] then
            cleanup_player(id, "disconnect")
            players[id] = nil
            mark_dirty()
        end
    end
    local hostCount = 0
    for _, rec in pairs(players) do if rec.role == "host" then hostCount = hostCount + 1 end end
    if hasHost and hostCount == 0 then
        settingsFrozen = true
        emit("aim.session.host_departed", { tick = tickCount, host_departed = true })
        mark_dirty()
    end
    hasHost = hostCount > 0
end

local function reset_arenas_for_match(reason)
    for _, key in ipairs(sortedKeys(arenas)) do
        local arena = arenas[key]
        local hadEntities = arena.initialized or next(arena.parts or {}) ~= nil or
            next(arena.targets or {}) ~= nil or (arena.npcs and #arena.npcs > 0)
        if hadEntities then clear_arena_entities(arena, reason or "round_reset") end
        arena.initialized = false
        arena.visKey = nil
    end
    for _, rec in pairs(players) do
        rec.spawn_placed = false
        rec.tool = nil
        rec.tool_ready = false
        rec.tool_retry_tick = 0
        rec.last_hit_target = nil
        rec.last_aim_target = nil
    end
    mark_dirty()
end

local function apply_round_phase(phaseName)
    local name = tostring(phaseName or "")
    if name == "" or name == lastRoundPhase then return end
    lastRoundPhase = name
    emit("aim.match.phase", { phase = name, tick = tickCount })
    if name == "active" then
        -- Native countdown/start relocates participants to the mode fallback
        -- spawn; rebuild arenas and re-apply assigned spawns once active.
        matchReady = true
        reset_arenas_for_match("match_active")
    elseif name == "intermission" or name == "countdown" or name == "results" then
        matchReady = false
    end
end

local function refresh_arenas_and_players()
    refresh_player_session()
    -- Recompute arena membership.
    for _, rec in pairs(players) do refresh_player_arena(rec) end
    for _, arena in pairs(arenas) do arena.viewers = {} end
    for _, rec in pairs(players) do
        local arena = rec.arena and arenas[rec.arena] or nil
        if arena then arena.viewers[rec.id] = true end
    end
    local empty = {}
    for _, key in ipairs(sortedKeys(arenas)) do
        local arena = arenas[key]
        if not next(arena.viewers) then empty[#empty + 1] = arena end
    end
    for _, arena in ipairs(empty) do cleanup_arena(arena, "arena_empty") end
    for _, key in ipairs(sortedKeys(arenas)) do
        local arena = arenas[key]
        if matchReady then
            if not arena.initialized then initialize_arena(arena) end
            update_visibility(arena)
            for _, pid in ipairs(sortedKeys(arena.viewers)) do
                local rec = players[pid]
                if rec and rec.arena == key then place_player_in_arena(arena, rec) end
            end
        else
            update_visibility(arena)
        end
    end
end

-- ── Request handling (host authority and personal settings) ─────────────
local function normalize_action(action)
    if type(action) ~= "string" then return "" end
    local a = string.lower(action)
    if startsWith(a, "aim.") then a = string.sub(a, 5) end
    return a
end

local function is_host_player(playerId)
    local role = call("session", "role", playerId)
    if role ~= nil then return role == "host" end
    local rec = players[playerId]
    return rec ~= nil and rec.role == "host"
end

local function parse_tool_list(value)
    local list = {}
    local seen = {}
    if type(value) == "string" then
        for token in string.gmatch(value, "[^,%s]+") do
            local id = string.lower(token)
            if not TOOL_IDS[id] then return nil end
            if not seen[id] then seen[id] = true list[#list + 1] = id end
        end
    elseif type(value) == "table" then
        for _, token in ipairs(value) do
            if type(token) ~= "string" then return nil end
            local id = string.lower(token)
            if not TOOL_IDS[id] then return nil end
            if not seen[id] then seen[id] = true list[#list + 1] = id end
        end
    else
        return nil
    end
    if #list == 0 then return nil end
    return list
end

local function current_revision()
    local f = api("session", "state")
    if f then
        local ok, snap = pcall(f)
        if ok and type(snap) == "table" and type(snap.revision) == "number" then return snap.revision end
    end
    return lastPublishedRevision
end

local function apply_shared_settings(playerId, payload, requestId)
    ensure_config_loaded()
    if settingsFrozen or not hasHost then return false, "host_departed", nil end
    if not is_host_player(playerId) then
        return false, "not_host", nil
    end
    if type(payload) ~= "table" then return false, "invalid_payload", nil end
    local previous = copy(settings)
    local candidate = copy(settings)
    local changed = {}
    if payload.isolation ~= nil then
        if payload.isolation ~= "shared" and payload.isolation ~= "private" and payload.isolation ~= "mixed" then
            return false, "invalid_isolation", nil
        end
        candidate.isolation = payload.isolation
        changed[#changed + 1] = "isolation"
    end
    if payload.friendly_fire ~= nil then
        if type(payload.friendly_fire) ~= "boolean" then return false, "invalid_friendly_fire", nil end
        candidate.friendly_fire = payload.friendly_fire
        changed[#changed + 1] = "friendly_fire"
    end
    if payload.npc_attack_rate ~= nil then
        local v = tonumber(payload.npc_attack_rate)
        if not finite(v) or v < 0 or v > 2 then return false, "invalid_npc_attack_rate", nil end
        candidate.npc_attack_rate = v
        candidate.npc = copy(candidate.npc)
        candidate.npc.attack_rate_hz = v
        changed[#changed + 1] = "npc_attack_rate"
    end
    if payload.npc_difficulty ~= nil then
        local v = tonumber(payload.npc_difficulty)
        if not finite(v) or v < 0 or v > 10 then return false, "invalid_npc_difficulty", nil end
        candidate.npc_difficulty = v
        candidate.npc = copy(candidate.npc)
        -- Higher difficulty tightens aim error; 3 -> 2.8 deg, 10 -> 0 deg.
        candidate.npc.aim_error_deg = clamp((10.0 - v) * 0.4, 0.0, 45.0)
        changed[#changed + 1] = "npc_difficulty"
    end
    if payload.allowed_tools ~= nil then
        local clean = parse_tool_list(payload.allowed_tools)
        if not clean then return false, "invalid_allowed_tools", nil end
        candidate.allowed_tools = clean
        changed[#changed + 1] = "allowed_tools"
    end
    if payload.default_mode ~= nil then
        local m = tonumber(payload.default_mode)
        if not finite(m) or m < 1 or m > 4 or math.floor(m) ~= m then return false, "invalid_default_mode", nil end
        candidate.default_mode = math.floor(m)
        changed[#changed + 1] = "default_mode"
    end
    if payload.npc ~= nil then
        if type(payload.npc) ~= "table" then return false, "invalid_npc", nil end
        local merged = copy(candidate.npc)
        for k, v in pairs(payload.npc) do merged[k] = v end
        -- Fill defaults where a partial update omitted required fields.
        merged.attacks_enabled = merged.attacks_enabled == true
        merged.aim_error_deg = tonumber(merged.aim_error_deg) or 0.0
        merged.attack_rate_hz = tonumber(merged.attack_rate_hz) or 0.0
        merged.health = tonumber(merged.health) or 100
        merged.count = tonumber(merged.count) or 1
        merged.interval_ticks = tonumber(merged.interval_ticks) or 60
        merged.reaction_ticks = tonumber(merged.reaction_ticks) or 0
        merged.speed_scale = tonumber(merged.speed_scale) or 1.0
        merged.policy = tostring(merged.policy or "left_right")
        merged.movement_profile = tostring(merged.movement_profile or merged.policy or "left_right")
        local ok, err = validate_npc_config(merged)
        if not ok then return false, "invalid_npc:" .. tostring(err), nil end
        candidate.npc = merged
        changed[#changed + 1] = "npc"
    end
    if payload.target ~= nil then
        if type(payload.target) ~= "table" then return false, "invalid_target", nil end
        local merged = copy(candidate.target)
        for k, v in pairs(payload.target) do
            if k == "bounds" or k == "axes" then
                merged[k] = copy(merged[k] or {})
                for kk, vv in pairs(v) do merged[k][kk] = vv end
            else
                merged[k] = v
            end
        end
        for _, key in ipairs({ "distance_m", "count", "radius_m", "speed_mps", "seed", "sample_ticks" }) do
            if merged[key] ~= nil then merged[key] = tonumber(merged[key]) end
        end
        merged.seed = merged.seed or 12345
        merged.sample_ticks = merged.sample_ticks or 30
        for _, key in ipairs({ "minX", "maxX", "minY", "maxY", "minZ", "maxZ" }) do
            if merged.bounds then merged.bounds[key] = tonumber(merged.bounds[key]) end
        end
        if merged.axes then
            merged.axes.x = merged.axes.x == true
            merged.axes.y = merged.axes.y == true
            merged.axes.z = merged.axes.z == true
        end
        local ok, err = validate_target_config(merged)
        if not ok then return false, "invalid_target:" .. tostring(err), nil end
        candidate.target = merged
        changed[#changed + 1] = "target"
    end
    if payload.metrics ~= nil then
        if type(payload.metrics) ~= "table" then return false, "invalid_metrics", nil end
        local merged = copy(candidate.metrics)
        for k, v in pairs(payload.metrics) do merged[k] = v end
        for _, key in ipairs({ "sample_ticks", "window_ticks", "gap_ticks", "punch_exclusion_ticks", "target_switch_exclusion_ticks" }) do
            if merged[key] ~= nil then
                local n = tonumber(merged[key])
                if not finite(n) or n < 1 or n > 7200 then return false, "invalid_metrics:" .. key, nil end
                merged[key] = math.floor(n)
            end
        end
        merged.include_raw_samples = merged.include_raw_samples == true
        candidate.metrics = merged
        changed[#changed + 1] = "metrics"
    end
    if payload.forced_mode ~= nil then
        return false, "use_mode_force_vote", nil
    end
    if payload.load_sample_ticks ~= nil then
        local n = tonumber(payload.load_sample_ticks)
        if not finite(n) or n < 30 or n > 7200 then return false, "invalid_load_sample_ticks", nil end
        candidate.load_sample_ticks = math.floor(n)
        changed[#changed + 1] = "load_sample_ticks"
    end
    if #changed == 0 then return false, "no_changes", nil end
    settings = candidate
    allowedSet = {}
    for _, id in ipairs(settings.allowed_tools) do allowedSet[id] = true end
    configure_tools(true)
    configure_metrics()
    -- Rebuild all arena entities so target/NPC changes apply immediately and
    -- old entities are cleaned without orphaning visibility scopes.
    for _, key in ipairs(sortedKeys(arenas)) do
        local arena = arenas[key]
        clear_arena_entities(arena, "settings_changed")
        arena.initialized = false
        for _, pid in ipairs(sortedKeys(arena.viewers)) do
            local rec = players[pid]
            if rec then rec.tool = nil rec.tool_ready = false rec.tool_retry_tick = 0 rec.spawn_placed = false end
        end
    end
    mark_dirty()
    emit("aim.settings.applied", {
        request = requestId or 0, player = playerId,
        changed = table.concat(changed, ","),
        isolation = settings.isolation, friendly_fire = settings.friendly_fire,
        npc_count = settings.npc.count, npc_attacks = settings.npc.attacks_enabled,
        target_count = settings.target.count, tick = tickCount,
    })
    publish_state(true)
    return true, nil, { changed = changed, revision = lastPublishedRevision }
end

local function apply_personal_settings(playerId, payload, requestId)
    local rec = players[playerId]
    if not rec then return false, "unknown_player", nil end
    if type(payload) ~= "table" then return false, "invalid_payload", nil end
    if payload.base_revision ~= nil then
        local rev = tonumber(payload.base_revision)
        if rev == nil or rev ~= current_revision() then
            return false, "stale_revision", { revision = lastPublishedRevision }
        end
    end
    local changed = false
    if payload.mode ~= nil then
        local m = tonumber(payload.mode)
        if not finite(m) or m < 1 or m > 4 or math.floor(m) ~= m then return false, "invalid_mode", nil end
        local newMode = math.floor(m)
        emit("aim.mode.requested", {
            player = playerId, mode = newMode, mode_name = modeName(newMode),
            request = requestId or 0, tick = tickCount,
        })
        if settings.forced_mode > 0 and settings.forced_mode ~= newMode then
            emit("aim.mode.request_rejected", {
                player = playerId, mode = newMode, reason = "mode_forced_by_host",
                forced_mode = settings.forced_mode, tick = tickCount,
            })
            return false, "mode_forced_by_host", nil
        end
        if rec.mode_pref ~= newMode then
            rec.mode_pref = newMode
            changed = true
        end
    end
    if payload.space ~= nil then
        if payload.space ~= "group" and payload.space ~= "private" then return false, "invalid_space", nil end
        if rec.space ~= payload.space then rec.space = payload.space changed = true end
    end
    if payload.tool ~= nil then
        local tool = tostring(payload.tool)
        if tool ~= "" and not TOOL_IDS[tool] then return false, "invalid_tool", nil end
        if rec.tool_pref ~= tool then rec.tool_pref = tool changed = true end
    end
    if not changed then return true, nil, { revision = lastPublishedRevision } end
    if rec.mode_pref then rec.mode = settings.forced_mode > 0 and settings.forced_mode or rec.mode_pref end
    rec.tool = nil
    rec.tool_ready = false
    mark_dirty()
    emit("aim.settings.applied", {
        request = requestId or 0, player = playerId, scope = "personal",
        mode = rec.mode, space = rec.space, tool = rec.tool_pref or "",
        tick = tickCount,
    })
    publish_state(true)
    return true, nil, { revision = lastPublishedRevision, mode = rec.mode, space = rec.space }
end

local function metrics_share(playerId, windowId, targetIds, includeRaw)
    local f = api("metrics", "feedback_share")
    if not f then return false, "metrics_unavailable" end
    local clean = {}
    local seen = {}
    if type(targetIds) == "table" then
        for _, v in ipairs(targetIds) do
            local id = tonumber(v)
            if id and id > 0 and id ~= playerId and not seen[id] then
                seen[id] = true
                clean[#clean + 1] = id
            end
        end
    end
    -- Empty recipient list from the menu means explicit session share to all
    -- other connected participants (never implied for private windows).
    if #clean == 0 then
        for _, id in ipairs(sortedKeys(players)) do
            if id ~= playerId then
                seen[id] = true
                clean[#clean + 1] = id
            end
        end
    end
    if #clean == 0 then return false, "no_recipients" end
    local pok, a, b = pcall(f, playerId, windowId, clean, includeRaw == true)
    if not pok then return false, tostring(a or "metrics_error") end
    if a == true or a == nil then return true, nil end
    if a == false then return false, tostring(b or "share_rejected") end
    return a == true, tostring(b or a)
end

local function metrics_revoke(playerId, windowId)
    local f = api("metrics", "feedback_revoke")
    if not f then return false, "metrics_unavailable" end
    local ok, a, b = pcall(f, playerId, windowId)
    if ok then return a and true or false, b end
    local ok2, a2, b2 = pcall(f, windowId)
    if ok2 then return a2 and true or false, b2 end
    return false, tostring(a)
end

local function metrics_get(playerId, windowId)
    local f = api("metrics", "feedback_get")
    if not f then return false, "metrics_unavailable", nil end
    local ok, a, b = pcall(f, playerId, windowId)
    if ok then
        if type(a) == "table" then return true, nil, a end
        return a and true or false, tostring(b or "denied"), nil
    end
    local ok2, a2, b2 = pcall(f, windowId)
    if ok2 then
        if type(a2) == "table" then return true, nil, a2 end
        return a2 and true or false, tostring(b2 or "denied"), nil
    end
    return false, tostring(a), nil
end

local function parse_mode_value(value)
    local text = tostring(value or ""):lower()
    if text == "strafe" or text == "strafe_practice" or text == "duel" or text == "1" or text == "mode1" then return 1 end
    if text == "wall" or text == "wall_targets" or text == "targets" or text == "small_targets" or text == "2" or text == "mode2" then return 2 end
    if text == "widowmaker" or text == "scoped" or text == "scope" or text == "3" or text == "mode3" then return 3 end
    if text == "hanzo" or text == "hanzo_bow" or text == "bow" or text == "grapple" or text == "4" or text == "mode4" then return 4 end
    local n = tonumber(value)
    if finite(n) and n >= 1 and n <= 4 and math.floor(n) == n then return math.floor(n) end
    return nil
end

local function handle_request(req)
    if type(req) ~= "table" then return end
    ensure_config_loaded()
    local requestId = tonumber(req.request_id or req.request or req.id or 0) or 0
    local playerId = tonumber(req.player_id or req.player or req.sender or 0) or 0
    local rawAction = req.action or req.kind or ""
    local payload = type(req.payload) == "table" and req.payload or {}
    local action = normalize_action(rawAction)
    if action ~= "ping" and action ~= "state" and action ~= "state.get" then
        if not multiplayerActive then
            multiplayerActive = true
            refresh_player_session()
            emit("aim.mp.activated", {
                tick = tickCount, action = tostring(rawAction), player = playerId,
            })
            mark_dirty()
        elseif not players[playerId] then
            refresh_player_session()
        end
    end
    local function reply(accepted, reason, result)
        local respond = api("session", "respond")
        if respond then
            pcall(respond, requestId, accepted, reason or "", result or {}, playerId)
        end
        if not accepted then
            emit("aim.settings.rejected", {
                request = requestId, player = playerId, action = tostring(rawAction),
                reason = tostring(reason or "rejected"), revision = lastPublishedRevision,
                tick = tickCount,
            })
        end
    end
    if action == "ping" or action == "state.get" or action == "state" then
        reply(true, "", { revision = lastPublishedRevision, state = build_state_table() })
        return
    elseif action == "settings.update" then
        emit("aim.settings.requested", {
            request = requestId, player = playerId, action = "settings.update",
            field = tostring(payload.field or ""),
            revision = tonumber(payload.base_revision or 0) or 0, tick = tickCount,
        })
        if not is_host_player(playerId) then
            reply(false, hasHost and "not_host" or "host_departed", { field = payload.field })
            return
        end
        if not hasHost then reply(false, "host_departed", { field = payload.field }) return end
        local baseRev = payload.base_revision
        if baseRev ~= nil then
            local rev = tonumber(baseRev)
            if rev == nil or rev ~= current_revision() then
                reply(false, "stale_revision", {
                    field = payload.field, value = payload.value,
                    revision = lastPublishedRevision,
                })
                return
            end
        end
        local field = payload.field
        if type(field) ~= "string" then reply(false, "invalid_field", nil) return end
        local patch = {}
        if field == "friendly_fire" then patch.friendly_fire = payload.value
        elseif field == "npc_attack_rate" then patch.npc_attack_rate = payload.value
        elseif field == "npc_difficulty" then patch.npc_difficulty = payload.value
        elseif field == "allowed_tools" then patch.allowed_tools = payload.value
        elseif field == "isolation" then patch.isolation = payload.value
        elseif field == "default_mode" then patch.default_mode = payload.value
        elseif field == "npc_count" then patch.npc = { count = payload.value }
        elseif field == "npc_health" then patch.npc = { health = payload.value }
        elseif field == "npc_policy" then
            patch.npc = { policy = payload.value, movement_profile = payload.value }
        elseif field == "npc_loadout" or field == "npc_tool" then
            local clean = parse_tool_list(payload.value)
            if not clean then
                reply(false, "invalid_npc_loadout", { field = field, revision = lastPublishedRevision })
                return
            end
            patch.npc = { loadout = { clean[1] } }
        elseif field == "npc_attacks" then
            if type(payload.value) ~= "boolean" then
                reply(false, "invalid_npc_attacks", { field = field, revision = lastPublishedRevision })
                return
            end
            patch.npc = { attacks_enabled = payload.value }
        else
            reply(false, "unknown_field", { field = field, revision = lastPublishedRevision })
            return
        end
        local ok, reason, result = apply_shared_settings(playerId, patch, requestId)
        if ok then
            result = result or {}
            result.field = field
            result.value = payload.value
            result.revision = lastPublishedRevision
            reply(true, "", result)
        else
            reply(false, reason or "invalid_value", {
                field = field, value = payload.value, revision = lastPublishedRevision,
            })
        end
        return
    elseif action == "settings.shared" or action == "settings.host" or action == "host.settings" or
           action == "settings.apply" or action == "shared.settings" then
        emit("aim.settings.requested", {
            request = requestId, player = playerId, action = "shared",
            revision = tonumber(req.revision or payload.revision or lastPublishedRevision) or 0,
            tick = tickCount,
        })
        local ok, reason, result = apply_shared_settings(playerId, payload, requestId)
        if ok then
            reply(true, "", result)
        else
            reply(false, reason or "rejected", { revision = lastPublishedRevision })
        end
        return
    elseif action == "settings.personal" or action == "personal.settings" or
           action == "mode.request" or action == "mode.select" or action == "mode.choose" then
        emit("aim.settings.requested", {
            request = requestId, player = playerId, action = "personal",
            revision = tonumber(req.revision or payload.revision or lastPublishedRevision) or 0,
            tick = tickCount,
        })
        local ok, reason, result = apply_personal_settings(playerId, payload, requestId)
        if ok then
            reply(true, "", result)
        else
            reply(false, reason or "rejected", { revision = lastPublishedRevision })
        end
        return
    elseif action == "settings.propose_force" or action == "mode.force" or action == "force_mode" or
           action == "vote.request" or action == "host.force_mode" then
        local deferReply = (action == "settings.propose_force")
        if not is_host_player(playerId) then
            reply(false, hasHost and "not_host" or "host_departed", { revision = lastPublishedRevision })
            return
        end
        if not hasHost then reply(false, "host_departed", { revision = lastPublishedRevision }) return end
        if payload.base_revision ~= nil and action == "settings.propose_force" then
            local rev = tonumber(payload.base_revision)
            if rev == nil or rev ~= current_revision() then
                reply(false, "stale_revision", { mode = payload.mode, revision = lastPublishedRevision })
                return
            end
        end
        local rawMode = payload.mode
        local forcedMode = nil
        local forceIsolation = nil
        local rawText = tostring(rawMode or ""):lower()
        if rawText == "shared" or rawText == "force_shared" then
            local hostRec = players[playerId]
            forcedMode = (hostRec and (hostRec.mode_pref or hostRec.mode)) or settings.forced_mode
            if not forcedMode or forcedMode < 1 or forcedMode > 4 then forcedMode = settings.default_mode end
            forceIsolation = "shared"
        else
            forcedMode = parse_mode_value(rawMode)
        end
        if not forcedMode then
            reply(false, "invalid_mode", { revision = lastPublishedRevision })
            return
        end
        local openVote = api("session", "open_vote")
        if not openVote then reply(false, "vote_unavailable", { revision = lastPublishedRevision }) return end
        local proposalId = openVote("force_mode", { mode = forcedMode, raw_mode = rawMode, host = playerId }, 15)
        if type(proposalId) ~= "number" or proposalId <= 0 then
            reply(false, "vote_open_failed", { revision = lastPublishedRevision })
            return
        end
        proposals[proposalId] = {
            mode = rawMode, forced_mode = forcedMode,
            isolation = forceIsolation, request_id = requestId, player = playerId,
        }
        activeVote = {
            proposal_id = proposalId, status = "open",
            mode = rawMode, forced_mode = forcedMode,
        }
        publish_state(true)
        emit("aim.vote.requested", {
            proposal = proposalId, player = playerId, mode = forcedMode,
            mode_name = modeName(forcedMode), raw_mode = tostring(rawMode),
            tick = tickCount,
        })
        if not deferReply then
            reply(true, "", { proposal_id = proposalId, mode = rawMode, forced_mode = forcedMode, window_seconds = 15 })
        end
        return
    elseif action == "feedback.share" then
        local wid = tonumber(payload.window_id or payload.window or 0) or 0
        local targets = payload.target_ids or payload.recipients or {}
        if type(targets) ~= "table" then targets = {} end
        local ok, reason = metrics_share(playerId, wid, targets, payload.include_raw == true)
        if ok then
            reply(true, "", { window_id = wid, shared = true, revocable = true })
        else
            reply(false, reason or "share_rejected", { window_id = wid })
        end
        return
    elseif action == "feedback.revoke" then
        local wid = tonumber(payload.window_id or payload.window or 0) or 0
        local ok, reason = metrics_revoke(playerId, wid)
        if ok then
            reply(true, "", { window_id = wid, revoked = true })
        else
            reply(false, reason or "revoke_rejected", { window_id = wid })
        end
        return
    elseif action == "feedback.get" then
        local wid = tonumber(payload.window_id or payload.window or 0) or 0
        local ok, reason, data = metrics_get(playerId, wid)
        if ok then
            reply(true, "", data or { window_id = wid })
        else
            reply(false, reason or "feedback_denied", { window_id = wid })
        end
        return
    elseif action == "load.report" then
        if not is_host_player(playerId) then
            reply(false, hasHost and "not_host" or "host_departed", nil)
            return
        end
        local f = api("metrics", "load_window")
        if f then
            pcall(f, payload)
            reply(true, "", { recorded = true })
        else
            reply(false, "load_binding_unavailable", nil)
        end
        return
    else
        emit("aim.settings.rejected", {
            request = requestId, player = playerId, action = tostring(rawAction),
            reason = "unknown_action", revision = lastPublishedRevision, tick = tickCount,
        })
        reply(false, "unknown_action", { revision = lastPublishedRevision })
        return
    end
end

local function handle_vote_resolved(result)
    if type(result) ~= "table" then return end
    local proposalId = tonumber(result.proposal_id or result.proposal or 0) or 0
    local passed = result.passed == true
    local yes = tonumber(result.yes or 0) or 0
    local no = tonumber(result.no or 0) or 0
    local record = proposals[proposalId]
    proposals[proposalId] = nil
    local rawMode = nil
    local forcedMode = nil
    local forceIsolation = nil
    local storedRequestId = 0
    local storedPlayerId = 0
    if type(record) == "table" then
        rawMode = record.mode
        forcedMode = record.forced_mode
        forceIsolation = record.isolation
        storedRequestId = tonumber(record.request_id or 0) or 0
        storedPlayerId = tonumber(record.player or 0) or 0
    else
        rawMode = result.payload and result.payload.raw_mode or result.payload and result.payload.mode or record
        forcedMode = tonumber(record) or parse_mode_value(rawMode)
    end
    local function respondVote(accepted, reason, payloadResult)
        if storedRequestId > 0 then
            local respond = api("session", "respond")
            if respond then pcall(respond, storedRequestId, accepted, reason or "", payloadResult or {}, storedPlayerId) end
        end
    end
    -- Agreed policy: simple majority of connected non-host eligible voters;
    -- tie keeps the host proposal.
    local keepProposal = passed or (yes == no)
    if not keepProposal then
        activeVote = { proposal_id = 0, status = "rejected", mode = rawMode, yes = yes, no = no }
        emit("aim.vote.rejected", {
            proposal = proposalId, passed = false, reason = tostring(result.reason or "failed"),
            yes = yes, no = no, tick = tickCount,
        })
        mark_dirty()
        respondVote(false, "vote_rejected", { mode = rawMode, forced_mode = forcedMode, yes = yes, no = no, revision = lastPublishedRevision })
        publish_state(true)
        return
    end
    if not forcedMode or forcedMode < 1 or forcedMode > 4 then
        respondVote(false, "invalid_mode", { mode = rawMode, yes = yes, no = no, revision = lastPublishedRevision })
        return
    end
    settings.forced_mode = forcedMode
    if forceIsolation == "shared" then settings.isolation = "shared" end
    for _, rec in pairs(players) do
        rec.mode = forcedMode
        rec.tool = nil
        rec.tool_ready = false
        rec.tool_retry_tick = 0
    end
    for _, key in ipairs(sortedKeys(arenas)) do clear_arena_entities(arenas[key], "forced_mode_changed") end
    mark_dirty()
    emit("aim.vote.applied", {
        proposal = proposalId, mode = forcedMode, mode_name = modeName(forcedMode),
        raw_mode = tostring(rawMode or ""), yes = yes, no = no, tick = tickCount,
    })
    emit("aim.settings.applied", {
        request = storedRequestId > 0 and storedRequestId or proposalId, player = 0,
        changed = forceIsolation == "shared" and "forced_mode,isolation" or "forced_mode",
        mode = forcedMode, cause = "vote", tick = tickCount,
    })
    activeVote = { proposal_id = 0, status = "passed", mode = rawMode, forced_mode = forcedMode, yes = yes, no = no }
    publish_state(true)
    respondVote(true, passed and "vote_passed" or "vote_tie_keeps_host",
        { mode = rawMode, forced_mode = forcedMode, yes = yes, no = no,
          tie = (not passed) and yes == no, revision = lastPublishedRevision })
end

-- Register callbacks / configure once.
if api("combat", "on_hit") then
    pcall(api("combat", "on_hit"), function(record) on_hit_record(record) end)
end
if api("tool", "on_event") then
    pcall(api("tool", "on_event"), function(record)
        if type(record) ~= "table" then return end
        local fields = record.fields or {}
        local eventName = tostring(record.event or "")
        if eventName == "luau.tool.scope.fired" then
            local actor = tonumber(fields.actor or fields.actor_id or 0)
            local rec = actor and players[actor] or nil
            if rec then
                rec.last_fire_tick = tickCount
                rec.shots = rec.shots + 1
                if fields.applied ~= true and fields.hit ~= true then
                    rec.misses = rec.misses + 1
                    emit("aim.shot", {
                        player = rec.id, hit = 0, cause = "scoped",
                        shots = rec.shots, hits = rec.hits, misses = rec.misses,
                        arena = rec.arena or "", mode = rec.mode, tick = tickCount,
                    })
                end
            end
        elseif eventName == "luau.tool.bow.fired" then
            local actor = tonumber(fields.actor or fields.actor_id or 0)
            if actor and players[actor] then
                players[actor].last_fire_tick = tickCount
                players[actor].shots = players[actor].shots + 1
            end
        elseif eventName == "luau.tool.beam.sample" then
            -- Mode-2 wall spheres are physical parts; when B reports a part hit
            -- the creation scores it via aim.score.changed (no extra damage).
            if fields.hit == true and fields.hit_kind == "part" then
                local actor = tonumber(fields.actor_id or fields.actor or 0)
                local partId = tonumber(fields.target_id or fields.target or fields.part or 0)
                local rec = actor and players[actor] or nil
                if rec and rec.alive and partId and partId > 0 then
                    local arenaId = partArena[partId]
                    local recArena = arenas[rec.arena or ""]
                    if arenaId and recArena and arenaId == recArena.id then
                        local rayId = tostring(fields.ray_id or fields.damage_id or tickCount) ..
                            ":" .. tostring(fields.tick or tickCount)
                        if rec.last_beam_ray ~= rayId then
                            rec.last_beam_ray = rayId
                            if rec.last_hit_tick ~= tickCount or rec.last_hit_victim ~= partId then
                                rec.last_hit_victim = partId
                                register_hit(rec, 1, "body", partId, "beam_part")
                            end
                        end
                    end
                end
            end
        end
    end)
end
if api("session", "on_request") then
    pcall(api("session", "on_request"), function(req) handle_request(req) end)
end
if api("session", "on_vote_resolved") then
    pcall(api("session", "on_vote_resolved"), function(result) handle_vote_resolved(result) end)
end
if api("game", "on_round_phase") then
    pcall(api("game", "on_round_phase"), function(info)
        if type(info) == "table" then apply_round_phase(info.phase) end
    end)
end

local function emit_load_sample()
    local modeCounts = { [1] = 0, [2] = 0, [3] = 0, [4] = 0 }
    local privateCount, sharedCount = 0, 0
    for _, rec in pairs(players) do
        modeCounts[rec.mode] = (modeCounts[rec.mode] or 0) + 1
        local arena = arenas[rec.arena or ""]
        if arena and arena.kind == "private" then privateCount = privateCount + 1 else sharedCount = sharedCount + 1 end
    end
    local participants = #sortedKeys(players)
    local modeMix = string.format("m1=%d,m2=%d,m3=%d,m4=%d,shared=%d,private=%d",
        modeCounts[1], modeCounts[2], modeCounts[3], modeCounts[4], sharedCount, privateCount)
    local key = tostring(participants) .. "|" .. modeMix .. "|" .. tostring(#sortedKeys(arenas))
    if loadContextAvailable and key ~= lastLoadKey then
        lastLoadKey = key
        local f = api("metrics", "load_context")
        if f then
            pcall(f, {
                participants = participants, mode_mix = modeMix,
                bandwidth_kb_s = 0.0, memory_mb = 0.0, errors = 0, dropped_samples = 0,
                hardware = "", interval_ticks = math.max(30, math.floor(tonumber(settings.load_sample_ticks) or 120)),
            })
        end
    end
    emit("aim.load.sample", {
        participants = participants,
        mode_1 = modeCounts[1], mode_2 = modeCounts[2], mode_3 = modeCounts[3], mode_4 = modeCounts[4],
        shared = sharedCount, private = privateCount, arenas = #sortedKeys(arenas),
        tick = tickCount, tick_rate = TICK_RATE, revision = lastPublishedRevision,
    })
end

local function tick_load_sample()
    local interval = math.max(30, math.floor(tonumber(settings.load_sample_ticks) or 120))
    if tickCount >= nextLoadSampleTick then
        nextLoadSampleTick = tickCount + interval
        emit_load_sample()
    end
end

local function tick_players_and_arenas()
    for _, id in ipairs(sortedKeys(players)) do
        push_player_motion_state(players[id])
    end
    for _, key in ipairs(sortedKeys(arenas)) do
        local arena = arenas[key]
        if arena.mode == 2 then
            tick_wall_targets(arena)
        else
            tick_arena_npcs(arena)
        end
        for _, pid in ipairs(sortedKeys(arena.viewers)) do
            local rec = players[pid]
            if rec and rec.arena == key then
                if rec.session_start_tick == nil then rec.session_start_tick = tickCount end
                tick_player_death_and_tools(rec, arena)
                if rec.alive then
                    tick_player_tracking(rec, arena)
                    tick_player_rifle(rec, arena)
                end
                if tickCount % 60 == 0 then report_metrics_stats(rec) end
            end
        end
    end
end

mimita.on_tick(function()
    tickCount = tickCount + 1
    ensure_config_loaded()
    if not sessionApiAvailable then return end
    if not scriptReadyLogged then
        scriptReadyLogged = true
        emit("aim.mp.script.ready", {
            schema = 2, config_source = configSource,
            session_api = sessionApiAvailable, metrics_api = metricsApiAvailable,
            npc_policy_api = npcPolicyApiAvailable, npc_action_api = actionApiAvailable,
            visibility_api = visibilityApiAvailable, tick = tickCount,
        })
        if not metricsApiAvailable then
            call("log", "warn", "aim.mp.metrics_binding_unavailable")
        end
    end
    if not multiplayerActive then
        -- Legacy Gate 1 trainer owns the world until the first request or an
        -- explicit aim_trainer/mp_config.json override activates multiplayer.
        refresh_player_session()
        return
    end
    if not matchReady then
        local roundApi = api("game", "round")
        if roundApi then
            local ok, info = pcall(roundApi)
            if ok and type(info) == "table" and type(info.phase) == "string" then
                apply_round_phase(info.phase)
            end
        end
    end
    if lastPublishedRevision == 0 then publish_state(true) end
    refresh_arenas_and_players()
    tick_players_and_arenas()
    if tickCount >= pendingScorePublishTick and pendingStatePublish then publish_state(false) end
    tick_load_sample()
end)
