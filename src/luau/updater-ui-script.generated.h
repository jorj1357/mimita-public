#pragma once
// Generated from scripts/apps/update-settings.luau for packaged builds.
inline constexpr const char* kUpdaterUiScript = R"LUAU(
-- @context client
-- @state_schema 1
-- @capabilities app.navigate, app.register, gui.begin, gui.window, gui.label, gui.button, update.get_snapshot, update.set_preferences, update.request, update.ui_report
--
-- In-game updater status and settings presentation. The trusted launcher owns
-- checks, trust, downloads, staging, activation and rollback. This script only
-- reads the launcher snapshot and sends bounded preference/action requests.
-- The native update prompt remains the fallback if this script fails to load.

local APP = "update-settings"
local opened = false
local lastReportedPhase = ""

mimita.app.register({
  id = APP,
  title = "MiMITA Update & Settings",
  width = 620,
  height = 460,
  nav = true,
})

local function channel_label(channel)
  return channel == "unstable" and "Unstable" or "Stable"
end

local function report(phase, detail)
  if phase == lastReportedPhase then
    return
  end
  lastReportedPhase = phase
  mimita.update.ui_report(phase, detail or "")
end

local function state_text(snapshot)
  local state = snapshot.state or "idle"
  if state == "staging" or state == "downloading" then
    local pct = tonumber(snapshot.percent) or 0
    return "Downloading and verifying update (" .. tostring(pct) .. "%)"
  elseif state == "staged" then
    if snapshot.restart_behavior == "next_launch" then
      return "Update ready - installs automatically on next launch."
    elseif snapshot.restart_behavior == "auto_safe_menu" then
      return "Update ready - restarts automatically at a safe main menu."
    end
    return "Update ready - restart when safe (multiplayer and unsaved editing are protected)."
  elseif state == "available" then
    return "New " .. channel_label(snapshot.channel) .. " version available."
  elseif state == "offline" then
    return "Offline - the last working installation remains playable."
  elseif state == "failed" then
    return "Update failed: " .. tostring(snapshot.reason_code or "unknown") ..
      ". The current installation is unchanged."
  end
  return "Up to date."
end

mimita.on_tick(function()
  local snap = mimita.update.get_snapshot()
  if not snap then
    return
  end
  local shouldOpen = snap.ui_open == true or snap.prompt_active == true
  if not shouldOpen then
    if opened then
      opened = false
      mimita.app.navigate("")
      mimita.update.ui_report("closed", "no prompt")
      lastReportedPhase = "closed"
    end
    return
  end
  if not opened then
    opened = true
    mimita.app.navigate(APP)
  end

  mimita.gui.begin({ app = APP })
  local win = mimita.gui.window({
    id = "updateWindow",
    title = "MiMITA Update & Settings",
    x = 40, y = 40, w = 620, h = 460,
    color = { r = 0.04, g = 0.09, b = 0.12, a = 0.96 },
  })
  if win and win.closed then
    opened = false
    mimita.app.navigate("")
    mimita.update.request("close_ui")
    mimita.update.ui_report("closed", "close button")
    lastReportedPhase = "closed"
    return
  end

  mimita.gui.label({ id = "installed", x = 24, y = 70,
    text = "Installed: " .. tostring(snap.active_build_id or "none") ..
           "   Channel: " .. channel_label(snap.channel) })
  mimita.gui.label({ id = "status", x = 24, y = 104, text = state_text(snap) })
  if snap.candidate_build_id and #snap.candidate_build_id > 0 then
    mimita.gui.label({ id = "latest", x = 24, y = 136,
      text = "Latest/offered build: " .. tostring(snap.candidate_build_id) })
  end

  local next_channel = snap.channel == "unstable" and "stable" or "unstable"
  local channel_btn = mimita.gui.button({ id = "channelButton", x = 24, y = 184, w = 260, h = 38,
    text = next_channel == "unstable" and "Unstable (auto restart)" or "Switch to Stable" })
  if channel_btn and channel_btn.clicked then
    if next_channel == "unstable" then
      -- R-UPDATE-AUTO-01: selecting Unstable opts into safe automatic restart.
      mimita.update.set_preferences({ channel = next_channel, auto_download = true,
        restart_behavior = "auto_safe_menu" })
    else
      mimita.update.set_preferences({ channel = next_channel })
    end
  end

  local auto_btn = mimita.gui.button({ id = "autoDownloadButton", x = 300, y = 184, w = 296, h = 38,
    text = "Auto-download: " .. (snap.auto_download and "ON" or "OFF") })
  if auto_btn and auto_btn.clicked then
    mimita.update.set_preferences({ auto_download = not snap.auto_download })
  end

  local next_restart = snap.restart_behavior == "ask" and "next_launch"
    or (snap.restart_behavior == "next_launch" and "auto_safe_menu" or "ask")
  local restart_btn = mimita.gui.button({ id = "restartBehaviorButton", x = 24, y = 232, w = 572, h = 38,
    text = "Restart behavior: " .. string.upper(tostring(snap.restart_behavior)) .. " (click to change)" })
  if restart_btn and restart_btn.clicked then
    mimita.update.set_preferences({ restart_behavior = next_restart })
  end

  local check_btn = mimita.gui.button({ id = "checkNowButton", x = 24, y = 292, w = 180, h = 36,
    text = "Check now" })
  if check_btn and check_btn.clicked then
    mimita.update.request("check_now")
  end

  local promptState = snap.prompt_active and snap.state or nil
  if promptState == "available" or promptState == "failed" then
    local get_btn = mimita.gui.button({ id = "downloadButton", x = 216, y = 292, w = 190, h = 36,
      text = "Download update" })
    if get_btn and get_btn.clicked then
      mimita.update.request("accept")
    end
  elseif promptState == "staged" and snap.restart_behavior ~= "next_launch" then
    local restart_now = mimita.gui.button({ id = "restartNowButton", x = 216, y = 292, w = 190, h = 36,
      text = "Restart to update" })
    if restart_now and restart_now.clicked then
      mimita.update.request("restart_now")
    end
  end

  if promptState then
    local dismiss_btn = mimita.gui.button({ id = "dismissButton", x = 418, y = 292, w = 178, h = 36,
      text = "Dismiss this build" })
    if dismiss_btn and dismiss_btn.clicked then
      mimita.update.request("dismiss")
    end
  end

  if snap.ui_open == true then
    report("settings_opened", "channel=" .. tostring(snap.channel) .. ",state=" .. tostring(snap.state))
  else
    report("banner_shown", "channel=" .. tostring(snap.channel) .. ",state=" .. tostring(snap.state))
  end
end)

)LUAU";
