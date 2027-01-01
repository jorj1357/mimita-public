-- @context client
-- @state_schema 1
-- @capabilities app.register, game.map_vote_state, game.match_state, game.vote_map, gui.begin, gui.button, gui.draw_rect, gui.label, gui.panel, gui.window, input.key_down, input.key_pressed, log.event, log.info, ui.notify
-- Luau-authored TDM HUD, scoreboard, results and map-vote UI
-- (issue-734b62c71cd1 R-TDM-LUAU-HUD-01, issue-abf78ac324d9).
-- Reads read-only replicated game.match_state() and game.map_vote_state().
-- Widgets/input reuse LuauAppUi and votes reuse the server-authoritative vote owner.

local APP = "tdm-hud"
local HUD_TITLE = "TEAM DEATHMATCH"
local KEYS = { "1", "2", "3", "4", "5", "6", "7", "8" }
local MAX_ROWS = 10

local COLORS = {
    panel = { r = 0.035, g = 0.055, b = 0.10, a = 0.90 },
    window = { r = 0.04, g = 0.065, b = 0.12, a = 0.96 },
    red = { r = 1.0, g = 0.36, b = 0.32, a = 1.0 },
    blue = { r = 0.38, g = 0.62, b = 1.0, a = 1.0 },
    white = { r = 0.95, g = 0.97, b = 1.0, a = 1.0 },
    muted = { r = 0.68, g = 0.76, b = 0.88, a = 1.0 },
    yellow = { r = 1.0, g = 0.86, b = 0.30, a = 1.0 },
    dim = { r = 0.55, g = 0.60, b = 0.68, a = 1.0 },
    button = { r = 0.14, g = 0.30, b = 0.52, a = 1.0 },
}

local lastRevision = -1
local lastNotifiedSelected = nil
local currentVote = nil
local localTick = 0
local resultUntilTick = 0
local lastHudKey = ""
local lastScoreboardOpen = false
local lastResultsKey = ""

mimita.app.register({
    id = APP,
    title = "TDM HUD",
    width = 1920,
    height = 1080,
    nav = false,
})

local function asNumber(value, fallback)
    local number = tonumber(value)
    if number == nil or number ~= number then return fallback end
    return number
end

local function teamName(state, team)
    local names = state.team_names
    local name = names and names[team + 1]
    if name == nil or tostring(name) == "" then
        return team == 0 and "RED" or "BLUE"
    end
    return tostring(name)
end

local function teamColor(team)
    if team == 0 then return COLORS.red end
    if team == 1 then return COLORS.blue end
    return COLORS.muted
end

local function formatClock(seconds)
    local total = math.max(0, math.floor(seconds or 0))
    return string.format("%02d:%02d", math.floor(total / 60), total % 60)
end

local function phaseName(state)
    local phase = tostring(state.phase or "waiting")
    if phase == "active" then return "ACTIVE" end
    if phase == "countdown" then return "GET READY" end
    if phase == "go" then return "GO" end
    if phase == "intermission" then return "INTERMISSION" end
    if phase == "results" then return "RESULTS" end
    return string.upper(phase)
end

local function playerStateText(state)
    local value = asNumber(state, 0)
    if value == 0 then return "ALIVE" end
    if value == 1 then return "DEAD" end
    if value == 2 then return "RESPAWNING" end
    if value == 3 then return "SPECTATING" end
    if value == 4 then return "DOWNED" end
    return "UNKNOWN"
end

local function mapLabel(mapId)
    local text = tostring(mapId or "")
    local projectId = text:match("^project:(.+)$")
    if projectId then return "AUTHORED PROJECT: " .. projectId end
    return text
end

local function voteFor(index)
    local state = currentVote
    if not state or not state.active then return end
    local candidates = state.candidates or {}
    local mapId = candidates[index]
    if not mapId then return end
    local sent = mimita.game.vote_map(mapId)
    mimita.log.info("TDM map vote client request map=" .. tostring(mapId) ..
        " sent=" .. tostring(sent))
    mimita.log.event("tdm.vote.requested", {
        map = tostring(mapId),
        candidate_index = index,
        sent = sent == true,
    })
end

