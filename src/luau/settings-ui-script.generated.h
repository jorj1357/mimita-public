#pragma once
// Generated from scripts/apps/settings.luau for packaged builds.
inline constexpr const char* kSettingsUiScript = R"LUAU(
-- @context client
-- @state_schema 1
-- @capabilities action.invoke, app.navigate, app.register, gui.begin, gui.button, gui.label, gui.panel, gui.slider, gui.text_input, gui.window, input.key_pressed, log.event, project.file_read, project.file_write, ui.close_settings, ui.get_scale, ui.get_typography, ui.set_scale, ui.set_typography, ui.settings_open, update.request, window.info, window.set_fullscreen, window.set_resolution
--
-- R-GUI-LUAU-SETTINGS-01: live-editable Luau Settings screen.
-- This file is the presentation and interaction owner for the Settings
-- screen (renderer/input/window/persistence stay in native host owners).
-- It reuses LuauAppUi shared widgets and the existing UiScale/UiTypography
-- owners, VideoSettings, and the registered terminal command surface.

local APP = "mimita-settings"
local BIND_FILE = "settings_binds.json"
local MAX_BINDS = 4
local FONT_FAMILIES = { "default", "droid-sans", "noto-serif-cjk" }

local bindLabel = ""
local bindCommand = ""
local status = "Live-editable Luau Settings"
local binds = nil

mimita.app.register({
  id = APP,
  title = "MiMITA Settings",
  width = 1440,
  height = 940,
  nav = true,
})

local function trim(text)
  return (string.gsub(text or "", "^%s*(.-)%s*$", "%1"))
end

local function split_command(text)
  local name, rest = string.match(text or "", "^%s*(%S+)%s*(.*)$")
  if not name then
    return nil, {}
  end
  local args = {}
  for token in string.gmatch(rest or "", "%S+") do
    table.insert(args, token)
  end
  return name, args
end

local function load_binds()
  local loaded = {
    { label = "Toggle Map Editor", command = "mapeditor", args = {} },
  }
  local raw = mimita.project.file_read(BIND_FILE)
  if raw and #raw > 0 then
    for line in string.gmatch(raw, "[^\r\n]+") do
      local label, cmd = string.match(line, "^([^|]+)|(.+)$")
      if label and cmd then
        local name, args = split_command(cmd)
        if name and #loaded < MAX_BINDS then
          table.insert(loaded, { label = trim(label), command = name, args = args })
        end
      end
    end
  end
  return loaded
end

local function save_binds()
  local lines = {}
  for _, bind in ipairs(binds) do
    local command = bind.command
    for _, arg in ipairs(bind.args or {}) do
      command = command .. " " .. arg
    end
    table.insert(lines, bind.label .. "|" .. command)
  end
  mimita.project.file_write(BIND_FILE, table.concat(lines, "\n") .. "\n")
end

local function close_settings()
  mimita.ui.close_settings()
end

