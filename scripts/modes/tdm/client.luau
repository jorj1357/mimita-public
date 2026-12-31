-- @context client
-- @capabilities app.register, game.map_vote_state, game.vote_map, gui.begin, gui.button, gui.label, gui.panel, gui.window, input.key_pressed, log.info, ui.notify
-- Luau-authored TDM map vote UI (issue-734b62c71cd1 R-TDM-LUAU-LIFECYCLE-01).
-- Reads the authoritative server-replicated vote snapshot; clicking a button
-- or pressing 1..8 only requests a vote through the server-validated packet.

local APP = "tdm-map-vote"
local KEYS = { "1", "2", "3", "4", "5", "6", "7", "8" }

local lastRevision = -1
local lastNotifiedSelected = nil
local currentState = nil
local localTick = 0
local resultUntilTick = 0

mimita.app.register({
    id = APP,
    title = "TDM Map Vote",
    width = 720,
    height = 360,
    nav = false,
})

local function voteFor(index)
    local state = currentState
    if not state or not state.active then return end
    local candidates = state.candidates or {}
    local mapId = candidates[index]
    if not mapId then return end
    local sent = mimita.game.vote_map(mapId)
    mimita.log.info("TDM map vote client request map=" .. tostring(mapId) ..
        " sent=" .. tostring(sent))
end

local function drawResult(state)
    local selected = tostring(state.selected_map or "")
    if selected == "" then return end
    mimita.gui.begin({ app = APP })
    local win = mimita.gui.window({
        id = "result",
        title = "Next Map",
        x = 700,
        y = 96,
        w = 520,
        h = 110,
        color = { r = 0.05, g = 0.08, b = 0.13, a = 0.92 },
        resizable = false,
    })
    mimita.gui.panel({
        id = "result_bg",
        x = win.x + 12,
        y = win.y + 40,
        w = win.w - 24,
        h = win.h - 52,
        color = { r = 0.08, g = 0.12, b = 0.18, a = 0.9 },
    })
    mimita.gui.label({
        id = "result_text",
        text = "Next map: " .. selected,
        x = win.x + 24,
        y = win.y + 56,
        font_size = 0.38,
        text_color = { r = 0.82, g = 0.95, b = 1.0, a = 1 },
    })
end

mimita.on_tick(function()
    localTick = localTick + 1
    local state = mimita.game.map_vote_state()
    if not state then return end
    currentState = state
    local revision = tonumber(state.revision) or 0
    if revision ~= lastRevision then
        lastRevision = revision
        if state.active then
            local names = {}
            local candidates = state.candidates or {}
            for i = 1, #candidates do
                names[#names + 1] = tostring(candidates[i])
            end
            mimita.log.info("TDM map vote active maps=" ..
                table.concat(names, ","))
        else
            local selected = tostring(state.selected_map or "")
            if selected ~= "" and selected ~= tostring(lastNotifiedSelected) then
                lastNotifiedSelected = selected
                resultUntilTick = localTick + 240
                mimita.ui.notify("Next map: " .. selected)
                mimita.log.info("TDM map vote result selected=" .. selected)
            end
        end
    end
    if not state.active then
        if localTick < resultUntilTick then drawResult(state) end
        return
    end
    local candidates = state.candidates or {}
    for i = 1, #candidates do
        local key = KEYS[i]
        if key and mimita.input.key_pressed(key) then
            voteFor(i)
        end
    end
    local tally = state.tally or {}
    local remaining = tonumber(state.remaining_seconds) or 0
    local height = 86 + #candidates * 52
    mimita.gui.begin({ app = APP })
    local win = mimita.gui.window({
        id = "vote",
        title = "Vote Next Map",
        x = 620,
        y = 90,
        w = 680,
        h = height,
        color = { r = 0.05, g = 0.08, b = 0.13, a = 0.92 },
        resizable = false,
    })
    mimita.gui.panel({
        id = "vote_bg",
        x = win.x + 12,
        y = win.y + 40,
        w = win.w - 24,
        h = win.h - 52,
        color = { r = 0.08, g = 0.12, b = 0.18, a = 0.9 },
    })
    mimita.gui.label({
        id = "vote_timer",
        text = "Pick a map - " .. tostring(math.ceil(remaining)) .. "s",
        x = win.x + 24,
        y = win.y + 46,
        font_size = 0.34,
        text_color = { r = 0.8, g = 0.92, b = 1.0, a = 1 },
    })
    for i = 1, #candidates do
        local mapId = candidates[i]
        local count = tonumber(tally[mapId]) or 0
        local y = win.y + 82 + (i - 1) * 48
        local button = mimita.gui.button({
            id = "vote_" .. tostring(i),
            text = tostring(i) .. ". " .. tostring(mapId) ..
                "  [" .. tostring(count) .. " votes]",
            x = win.x + 24,
            y = y,
            w = win.w - 48,
            h = 40,
            color = { r = 0.16, g = 0.32, b = 0.52, a = 1 },
            font_size = 0.32,
        })
        if button.clicked then
            voteFor(i)
        end
    end
end)