local function emitHudState(state, scoreboardOpen)
    local phase = tostring(state.phase or "waiting")
    local red = asNumber(state.red_score, 0)
    local blue = asNumber(state.blue_score, 0)
    local goal = asNumber(state.goal, 0)
    local round = asNumber(state.round, 0)
    local winner = asNumber(state.winner_team, -1)
    local localTeam = asNumber(state.local_team, -1)
    local players = state.players or {}
    local timerBucket = math.floor(asNumber(state.phase_timer_seconds, 0))
    local timeLeftBucket = math.floor(asNumber(state.time_left_seconds, 0))
    local key = table.concat({
        phase, red, blue, goal, round, winner,
        tostring(state.match_over == true), localTeam, #players,
        timerBucket, timeLeftBucket, tostring(scoreboardOpen), HUD_TITLE,
    }, "|")
    if key == lastHudKey then return end
    lastHudKey = key
    mimita.log.event("tdm.hud.state", {
        phase = phase,
        red_name = teamName(state, 0),
        blue_name = teamName(state, 1),
        red_score = red,
        blue_score = blue,
        goal = goal,
        time_limit_seconds = asNumber(state.time_limit_seconds, 0),
        time_left_seconds = math.floor(asNumber(state.time_left_seconds, 0)),
        phase_timer_seconds = asNumber(state.phase_timer_seconds, 0),
        round = round,
        winner_team = winner,
        match_over = state.match_over == true,
        local_team = localTeam,
        local_player_id = asNumber(state.local_player_id, 0),
        player_count = #players,
        scoreboard_open = scoreboardOpen,
        map = tostring(state.map or ""),
        server_tick = asNumber(state.server_tick, 0),
        match_start_tick = asNumber(state.match_start_tick, 0),
        countdown_seconds_left = asNumber(state.countdown_seconds_left, 0),
        go_visible = state.go_visible == true,
        title = HUD_TITLE,
    })
end

local function drawHud(state)
    local red = asNumber(state.red_score, 0)
    local blue = asNumber(state.blue_score, 0)
    local goal = asNumber(state.goal, 0)
    local round = asNumber(state.round, 0)
    local phase = tostring(state.phase or "waiting")
    local redName = teamName(state, 0)
    local blueName = teamName(state, 1)
    local localTeam = asNumber(state.local_team, -1)
    local localLabel = localTeam == 0 and redName or (localTeam == 1 and blueName or "SPECTATOR")
    local timerText = ""
    local phaseText = ""
    if phase == "active" then
        timerText = formatClock(asNumber(state.time_left_seconds, 0))
        phaseText = "ACTIVE  -  FIRST TO " .. tostring(goal)
    elseif phase == "countdown" then
        timerText = tostring(math.max(1, math.ceil(asNumber(state.countdown_seconds_left, 0))))
        phaseText = "GET READY  -  " .. timerText
    elseif phase == "go" then
        timerText = "GO!"
        phaseText = "GO!"
    elseif phase == "intermission" then
        timerText = tostring(math.max(0, math.ceil(asNumber(state.phase_timer_seconds, 0))))
        phaseText = "INTERMISSION  -  NEXT ROUND IN " .. timerText .. "s"
    else
        timerText = phaseName(state)
        phaseText = phaseName(state)
    end

    mimita.gui.draw_rect({ id = "tdm_hud_panel", x = 560, y = 10, w = 800, h = 144,
        color = COLORS.panel })
    mimita.gui.draw_rect({ id = "tdm_hud_red_bar", x = 560, y = 10, w = 22, h = 144,
        color = COLORS.red })
    mimita.gui.draw_rect({ id = "tdm_hud_blue_bar", x = 1338, y = 10, w = 22, h = 144,
        color = COLORS.blue })
    mimita.gui.label({ id = "tdm_hud_title", x = 600, y = 16, w = 720, h = 28,
        text = HUD_TITLE .. "  -  ROUND " .. tostring(round),
        font_size = 0.20, text_color = COLORS.muted })
    mimita.gui.label({ id = "tdm_hud_red_score", x = 600, y = 46, w = 260, h = 42,
        text = redName .. "  " .. tostring(red),
        font_size = 0.34, text_color = COLORS.red })
    mimita.gui.label({ id = "tdm_hud_timer", x = 900, y = 46, w = 140, h = 42,
        text = timerText, font_size = 0.32, text_color = COLORS.white })
    mimita.gui.label({ id = "tdm_hud_blue_score", x = 1050, y = 46, w = 260, h = 42,
        text = blueName .. "  " .. tostring(blue),
        font_size = 0.34, text_color = COLORS.blue })
    mimita.gui.label({ id = "tdm_hud_phase", x = 600, y = 94, w = 720, h = 28,
        text = phaseText, font_size = 0.20, text_color = COLORS.white })
    mimita.gui.label({ id = "tdm_hud_hint", x = 600, y = 124, w = 720, h = 22,
        text = "YOU: " .. localLabel .. "  |  TAB: SCOREBOARD  |  GOAL " .. tostring(goal),
        font_size = 0.16, text_color = COLORS.dim })

    local goVisible = state.go_visible == true or phase == "go"
    if phase == "countdown" then
        mimita.gui.draw_rect({ id = "tdm_countdown_panel", x = 840, y = 176, w = 240, h = 110,
            color = { r = 0.02, g = 0.03, b = 0.06, a = 0.72 } })
        mimita.gui.label({ id = "tdm_countdown_label", x = 940, y = 188, w = 80, h = 88,
            text = tostring(math.max(1, math.ceil(asNumber(state.countdown_seconds_left, 0)))),
            font_size = 0.66, text_color = COLORS.white })
    elseif goVisible then
        mimita.gui.draw_rect({ id = "tdm_countdown_panel", x = 840, y = 176, w = 240, h = 110,
            color = { r = 0.02, g = 0.03, b = 0.06, a = 0.72 } })
        mimita.gui.label({ id = "tdm_countdown_label", x = 898, y = 188, w = 140, h = 88,
            text = "GO!", font_size = 0.66, text_color = COLORS.yellow })
    end
