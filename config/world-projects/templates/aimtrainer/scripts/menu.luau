-- @context client
-- @capabilities app.now_ms, gui.begin, gui.button, gui.checkbox, gui.draw_rect, gui.draw_text, gui.label, gui.panel, gui.screen_size, gui.set_focus, gui.slider, gui.text_input, gui.window, input.cursor, input.key_down, input.key_pressed, input.mouse_down, log.event, session.on_response, session.request, session.state, session.vote, ui.notify, window.info, window.set_cursor_mode
-- R-AIM-MP-01 client menu presentation (issue-61d8a9f0c427).
-- Draws the visible screen button and Aim Trainer menu through the one Luau
-- GUI host. It never mutates shared state: every change is a bounded request
-- to the server session owner, and the server owns permission/revision checks.

local APP = "aim-trainer-menu"
local OPEN_X, OPEN_Y, OPEN_W, OPEN_H = 24, 24, 190, 44
local WIN_X, WIN_Y, WIN_W, WIN_H = 600, 100, 700, 900

local menuOpen = false
local savedCursorMode = 0
local statusText = "Ready"
local pendingRequest = nil
local pendingField = nil
local pendingValue = nil
local localTick = 0
local lastStateRevision = -1
local lastTextChangeTick = -100
local dirtyFields = {}
local localSettings = {
    friendly_fire = false,
    npc_attack_rate = 0.5,
    npc_difficulty = 3,
    allowed_tools = "beam,rifle",
    isolation = "mixed",
    npc_count = 1,
    npc_health = 120,
    npc_policy = "left_right",
    npc_loadout = "beam",
    npc_attacks = true,
}
local voteProposal = 0
local voteStatus = ""
local sentText = "beam,rifle"
local localPersonal = {
    mode = 1,
    space = "group",
    tool = "beam",
}
local feedbackStatus = "Feedback private"

local function logEvent(name, fields)
    if mimita.log and mimita.log.event then
        mimita.log.event(name, fields or {})
    end
end

local function syncFromState(force)
    local snap = mimita.session.state() or {}
    local revision = tonumber(snap.revision) or 0
    if not force and revision == lastStateRevision then return end
    lastStateRevision = revision
    local state = snap.state or {}
    local settings = state.settings or {}
    local changed = false
    local function assign(key, value)
        if localSettings[key] ~= value then
            localSettings[key] = value
            changed = true
        end
    end
    for key, fallback in pairs({
        friendly_fire = false,
        npc_attack_rate = 0.5,
        npc_difficulty = 3,
        allowed_tools = "beam,rifle",
    }) do
        local value = settings[key]
        if value == nil then value = fallback end
        assign(key, value)
    end
    assign("isolation", tostring(settings.isolation or "mixed"))
    local npc = type(settings.npc) == "table" and settings.npc or {}
    assign("npc_count", math.floor((tonumber(npc.count) or 1) + 0.5))
    assign("npc_health", math.floor((tonumber(npc.health) or 120) + 0.5))
    assign("npc_policy", tostring(npc.policy or "left_right"))
    local loadout = type(npc.loadout) == "table" and npc.loadout or {}
    local firstTool = type(loadout[1]) == "string" and loadout[1] or "beam"
    assign("npc_loadout", firstTool)
    assign("npc_attacks", npc.attacks_enabled == true)
    sentText = localSettings.allowed_tools
    if changed then
        dirtyFields = {}
    end
    local vote = state.vote
    if type(vote) == "table" then
        voteProposal = tonumber(vote.proposal_id) or voteProposal
        voteStatus = tostring(vote.status or voteStatus or "")
    end
end

local function setStatus(text)
    statusText = text
    logEvent("aim.gui.status", { text = tostring(text) })
end

local function sendRequest(action, payload, label)
    if pendingRequest ~= nil then
        return 0
    end
    pendingField = nil
    pendingValue = nil
    local requestId = mimita.session.request(action, payload)
    if requestId == 0 then
        setStatus("Request denied locally")
        return 0
    end
    pendingRequest = requestId
    setStatus("Pending " .. tostring(label or action) .. " request " ..
        tostring(requestId))
    return requestId
end