mimita.on_tick(function()
  if not mimita.ui.settings_open() then
    return
  end
  if binds == nil then
    binds = load_binds()
  end
  if mimita.input.key_pressed("escape") then
    close_settings()
    return
  end

  local winInfo = mimita.window.info() or {}
  local uiScale = tonumber(mimita.ui.get_scale()) or 1.0
  local typo = mimita.ui.get_typography() or {}
  local textScale = tonumber(typo.text_scale) or 1.0
  local bodySize = tonumber(typo.body_size) or 16.0
  local smallSize = tonumber(typo.small_text_size) or 14.0
  local family = tostring(typo.font_family or "default")
  local fullscreen = winInfo.fullscreen == true
  local resIndex = tonumber(winInfo.resolution_index) or 3
  local resW = tonumber(winInfo.width) or 0
  local resH = tonumber(winInfo.height) or 0

  mimita.app.navigate(APP)
  mimita.gui.begin({ app = APP })
  local win = mimita.gui.window({
    id = "settings_window",
    title = "MiMITA Settings - Luau",
    x = 240, y = 70, w = 1440, h = 940,
    draggable = false, resizable = false,
    color = { r = 0.04, g = 0.07, b = 0.12, a = 0.97 },
  })
  if win and win.closed then
    close_settings()
    return
  end

  mimita.gui.label({ id = "settings_title", x = 280, y = 100, w = 900, h = 40,
    text = "SETTINGS - LUAU-AUTHORED LIVE UI", font_role = "heading",
    text_color = { r = 0.72, g = 0.9, b = 1.0, a = 1.0 } })
  local backBtn = mimita.gui.button({ id = "settings_back", x = 1420, y = 100, w = 220, h = 48,
    text = "SAVE & BACK" })
  if backBtn and backBtn.clicked then
    mimita.log.event("settings.closed", { source = "pointer_or_keyboard" })
    close_settings()
    return
  end

  -- VIDEO / window / resolution (same owner as native Settings: VideoSettings).
  mimita.gui.label({ id = "settings_video_heading", x = 280, y = 164, w = 500, h = 32,
    text = "VIDEO", font_role = "heading",
    text_color = { r = 0.65, g = 0.85, b = 1.0, a = 1.0 } })
  local fsBtn = mimita.gui.button({ id = "settings_fullscreen", x = 280, y = 204, w = 460, h = 48,
    text = "Fullscreen: " .. (fullscreen and "ON" or "OFF") .. " (click to toggle)" })
  if fsBtn and fsBtn.clicked then
    local ok = mimita.window.set_fullscreen(not fullscreen)
    mimita.log.event("settings.fullscreen.toggled", {
      requested = not fullscreen, applied = ok == true,
    })
    status = "Fullscreen toggle applied=" .. tostring(ok == true)
  end
  local resBtn = mimita.gui.button({ id = "settings_resolution", x = 780, y = 204, w = 620, h = 48,
    text = "Resolution: " .. tostring(resW) .. "x" .. tostring(resH) ..
           " (index " .. tostring(resIndex) .. "/4, click to cycle)" })
  if resBtn and resBtn.clicked then
    local nextIndex = (resIndex % 4) + 1
    local ok = mimita.window.set_resolution(nextIndex)
    mimita.log.event("settings.resolution.cycled", {
      index = nextIndex, applied = ok == true,
    })
    status = "Resolution index " .. tostring(nextIndex) .. " applied=" .. tostring(ok == true)
  end

  -- INTERFACE (same owners as native Settings: UiScale + UiTypography).
  mimita.gui.label({ id = "settings_interface_heading", x = 280, y = 276, w = 600, h = 32,
    text = "INTERFACE", font_role = "heading",
    text_color = { r = 0.65, g = 0.85, b = 1.0, a = 1.0 } })
  local uiSlider = mimita.gui.slider({ id = "settings_ui_scale", x = 280, y = 316, w = 700, h = 40,
    min = 0.5, max = 3.0, value = uiScale })
  if uiSlider and math.abs((tonumber(uiSlider.value) or uiScale) - uiScale) > 0.005 then
    local applied = tonumber(mimita.ui.set_scale(uiSlider.value)) or uiSlider.value
    mimita.log.event("settings.ui_scale.changed", { scale = applied })
    status = "UI scale " .. string.format("%.0f%%", applied * 100)
  end
  mimita.gui.label({ id = "settings_ui_scale_value", x = 1000, y = 322, w = 200, h = 30,
    text = string.format("UI %d%%", math.floor(uiScale * 100 + 0.5)) })

  local textSlider = mimita.gui.slider({ id = "settings_text_scale", x = 280, y = 374, w = 700, h = 40,
    min = 0.5, max = 3.0, value = textScale })
  if textSlider and math.abs((tonumber(textSlider.value) or textScale) - textScale) > 0.005 then
    local applied = tonumber(textSlider.value) or textScale
    mimita.ui.set_typography({ text_scale = applied })
    mimita.log.event("settings.text_scale.changed", { scale = applied })
    status = "Text scale " .. string.format("%.0f%%", applied * 100)
  end
  mimita.gui.label({ id = "settings_text_scale_value", x = 1000, y = 380, w = 200, h = 30,
    text = string.format("Text %d%%", math.floor(textScale * 100 + 0.5)) })

  local bodySlider = mimita.gui.slider({ id = "settings_body_size", x = 280, y = 432, w = 700, h = 40,
    min = 10, max = 48, value = bodySize })
  if bodySlider and math.abs((tonumber(bodySlider.value) or bodySize) - bodySize) > 0.05 then
    local applied = tonumber(bodySlider.value) or bodySize
    mimita.ui.set_typography({ body_size = applied })
    mimita.log.event("settings.body_size.changed", { size = applied })
    status = "Body text size " .. tostring(math.floor(applied + 0.5))
  end
  mimita.gui.label({ id = "settings_body_size_value", x = 1000, y = 438, w = 200, h = 30,
    text = "Body " .. tostring(math.floor(bodySize + 0.5)) .. "px" })

  local smallSlider = mimita.gui.slider({ id = "settings_small_size", x = 280, y = 490, w = 700, h = 40,
    min = 10, max = 32, value = smallSize })
  if smallSlider and math.abs((tonumber(smallSlider.value) or smallSize) - smallSize) > 0.05 then
    local applied = tonumber(smallSlider.value) or smallSize
    mimita.ui.set_typography({ small_size = applied })
    mimita.log.event("settings.small_size.changed", { size = applied })
    status = "Small text size " .. tostring(math.floor(applied + 0.5))
  end
  mimita.gui.label({ id = "settings_small_size_value", x = 1000, y = 496, w = 200, h = 30,
    text = "Small " .. tostring(math.floor(smallSize + 0.5)) .. "px" })

  local familyBtn = mimita.gui.button({ id = "settings_font_family", x = 280, y = 548, w = 620, h = 48,
    text = "Font family: " .. family .. " (click to switch)" })
  if familyBtn and familyBtn.clicked then
    local nextFamily = FONT_FAMILIES[1]
    for i = 1, #FONT_FAMILIES do
      if FONT_FAMILIES[i] == family then
        nextFamily = FONT_FAMILIES[(i % #FONT_FAMILIES) + 1]
        break
      end
    end
    local applied = mimita.ui.set_typography({ font_family = nextFamily })
    local ok = applied ~= nil
    mimita.log.event("settings.font_family.changed", {
      family = nextFamily, applied = ok,
    })
    status = "Font family " .. nextFamily .. " applied=" .. tostring(ok)
  end

  -- CUSTOM BINDS: author buttons in Luau / data and invoke shared actions.
  mimita.gui.label({ id = "settings_binds_heading", x = 280, y = 630, w = 900, h = 32,
    text = "CUSTOM BINDS - SHARED ACTIONS (same owner as terminal commands)",
    font_role = "heading", text_color = { r = 0.65, g = 0.85, b = 1.0, a = 1.0 } })
  for i, bind in ipairs(binds) do
    local by = 670 + (i - 1) * 52
    local b = mimita.gui.button({ id = "settings_bind_" .. tostring(i), x = 280, y = by, w = 440, h = 44,
      text = bind.label .. "  [" .. bind.command .. "]" })
    if b and b.clicked then
      local ok = mimita.action.invoke(bind.command, bind.args or {})
      mimita.log.event("settings.bind.invoked", {
        bind_index = i, bind_label = bind.label, command = bind.command,
        ok = ok == true,
      })
      status = "Invoked '" .. bind.label .. "' (" .. bind.command .. ") ok=" .. tostring(ok == true)
    end
  end

  local labelInput = mimita.gui.text_input({ id = "settings_bind_label", x = 740, y = 670, w = 640, h = 40,
    text = bindLabel, placeholder = "New button label" })
  if labelInput then
    bindLabel = tostring(labelInput.text or bindLabel)
  end
  local cmdInput = mimita.gui.text_input({ id = "settings_bind_command", x = 740, y = 722, w = 640, h = 40,
    text = bindCommand, placeholder = "Console command e.g. mapeditor 1" })
  if cmdInput then
    bindCommand = tostring(cmdInput.text or bindCommand)
  end
  local addBtn = mimita.gui.button({ id = "settings_bind_add", x = 740, y = 776, w = 320, h = 44,
    text = "ADD CUSTOM BIND" })
  if addBtn and addBtn.clicked then
    local label = trim(bindLabel)
    local command = trim(bindCommand)
    local name, args = split_command(command)
    if #label == 0 or not name then
      status = "Bind rejected: label and command are required"
      mimita.log.event("settings.bind.rejected", { reason = "empty_label_or_command" })
    elseif #binds >= MAX_BINDS then
      status = "Bind rejected: maximum " .. tostring(MAX_BINDS) .. " binds"
      mimita.log.event("settings.bind.rejected", { reason = "max_binds" })
    else
      table.insert(binds, { label = label, command = name, args = args })
      save_binds()
      mimita.log.event("settings.bind.added", {
        bind_label = label, command = name, arg_count = #args,
      })
      status = "Added bind '" .. label .. "' -> " .. command
      bindLabel = ""
      bindCommand = ""
    end
  end

  local updateBtn = mimita.gui.button({ id = "settings_update_open", x = 1080, y = 776, w = 300, h = 44,
    text = "UPDATE & RESTART SETTINGS" })
  if updateBtn and updateBtn.clicked then
    local ok = mimita.update.request("open_ui")
    mimita.log.event("settings.updater.opened", { ok = ok == true })
    status = "Opened Luau Update & Restart Settings"
  end

  mimita.gui.label({ id = "settings_status", x = 740, y = 838, w = 900, h = 34,
    text = status, wrap = true, font_role = "small",
    text_color = { r = 0.86, g = 0.92, b = 0.8, a = 1.0 } })
  mimita.gui.label({ id = "settings_hint", x = 280, y = 944, w = 1100, h = 34,
    text = "Live-edit this app's Luau script to change layout, labels, colors, font sizes or bind actions without rebuilding C++. Tab/arrows/Enter navigate; Escape closes.",
    wrap = true, font_role = "small",
    text_color = { r = 0.68, g = 0.74, b = 0.84, a = 1.0 } })
end)
)LUAU";