end

local function drawResults(state)
    local red = asNumber(state.red_score, 0)
    local blue = asNumber(state.blue_score, 0)
    local goal = asNumber(state.goal, 0)
    local round = asNumber(state.round, 0)
    local winner = asNumber(state.winner_team, -1)
    local redName = teamName(state, 0)
    local blueName = teamName(state, 1)
    local winnerText = "STALEMATE"
    local winnerColor = COLORS.yellow
    if winner == 0 then
        winnerText = redName .. " WINS"
        winnerColor = COLORS.red
    elseif winner == 1 then
        winnerText = blueName .. " WINS"
        winnerColor = COLORS.blue
    end
    local remaining = math.max(0, math.ceil(asNumber(state.phase_timer_seconds, 0)))
    local resultsKey = table.concat({round, red, blue, winner, goal}, "|")
    if resultsKey ~= lastResultsKey then
        lastResultsKey = resultsKey
        mimita.log.event("tdm.results.shown", {
            round = round,
            red_score = red,
            blue_score = blue,
            goal = goal,
            winner_team = winner,
            winner_text = winnerText,
            match_over = state.match_over == true,
            remaining_seconds = remaining,
        })
    end

    mimita.gui.window({ id = "tdm_results_window", title = "TDM MATCH RESULTS",
        x = 430, y = 150, w = 1060, h = 570,
        draggable = false, resizable = false, color = COLORS.window })
    mimita.gui.draw_rect({ id = "tdm_results_accent", x = 460, y = 206, w = 1000, h = 4,
        color = winnerColor })
    mimita.gui.label({ id = "tdm_results_title", x = 720, y = 226, w = 500, h = 38,
        text = "ROUND " .. tostring(round) .. " COMPLETE",
        font_size = 0.28, text_color = COLORS.muted })
    mimita.gui.label({ id = "tdm_results_winner", x = 700, y = 278, w = 600, h = 74,
        text = winnerText, font_size = 0.58, text_color = winnerColor })
    mimita.gui.label({ id = "tdm_results_score", x = 650, y = 370, w = 700, h = 60,
        text = redName .. "  " .. tostring(red) .. "   -   " .. tostring(blue) .. "  " .. blueName,
        font_size = 0.46, text_color = COLORS.white })
    mimita.gui.label({ id = "tdm_results_goal", x = 760, y = 438, w = 500, h = 32,
        text = "GOAL " .. tostring(goal) .. "  |  ROUND " .. tostring(round),
        font_size = 0.20, text_color = COLORS.muted })
    mimita.gui.label({ id = "tdm_results_next", x = 720, y = 490, w = 600, h = 36,
        text = "NEXT ROUND IN " .. tostring(remaining) .. "s",
        font_size = 0.26, text_color = COLORS.white })
    mimita.gui.label({ id = "tdm_results_hint", x = 650, y = 550, w = 700, h = 28,
        text = "MAP VOTE OPENS DURING INTERMISSION  |  HOLD TAB FOR SCOREBOARD",
        font_size = 0.16, text_color = COLORS.dim })