local function submitPersonal(label)
    local snap = mimita.session.state() or {}
    local requestId = sendRequest("personal.settings", {
        mode = localPersonal.mode,
        space = localPersonal.space,
        tool = localPersonal.tool,
        base_revision = tonumber(snap.revision) or 0,
    }, label or "personal")
    return requestId
end

local function submit(field, value)
    if pendingRequest ~= nil then
        dirtyFields[field] = value
        return
    end
    local snap = mimita.session.state() or {}
    local revision = tonumber(snap.revision) or 0
    local requestId = sendRequest("settings.update", {
        field = field,
        value = value,
        base_revision = revision,
        host_only = true,
    }, field)
    if requestId == 0 then
        dirtyFields = {}
    else
        pendingField = field
        pendingValue = value
    end
end

local function submitFriendlyFire(value)
    localSettings.friendly_fire = value
    submit("friendly_fire", value)
end

local function submitNumber(field, value)
    localSettings[field] = value
    submit(field, value)
end

local function submitTools(text)
    localSettings.allowed_tools = text
    submit("allowed_tools", text)
end

local function openMenu()
    if menuOpen then return end
    local info = mimita.window.info() or {}
    savedCursorMode = tonumber(info.cursor_mode) or 0
    menuOpen = true
    mimita.gui.set_focus("")
    local ok = mimita.window.set_cursor_mode(0)
    setStatus("Menu opened")
    logEvent("aim.gui.menu_changed", {
        open = true,
        cursor_mode_before = savedCursorMode,
        cursor_mode_after = 0,
        applied = ok,
        allowed_tools_seen = tostring(localSettings.allowed_tools or ""),
    })
    logEvent("aim.input.context", {
        context = "menu",
        cursor_mode = 0,
        capture = false,
    })
end

local function closeMenu()
    if not menuOpen then return end
    menuOpen = false
    mimita.gui.set_focus("")
    local ok = mimita.window.set_cursor_mode(savedCursorMode)
    logEvent("aim.gui.menu_changed", {
        open = false,
        cursor_mode_before = 0,
        cursor_mode_after = savedCursorMode,
        applied = ok,
    })
    logEvent("aim.input.context", {
        context = "gameplay",
        cursor_mode = savedCursorMode,
        capture = savedCursorMode == 2,
    })
    setStatus("Menu closed")
end

mimita.session.on_response(function(response)
    if not response or pendingRequest == nil or
        tonumber(response.request_id) ~= tonumber(pendingRequest) then
        return
    end
    local failedField = nil
    for field, _ in pairs(dirtyFields) do
        failedField = field
        break
    end
    local respondedField = pendingField
    local respondedValue = pendingValue
    pendingRequest = nil
    pendingField = nil
    pendingValue = nil
    if response.accepted then
        if respondedField ~= nil then
            localSettings[respondedField] = respondedValue
        end
        setStatus("Accepted revision " .. tostring(response.revision))
        syncFromState(false)
    else
        setStatus("Rejected: " .. tostring(response.reason or "unknown"))
        dirtyFields = {}
        syncFromState(true)
    end
    logEvent("aim.gui.response", {
        accepted = response.accepted == true,
        reason = tostring(response.reason or ""),
        revision = tonumber(response.revision) or 0,
        request_id = tonumber(response.request_id) or 0,
        field = tostring(failedField or ""),
    })
end)

local ISO_ORDER = { "shared", "private", "mixed" }
local POLICY_ORDER = { "left_right", "mirror", "anti_mirror" }
local TOOL_ORDER = { "beam", "rifle", "scoped", "bow", "grapple" }

local function nextInList(order, value)
    for i = 1, #order do
        if order[i] == value then return order[(i % #order) + 1] end
    end
    return order[1]
end

local function drawOpenButton()
    local btn = mimita.gui.button({
        id = "menu_open",
        text = "Aim Trainer",
        x = OPEN_X, y = OPEN_Y, w = OPEN_W, h = OPEN_H,
        color = { r = 0.12, g = 0.34, b = 0.58, a = 1.0 },
        font_size = 0.32,
    })
    if btn.clicked then
        logEvent("aim.gui.activated", { widget = "menu_open", input = "pointer" })
        openMenu()
    end
end

local function drawMenu()
    local win = mimita.gui.window({
        id = "menu_window",
        title = "Aim Trainer Menu",
        x = WIN_X, y = WIN_Y, w = WIN_W, h = WIN_H,
        draggable = false,
        resizable = false,
        color = { r = 0.06, g = 0.09, b = 0.14, a = 0.96 },
    })
    local x = win.x
    local y = win.y
    local w = win.w
    mimita.gui.panel({
        id = "menu_bg",
        x = x + 12, y = y + 40, w = w - 24, h = win.h - 52,
        color = { r = 0.08, g = 0.11, b = 0.17, a = 0.94 },
    })
    local snap = mimita.session.state() or {}
    local revision = tonumber(snap.revision) or 0
    mimita.gui.label({
        id = "menu_revision",
        text = "Session revision " .. tostring(revision) ..
            "   Status: " .. tostring(statusText),
        x = x + 24, y = y + 48, w = w - 220, h = 32,
        font_size = 0.30,
        text_color = { r = 0.86, g = 0.94, b = 1.0, a = 1.0 },
    })
    local closeBtn = mimita.gui.button({
        id = "menu_close",
        text = "Close",
        x = x + w - 150, y = y + 44, w = 120, h = 36,
        color = { r = 0.35, g = 0.15, b = 0.15, a = 1.0 },
        font_size = 0.30,
    })
    if closeBtn.clicked then
        logEvent("aim.gui.activated", { widget = "menu_close", input = "pointer" })
        closeMenu()
        return
    end
    mimita.gui.label({
        id = "label_host_settings",
        text = "Host shared settings (server validated)",
        x = x + 24, y = y + 88, w = 420, h = 28,
        font_size = 0.28,
        text_color = { r = 0.70, g = 0.82, b = 0.96, a = 1.0 },
    })
    local cb = mimita.gui.checkbox({
        id = "friendly_fire",
        text = "Friendly Fire",
        checked = localSettings.friendly_fire == true,
        x = x + 24, y = y + 128, w = 120, h = 34,
    })
    local cbChecked = cb.checked == true
    if cbChecked ~= seenFriendlyFire then
        seenFriendlyFire = cbChecked
        if cbChecked ~= (localSettings.friendly_fire == true) then
            submitFriendlyFire(cbChecked)
        end
    end
    local attack = mimita.gui.slider({
        id = "npc_attack_rate",
        text = "NPC attack rate",
        value = tonumber(localSettings.npc_attack_rate) or 0.5,
        min = 0.0, max = 2.0,
        x = x + 260, y = y + 140, w = 260, h = 24,
    })
    if math.abs((tonumber(attack.value) or 0) -
                (tonumber(localSettings.npc_attack_rate) or 0)) > 0.001 then
        localSettings.npc_attack_rate = attack.value
        dirtyFields["npc_attack_rate"] = attack.value
    end
    local difficulty = mimita.gui.slider({
        id = "npc_difficulty",
        text = "NPC difficulty",
        value = tonumber(localSettings.npc_difficulty) or 3,
        min = 0.0, max = 10.0,
        x = x + 260, y = y + 210, w = 260, h = 24,
    })
    if math.abs((tonumber(difficulty.value) or 0) -
                (tonumber(localSettings.npc_difficulty) or 3)) > 0.001 then
        localSettings.npc_difficulty = difficulty.value
        dirtyFields["npc_difficulty"] = difficulty.value
    end
    local tools = mimita.gui.text_input({
        id = "allowed_tools",
        text = tostring(localSettings.allowed_tools or ""),
        placeholder = "allowed tools: beam,rifle,bow,grapple",
        x = x + 24, y = y + 270, w = 420, h = 38,
    })
    if tools.text ~= nil and tools.text ~= tostring(localSettings.allowed_tools or "") then
        localSettings.allowed_tools = tools.text
        lastTextChangeTick = localTick
        dirtyFields["allowed_tools"] = tools.text
    end
    local applyBtn = mimita.gui.button({
        id = "apply_tools",
        text = "Apply Tools",
        x = x + 468, y = y + 270, w = 160, h = 38,
        color = { r = 0.14, g = 0.42, b = 0.30, a = 1.0 },
        font_size = 0.30,
    })
    if applyBtn.clicked then
        logEvent("aim.gui.activated", { widget = "apply_tools", input = "pointer" })
        local value = tostring(localSettings.allowed_tools or "")
        sentText = value
        dirtyFields["allowed_tools"] = nil
        submitTools(value)
    end
    local proposeBtn = mimita.gui.button({
        id = "propose_force",
        text = "Propose Shared",
        x = x + 24, y = y + 340, w = 190, h = 40,
        color = { r = 0.30, g = 0.24, b = 0.50, a = 1.0 },
        font_size = 0.28,
    })
    if proposeBtn.clicked then
        logEvent("aim.gui.activated", { widget = "propose_force", input = "pointer" })
        if pendingRequest == nil then
            local snap2 = mimita.session.state() or {}
            local id = mimita.session.request("settings.propose_force", {
                mode = "shared",
                base_revision = tonumber(snap2.revision) or 0,
                host_only = true,
            })
            if id ~= 0 then
                pendingRequest = id
                setStatus("Pending force proposal " .. tostring(id))
            end
        end
    end
    local voteLabel = voteStatus ~= "" and ("Vote: " .. tostring(voteStatus))
        or "No active vote"
    mimita.gui.label({
        id = "vote_status",
        text = voteLabel .. " (proposal " .. tostring(voteProposal) .. ")",
        x = x + 240, y = y + 348, w = 400, h = 28,
        font_size = 0.26,
        text_color = { r = 0.86, g = 0.86, b = 0.70, a = 1.0 },
    })
    if voteProposal > 0 then
        local yesBtn = mimita.gui.button({
            id = "vote_yes",
            text = "Vote Yes",
            x = x + 24, y = y + 400, w = 150, h = 38,
            color = { r = 0.16, g = 0.40, b = 0.28, a = 1.0 },
            font_size = 0.28,
        })
        if yesBtn.clicked then
            logEvent("aim.gui.activated", { widget = "vote_yes", input = "pointer" })
            mimita.session.vote(voteProposal, "yes")
            setStatus("Vote yes sent")
        end
        local noBtn = mimita.gui.button({
            id = "vote_no",
            text = "Vote No",
            x = x + 190, y = y + 400, w = 150, h = 38,
            color = { r = 0.42, g = 0.18, b = 0.18, a = 1.0 },
            font_size = 0.28,
        })
        if noBtn.clicked then
            logEvent("aim.gui.activated", { widget = "vote_no", input = "pointer" })
            mimita.session.vote(voteProposal, "no")
            setStatus("Vote no sent")
        end
    end
    mimita.gui.label({
        id = "menu_hint",
        text = "Changes are requests; only the host can change shared settings. Press P to close.",
        x = x + 24, y = y + 462, w = w - 48, h = 30,
        font_size = 0.24,
        text_color = { r = 0.66, g = 0.72, b = 0.82, a = 1.0 },
    })
    mimita.gui.label({
        id = "label_personal",
        text = "Personal practice (mode / space / tool / feedback)",
        x = x + 24, y = y + 500, w = 480, h = 28,
        font_size = 0.26,
        text_color = { r = 0.70, g = 0.82, b = 0.96, a = 1.0 },
    })
    for mode = 1, 4 do
        local modeBtn = mimita.gui.button({
            id = "mode_" .. tostring(mode),
            text = "Mode " .. tostring(mode),
            x = x + 24 + (mode - 1) * 112, y = y + 532, w = 104, h = 34,
            color = (localPersonal.mode == mode)
                and { r = 0.16, g = 0.48, b = 0.32, a = 1.0 }
                or { r = 0.16, g = 0.28, b = 0.46, a = 1.0 },
            font_size = 0.26,
        })
        if modeBtn.clicked then
            logEvent("aim.gui.activated", { widget = "mode_" .. tostring(mode), input = "pointer" })
            localPersonal.mode = mode
            submitPersonal("mode")
        end
    end
    local spaceBtn = mimita.gui.button({
        id = "cycle_space",
        text = "Space: " .. tostring(localPersonal.space),
        x = x + 24, y = y + 580, w = 190, h = 34,
        color = { r = 0.20, g = 0.30, b = 0.46, a = 1.0 },
        font_size = 0.26,
    })
    if spaceBtn.clicked then
        logEvent("aim.gui.activated", { widget = "cycle_space", input = "pointer" })
        localPersonal.space = localPersonal.space == "group" and "private" or "group"
        submitPersonal("space")
    end
    local toolBtn = mimita.gui.button({
        id = "cycle_tool",
        text = "Tool: " .. tostring(localPersonal.tool),
        x = x + 230, y = y + 580, w = 190, h = 34,
        color = { r = 0.20, g = 0.30, b = 0.46, a = 1.0 },
        font_size = 0.26,
    })
    if toolBtn.clicked then
        logEvent("aim.gui.activated", { widget = "cycle_tool", input = "pointer" })
        local toolOrder = { "beam", "rifle", "scoped", "bow", "grapple" }
        local found = 1
        for i = 1, #toolOrder do
            if toolOrder[i] == localPersonal.tool then found = i end
        end
        localPersonal.tool = toolOrder[(found % #toolOrder) + 1]
        submitPersonal("tool")
    end
    local shareBtn = mimita.gui.button({
        id = "feedback_share",
        text = "Share Feedback",
        x = x + 24, y = y + 632, w = 190, h = 34,
        color = { r = 0.26, g = 0.34, b = 0.20, a = 1.0 },
        font_size = 0.25,
    })
    if shareBtn.clicked then
        logEvent("aim.gui.activated", { widget = "feedback_share", input = "pointer" })
        local id = sendRequest("feedback.share", {
            window_id = 1, target_ids = {}, include_raw = false,
        }, "feedback share")
        if id ~= 0 then feedbackStatus = "Feedback share pending" end
    end
    local revokeBtn = mimita.gui.button({
        id = "feedback_revoke",
        text = "Revoke Feedback",
        x = x + 230, y = y + 632, w = 190, h = 34,
        color = { r = 0.38, g = 0.22, b = 0.18, a = 1.0 },
        font_size = 0.25,
    })
    if revokeBtn.clicked then
        logEvent("aim.gui.activated", { widget = "feedback_revoke", input = "pointer" })
        local id = sendRequest("feedback.revoke", { window_id = 1 }, "feedback revoke")
        if id ~= 0 then feedbackStatus = "Feedback revoke pending" end
    end
    local getBtn = mimita.gui.button({
        id = "feedback_get",
        text = "Get Feedback",
        x = x + 436, y = y + 632, w = 190, h = 34,
        color = { r = 0.22, g = 0.26, b = 0.38, a = 1.0 },
        font_size = 0.25,
    })
    if getBtn.clicked then
        logEvent("aim.gui.activated", { widget = "feedback_get", input = "pointer" })
        local id = sendRequest("feedback.get", { window_id = 1 }, "feedback get")
        if id ~= 0 then feedbackStatus = "Feedback get pending" end
    end
    mimita.gui.label({
        id = "feedback_status",
        text = tostring(feedbackStatus),
        x = x + 24, y = y + 674, w = w - 48, h = 22,
        font_size = 0.22,
        text_color = { r = 0.70, g = 0.78, b = 0.70, a = 1.0 },
    })
    mimita.gui.label({
        id = "label_host_policy",
        text = "Host isolation / NPC policy",
        x = x + 24, y = y + 710, w = 480, h = 28,
        font_size = 0.26,
        text_color = { r = 0.70, g = 0.82, b = 0.96, a = 1.0 },
    })
    local isoBtn = mimita.gui.button({
        id = "cycle_isolation",
        text = "Isolation: " .. tostring(localSettings.isolation),
        x = x + 24, y = y + 740, w = 190, h = 34,
        color = { r = 0.20, g = 0.30, b = 0.46, a = 1.0 },
        font_size = 0.24,
    })
    if isoBtn.clicked then
        logEvent("aim.gui.activated", { widget = "cycle_isolation", input = "pointer" })
        local value = nextInList(ISO_ORDER, tostring(localSettings.isolation))
        localSettings.isolation = value
        submit("isolation", value)
    end
    local attacksCb = mimita.gui.checkbox({
        id = "npc_attacks",
        text = "NPC Attacks",
        checked = localSettings.npc_attacks == true,
        x = x + 230, y = y + 740, w = 120, h = 34,
    })
    local attacksChecked = attacksCb.checked == true
    if attacksChecked ~= seenNpcAttacks then
        seenNpcAttacks = attacksChecked
        if attacksChecked ~= (localSettings.npc_attacks == true) then
            localSettings.npc_attacks = attacksChecked
            submit("npc_attacks", attacksChecked)
        end
    end
    local policyBtn = mimita.gui.button({
        id = "cycle_npc_policy",
        text = "Policy: " .. tostring(localSettings.npc_policy),
        x = x + 370, y = y + 740, w = 150, h = 34,
        color = { r = 0.20, g = 0.30, b = 0.46, a = 1.0 },
        font_size = 0.22,
    })
    if policyBtn.clicked then
        logEvent("aim.gui.activated", { widget = "cycle_npc_policy", input = "pointer" })
        local value = nextInList(POLICY_ORDER, tostring(localSettings.npc_policy))
        localSettings.npc_policy = value
        submit("npc_policy", value)
    end
    local loadoutBtn = mimita.gui.button({
        id = "cycle_npc_loadout",
        text = "NPC tool: " .. tostring(localSettings.npc_loadout),
        x = x + 535, y = y + 740, w = 140, h = 34,
        color = { r = 0.20, g = 0.30, b = 0.46, a = 1.0 },
        font_size = 0.20,
    })
    if loadoutBtn.clicked then
        logEvent("aim.gui.activated", { widget = "cycle_npc_loadout", input = "pointer" })
        local value = nextInList(TOOL_ORDER, tostring(localSettings.npc_loadout))
        localSettings.npc_loadout = value
        submit("npc_loadout", value)
    end
    local countSlider = mimita.gui.slider({
        id = "npc_count",
        text = "NPC count",
        value = tonumber(localSettings.npc_count) or 1,
        min = 1.0, max = 8.0,
        x = x + 24, y = y + 790, w = 260, h = 24,
    })
    local countValue = math.floor((tonumber(countSlider.value) or 1) + 0.5)
    if countValue ~= localSettings.npc_count then
        localSettings.npc_count = countValue
        dirtyFields["npc_count"] = countValue
    end
    local healthSlider = mimita.gui.slider({
        id = "npc_health",
        text = "NPC health",
        value = tonumber(localSettings.npc_health) or 120,
        min = 10.0, max = 500.0,
        x = x + 310, y = y + 790, w = 260, h = 24,
    })
    local healthValue = math.floor((tonumber(healthSlider.value) or 120) + 0.5)
    if healthValue ~= localSettings.npc_health then
        localSettings.npc_health = healthValue
        dirtyFields["npc_health"] = healthValue
    end
end

local seenFriendlyFire = nil
local seenNpcAttacks = nil
local prevOpenP = false
local prevOpenTab = false
mimita.on_tick(function()
    localTick = localTick + 1
    syncFromState(false)
    local pDown = mimita.input.key_down("p")
    local tabDown = mimita.input.key_down("tab") or
        mimita.input.key_down("controller_start") or
        mimita.input.key_down("gamepad_start")
    local pEdge = pDown and not prevOpenP
    local tabEdge = tabDown and not prevOpenTab
    prevOpenP = pDown
    prevOpenTab = tabDown
    if not menuOpen then
        if pEdge or tabEdge then
            openMenu()
            return
        end
    else
        if pEdge then
            closeMenu()
            return
        end
    end
    mimita.gui.begin({ app = APP })
    if menuOpen then
        drawMenu()
        if not menuOpen then return end
        if pendingRequest == nil then
            local submitted = false
            if dirtyFields["npc_attack_rate"] ~= nil and
                not mimita.input.mouse_down(0) then
                local value = dirtyFields["npc_attack_rate"]
                dirtyFields["npc_attack_rate"] = nil
                submitNumber("npc_attack_rate", value)
                submitted = true
            elseif dirtyFields["npc_difficulty"] ~= nil and
                not mimita.input.mouse_down(0) then
                local value = dirtyFields["npc_difficulty"]
                dirtyFields["npc_difficulty"] = nil
                submitNumber("npc_difficulty", value)
                submitted = true
            elseif dirtyFields["npc_count"] ~= nil and
                not mimita.input.mouse_down(0) then
                local value = dirtyFields["npc_count"]
                dirtyFields["npc_count"] = nil
                submitNumber("npc_count", value)
                submitted = true
            elseif dirtyFields["npc_health"] ~= nil and
                not mimita.input.mouse_down(0) then
                local value = dirtyFields["npc_health"]
                dirtyFields["npc_health"] = nil
                submitNumber("npc_health", value)
                submitted = true
            end
            if submitted then end
        end
    else
        drawOpenButton()
    end
end)