end

local function drawScoreboard(state)
    local players = state.players or {}
    local reds = {}
    local blues = {}
    for i = 1, #players do
        local player = players[i]
        local team = asNumber(player.team, -1)
        if team == 0 then
            reds[#reds + 1] = player
        elseif team == 1 then
            blues[#blues + 1] = player
        end
    end
    local function byId(a, b)
        return asNumber(a.id, 0) < asNumber(b.id, 0)
    end
    table.sort(reds, byId)
    table.sort(blues, byId)
    local red = asNumber(state.red_score, 0)
    local blue = asNumber(state.blue_score, 0)
    local redName = teamName(state, 0)
    local blueName = teamName(state, 1)
    local round = asNumber(state.round, 0)
    local phase = tostring(state.phase or "")

    mimita.gui.window({ id = "tdm_scoreboard_window",
        title = "TDM SCOREBOARD (HOLD TAB)",
        x = 420, y = 80, w = 1080, h = 680,
        draggable = false, resizable = false, color = COLORS.window })
    mimita.gui.draw_rect({ id = "tdm_scoreboard_header_bg", x = 450, y = 146, w = 1020, h = 44,
        color = { r = 0.08, g = 0.12, b = 0.20, a = 0.95 } })
    mimita.gui.label({ id = "tdm_scoreboard_title", x = 466, y = 154, w = 990, h = 32,
        text = "ROUND " .. tostring(round) .. "  |  " .. redName .. " " .. tostring(red) ..
               "  -  " .. tostring(blue) .. " " .. blueName .. "  |  " .. phaseName(state),
        font_size = 0.22, text_color = COLORS.white })
    mimita.gui.label({ id = "tdm_scoreboard_red_header", x = 466, y = 204, w = 480, h = 32,
        text = redName .. "  (" .. tostring(#reds) .. ")",
        font_size = 0.24, text_color = COLORS.red })
    mimita.gui.label({ id = "tdm_scoreboard_blue_header", x = 980, y = 204, w = 480, h = 32,
        text = blueName .. "  (" .. tostring(#blues) .. ")",
        font_size = 0.24, text_color = COLORS.blue })

    local function rowText(index, player)
        local tag = ""
        if player.is_local == true then
            tag = "  [YOU]"
        elseif player.is_npc == true then
            tag = "  [BOT]"
        end
        return tostring(index) .. ".  " .. tostring(player.name or ("Actor " .. tostring(player.id))) ..
            tag .. "  -  " .. playerStateText(player.state)
    end
    local function rowColor(player)
        if player.is_local == true then return COLORS.yellow end
        if asNumber(player.state, 0) ~= 0 then return COLORS.dim end
        return asNumber(player.team, -1) == 0 and COLORS.red or COLORS.blue
    end
    for i = 1, math.min(#reds, MAX_ROWS) do
        local player = reds[i]
        mimita.gui.label({ id = "tdm_scoreboard_red_" .. tostring(player.id),
            x = 466, y = 248 + (i - 1) * 44, w = 490, h = 36,
            text = rowText(i, player), font_size = 0.20,
            text_color = rowColor(player) })
    end
    for i = 1, math.min(#blues, MAX_ROWS) do
        local player = blues[i]
        mimita.gui.label({ id = "tdm_scoreboard_blue_" .. tostring(player.id),
            x = 980, y = 248 + (i - 1) * 44, w = 490, h = 36,
            text = rowText(i, player), font_size = 0.20,
            text_color = rowColor(player) })
    end
    if #players == 0 then
        mimita.gui.label({ id = "tdm_scoreboard_empty", x = 720, y = 300, w = 500, h = 36,
            text = "WAITING FOR ROSTER...", font_size = 0.22, text_color = COLORS.dim })
    end
    mimita.gui.label({ id = "tdm_scoreboard_hint", x = 466, y = 700, w = 990, h = 28,
        text = "HOLD TAB TO VIEW  |  AUTOMATIC RELEASE RESTORES HUD",
        font_size = 0.16, text_color = COLORS.dim })
end

local function drawVoteResult(selected)
    if selected == "" then return end
    mimita.gui.window({ id = "tdm_vote_result_window", title = "NEXT MAP",
        x = 680, y = 196, w = 560, h = 112,
        draggable = false, resizable = false, color = COLORS.window })
    mimita.gui.label({ id = "tdm_vote_result_text", x = 704, y = 250, w = 520, h = 40,
        text = "NEXT MAP: " .. mapLabel(selected), font_size = 0.26,
        text_color = { r = 0.82, g = 0.95, b = 1.0, a = 1.0 } })
end

local function updateVoteState()
    local state = mimita.game.map_vote_state()
    if not state then return nil end
    currentVote = state
    local revision = asNumber(state.revision, 0)
    if revision ~= lastRevision then
        lastRevision = revision
        if state.active then
            local names = {}
            local candidates = state.candidates or {}
            for i = 1, #candidates do names[#names + 1] = mapLabel(candidates[i]) end
            mimita.log.info("TDM map vote active maps=" .. table.concat(names, ","))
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
    return state
end

local function drawVote(state)
    if state.active then
        local candidates = state.candidates or {}
        for i = 1, #candidates do
            local key = KEYS[i]
            if key and mimita.input.key_pressed(key) then voteFor(i) end
        end
        local tally = state.tally or {}
        local remaining = asNumber(state.remaining_seconds, 0)
        local height = 92 + #candidates * 46
        mimita.gui.window({ id = "tdm_vote_window", title = "VOTE NEXT MAP",
            x = 620, y = 300, w = 680, h = height,
            draggable = false, resizable = false, color = COLORS.window })
        mimita.gui.draw_rect({ id = "tdm_vote_bg", x = 644, y = 348, w = 632, h = height - 64,
            color = { r = 0.07, g = 0.10, b = 0.16, a = 0.92 } })
        mimita.gui.label({ id = "tdm_vote_timer", x = 660, y = 354, w = 600, h = 32,
            text = "PICK A MAP  -  " .. tostring(math.ceil(remaining)) .. "s",
            font_size = 0.22, text_color = COLORS.white })
        for i = 1, #candidates do
            local mapId = candidates[i]
            local count = asNumber(tally[mapId], 0)
            local button = mimita.gui.button({
                id = "tdm_vote_" .. tostring(i),
                text = tostring(i) .. ". " .. mapLabel(mapId) .. "  [" .. tostring(count) .. " votes]",
                x = 660, y = 390 + (i - 1) * 42, w = 600, h = 36,
                color = COLORS.button, font_size = 0.20,
            })
            if button and button.clicked then voteFor(i) end
        end
    elseif localTick < resultUntilTick then
        drawVoteResult(tostring(currentVote and currentVote.selected_map or ""))
    end
end

mimita.on_tick(function()
    localTick = localTick + 1
    local state = mimita.game.match_state()
    if not state or tostring(state.mode or "") ~= "tdm" then
        mimita.gui.begin({ app = APP })
        lastHudKey = ""
        lastResultsKey = ""
        return
    end
    local phase = tostring(state.phase or "waiting")
    local tabDown = mimita.input.key_down("tab") == true
    if tabDown ~= lastScoreboardOpen then
        lastScoreboardOpen = tabDown
        local players = state.players or {}
        mimita.log.event("tdm.scoreboard.toggled", {
            open = tabDown,
            row_count = #players,
            phase = phase,
            round = asNumber(state.round, 0),
        })
    end
    emitHudState(state, tabDown)

    mimita.gui.begin({ app = APP })
    if phase == "results" then
        drawResults(state)
    else
        lastResultsKey = ""
        drawHud(state)
    end
    local voteState = updateVoteState()
    if voteState then drawVote(voteState) end
    if tabDown then drawScoreboard(state) end
end)
