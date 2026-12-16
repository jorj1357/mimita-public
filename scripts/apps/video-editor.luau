-- @context editor
-- @state_schema 1
-- @capabilities app.navigate, app.now_ms, app.register, creative.query, creative.redo, creative.submit, creative.undo, gui.begin, gui.button, gui.draw_rect, gui.drop_target, gui.label, gui.on_drop, gui.panel, gui.slider, gui.window, notification.show, project.file_read, video.editor, video.export, video.preview

-- C07 first playable video editor. Owned by the video editor slice; all
-- persistent edits go through C01 creative.submit operations (C04 timelines,
-- properties/keyframes, media imports, C08 audio ops and the C09 composition
-- object). The native Create -> Video entry point writes the session file
-- below before this script starts.

local APP = "video-editor"
local WINDOW_X = 40
local WINDOW_Y = 30
local WINDOW_W = 1840
local WINDOW_H = 1020
local TRACK_X = 300
local TRACK_W = 1510

local PROJECT_ID = "video-project"
local PROJECT_TITLE = "Video Project"
local recentReplays = {}

-- Session lines are tab-separated; split on literal tabs (Lua patterns do
-- not provide a %t class).
local function splitTabs(text)
  local fields = {}
  local start = 1
  while true do
    local pos = string.find(text, "\t", start, true)
    if not pos then
      fields[#fields + 1] = string.sub(text, start)
      break
    end
    fields[#fields + 1] = string.sub(text, start, pos - 1)
    start = pos + 1
  end
  return fields
end

local sessionText = mimita.project.file_read("video-editor-session.txt")
if type(sessionText) == "string" then
  for line in string.gmatch(sessionText, "[^\r\n]+") do
    local parts = splitTabs(line)
    local key = parts[1]
    if key == "project_id" and #parts >= 2 then
      PROJECT_ID = parts[2]
    elseif key == "title" and #parts >= 2 then
      PROJECT_TITLE = parts[2]
    elseif key == "replay" and #parts >= 2 and #parts[2] > 0 then
      recentReplays[#recentReplays + 1] = {
        path = parts[2],
        name = (parts[3] and #parts[3] > 0) and parts[3] or parts[2],
        total_ticks = tonumber(parts[4]) or 0,
        tick_rate = tonumber(parts[5]) or 60,
      }
    end
  end
end

local opSequence = 0
local lastAction = "ready"
local lastError = ""
local queryFound = false
local projectRevision = 0
local projectHash = ""
local cachedState = {}
local timelineClips = {}
local timelineMarkers = {}
local audioClipsState = {}
local audioAssetsState = {}
local objects = {}
local properties = {}
local initialized = false
local setupComplete = false

local playheadUs = 0
local playing = false
local playAccumulator = 0
local totalDurationUs = 10000000
local selectedClipId = ""
local selectedAudioClipId = ""
local selectedReplay = nil
local cameraCreated = false
local cameraFov = 70
local cameraKeyframeCount = 0
local markerCounter = 0
local previewInfo = { ok = false }
local exportStatus = nil
local exportStarted = false
local exportFinished = false
local exportSuccess = false
local exportPath = ""
local tickCounter = 0
local lastSyncLayersSig = nil
local lastSyncAudioSig = nil
local pendingWavDrop = ""

local function nextOpId(prefix)
  opSequence = opSequence + 1
  return prefix .. "-" .. tostring(math.floor(mimita.app.now_ms())) .. "-" .. tostring(opSequence)
end

local function recordRejected(opType, reason, reasonCode, targetId, targetProp)
  lastError = tostring(reason or "rejected")
  lastAction = "rejected:" .. tostring(opType) .. ":" .. lastError
  mimita.video.editor({
    action = "edit_rejected",
    project_id = PROJECT_ID,
    operation = tostring(opType or ""),
    target = tostring(targetId or ""),
    property = tostring(targetProp or ""),
    reason = lastError,
    reason_code = tostring(reasonCode or ""),
  })
end

local function submit(op)
  if type(op) ~= "table" then
    return nil
  end
  op.project_id = op.project_id or PROJECT_ID
  op.branch_id = op.branch_id or "main"
  op.author = op.author or "local"
  op.client_id = op.client_id or "lua-video-editor"
  op.session_id = op.session_id or "video-editor"
  if not op.operation_id or op.operation_id == "" then
    op.operation_id = nextOpId(op.operation_type or "op")
  end
  if op.target_object_id == nil then op.target_object_id = "" end
  if op.target_property == nil then op.target_property = "" end
  local result = mimita.creative.submit(op)
  if not (result and result.accepted) then
    recordRejected(
      op.operation_type,
      result and result.reason or "rejected",
      result and result.reason_code or "",
      op.target_object_id,
      op.target_property
    )
    return result
  end
  lastError = ""
  return result
end

local function submitArgs(opType, targetId, args)
  return submit({
    operation_type = opType,
    target_object_id = targetId or "",
    args = args or {},
  })
end

local function refreshState()
  local q = mimita.creative.query({ project_id = PROJECT_ID, branch_id = "main" })
  queryFound = (q and q.found) or false
  if not queryFound then
    cachedState = {}
    timelineClips = {}
    timelineMarkers = {}
    audioClipsState = {}
    audioAssetsState = {}
    objects = {}
    properties = {}
    return
  end
  projectRevision = tonumber(q.revision) or 0
  projectHash = tostring(q.content_hash or "")
  cachedState = (q and q.state) or {}
  objects = cachedState.objects or {}
  properties = cachedState.properties or {}
  audioClipsState = (cachedState.audio and cachedState.audio.clips) or {}
  audioAssetsState = (cachedState.audio and cachedState.audio.assets) or {}
  timelineClips = {}
  timelineMarkers = {}
  local tl = cachedState.timelines and cachedState.timelines["main"] or nil
  if type(tl) == "table" then
    if type(tl.markers) == "table" then
      for _, marker in ipairs(tl.markers) do
        timelineMarkers[#timelineMarkers + 1] = marker
      end
    end
    if type(tl.tracks) == "table" then
      for _, track in ipairs(tl.tracks) do
        if type(track.clips) == "table" then
          for _, clip in ipairs(track.clips) do
            timelineClips[#timelineClips + 1] = {
              id = clip.id,
              track_id = clip.track_id,
              kind = track.kind or "video",
              source_start_us = tonumber(clip.source_start_us) or 0,
              source_end_us = tonumber(clip.source_end_us) or 0,
              timeline_start_us = tonumber(clip.timeline_start_us) or 0,
              timeline_end_us = tonumber(clip.timeline_end_us) or 0,
            }
          end
        end
      end
    end
  end
  selectedClipId = ""
  local bestEnd = 0
  for _, clip in ipairs(timelineClips) do
    if clip.kind == "video" then
      if selectedClipId == "" then selectedClipId = clip.id end
      if clip.timeline_end_us > bestEnd then bestEnd = clip.timeline_end_us end
    end
  end
  selectedAudioClipId = ""
  for _, clip in ipairs(timelineClips) do
    if clip.kind == "audio" and selectedAudioClipId == "" then
      selectedAudioClipId = clip.id
    end
  end
  for _, entry in pairs(properties) do
    if type(entry) == "table" and entry.target_id == "camera-main" and entry.property == "fov" then
      cameraCreated = true
      cameraKeyframeCount = type(entry.keyframes) == "table" and #entry.keyframes or 0
    end
  end
  if bestEnd > 0 then
    totalDurationUs = bestEnd
  elseif totalDurationUs <= 0 then
    totalDurationUs = 10000000
  end
end

local function hasTrack(trackId)
  local tl = cachedState.timelines and cachedState.timelines["main"] or nil
  if type(tl) ~= "table" or type(tl.tracks) ~= "table" then return false end
  for _, track in ipairs(tl.tracks) do
    if track.id == trackId then return true end
  end
  return false
end

local function findTimelineClip(clipId)
  for _, clip in ipairs(timelineClips) do
    if clip.id == clipId then return clip end
  end
  return nil
end

local function firstVideoClip()
  for _, clip in ipairs(timelineClips) do
    if clip.kind == "video" then return clip end
  end
  return nil
end

local function evaluatePropertyAt(targetId, prop, timeUs)
  local key = targetId .. "/" .. prop
  local entry = properties[key]
  if type(entry) ~= "table" or type(entry.keyframes) ~= "table" or #entry.keyframes == 0 then
    return nil
  end
  local frames = entry.keyframes
  local before = nil
  local after = nil
  for _, frame in ipairs(frames) do
    local t = tonumber(frame.time_us) or 0
    if t <= timeUs then before = frame else if after == nil then after = frame end end
  end
  if before == nil then return before end
  local value = before.value
  if type(value) ~= "number" then return value end
  if after == nil then return value end
  local t0 = tonumber(before.time_us) or 0
  local t1 = tonumber(after.time_us) or t0
  if t1 <= t0 or (before.interpolation or "linear") == "constant" then return value end
  local span = t1 - t0
  local alpha = (timeUs - t0) / span
  if alpha < 0 then alpha = 0 end
  if alpha > 1 then alpha = 1 end
  local nextValue = after.value
  if type(nextValue) ~= "number" then return value end
  return value + (nextValue - value) * alpha
end

local function layersSignature(layers)
  local parts = {}
  for _, layer in ipairs(layers or {}) do
    parts[#parts + 1] = table.concat({
      tostring(layer.id), tostring(layer.kind), tostring(layer.start_us or 0),
      tostring(layer.end_us or 0), tostring(layer.source_path or ""),
      tostring(layer.source_start_us or 0), tostring(layer.text or ""),
    }, ":")
  end
  return table.concat(parts, "|")
end

local function audioSignature(audio)
  local parts = {}
  for _, layer in ipairs(audio or {}) do
    parts[#parts + 1] = table.concat({
      tostring(layer.id), tostring(layer.asset_id or ""), tostring(layer.path or ""),
      tostring(layer.start_us or 0), tostring(layer.source_start_us or 0),
      tostring(layer.duration_us or 0), tostring(layer.volume or 1),
      tostring(layer.fade_in_us or 0), tostring(layer.fade_out_us or 0),
    }, ":")
  end
  return table.concat(parts, "|")
end

local function buildComposition()
  local layers = {}
  local audio = {}
  local maxVideoEnd = 0
  local maxAnyEnd = 0
  local z = 0
  local cameraLayerAssigned = false
  for _, clip in ipairs(timelineClips) do
    if clip.kind ~= "audio" then
      local obj = objects[clip.id]
      local props = (obj and obj.properties) or {}
      local sourceId = tostring(props.source_id or "")
      local path = tostring(props.source_path or props.path or "")
      if path == "" and sourceId ~= "" then
        local asset = cachedState.assets and cachedState.assets[sourceId] or nil
        if type(asset) == "table" and type(asset.path) == "string" then
          path = asset.path
        end
      end
      if clip.kind == "text" then
        layers[#layers + 1] = {
          id = clip.id,
          kind = "text",
          z_order = z,
          start_us = clip.timeline_start_us,
          end_us = clip.timeline_end_us,
          rect = { x = 0.08, y = 0.08, w = 0.84, h = 0.12 },
          color = { r = 1.0, g = 1.0, b = 1.0, a = 1.0 },
          text = tostring(props.title or "MiMITA"),
          font_size = 32.0,
        }
      else
        local layerId = clip.id
        if not cameraLayerAssigned then
          -- C09 evaluates replay-layer FOV from state.properties[layer.id + "/fov"].
          -- The first slice has one independent camera track named camera-main;
          -- bind the primary replay layer to it so preview/export share the exact
          -- C04 camera keyframes.
          layerId = "camera-main"
          cameraLayerAssigned = true
        end
        layers[#layers + 1] = {
          id = layerId,
          kind = "replay",
          z_order = z,
          start_us = clip.timeline_start_us,
          end_us = clip.timeline_end_us,
          rect = { x = 0.0, y = 0.0, w = 1.0, h = 1.0 },
          source_path = path,
          asset_id = sourceId,
          fov = 70.0,
          source_start_us = clip.source_start_us,
          speed = "1",
        }
      end
      z = z + 1
      if clip.kind == "video" and clip.timeline_end_us > maxVideoEnd then
        maxVideoEnd = clip.timeline_end_us
      end
      if clip.timeline_end_us > maxAnyEnd then maxAnyEnd = clip.timeline_end_us end
    end
  end
  for _, clip in ipairs(timelineClips) do
    if clip.kind == "audio" then
      local meta = audioClipsState[clip.id] or {}
      local assetId = tostring(meta.asset_id or "")
      local asset = audioAssetsState[assetId]
      local path = type(asset) == "table" and tostring(asset.path or "") or ""
      audio[#audio + 1] = {
        id = clip.id,
        asset_id = assetId,
        path = path,
        start_us = clip.timeline_start_us,
        source_start_us = clip.source_start_us,
        duration_us = clip.timeline_end_us - clip.timeline_start_us,
        volume = tonumber(meta.volume) or 1.0,
        fade_in_us = tonumber(meta.fade_in_us) or 0,
        fade_out_us = tonumber(meta.fade_out_us) or 0,
        speed = "1",
      }
      if clip.timeline_end_us > maxAnyEnd then maxAnyEnd = clip.timeline_end_us end
    end
  end
  local durationUs = maxVideoEnd
  if durationUs <= 0 then durationUs = maxAnyEnd end
  if durationUs <= 0 then durationUs = 10000000 end
  totalDurationUs = durationUs
  return {
    width = 1920,
    height = 1080,
    fps = "60",
    duration_us = durationUs,
    background = { r = 0.02, g = 0.03, b = 0.05, a = 1.0 },
    layers = layers,
    audio = audio,
  }
end

local function syncComposition()
  if not queryFound then return end
  local comp = buildComposition()
  if #comp.layers == 0 then return end
  local layersSig = layersSignature(comp.layers)
  local audioSig = audioSignature(comp.audio)
  local existing = objects["c09_composition"]
  if type(existing) ~= "table" or existing.deleted then
    local initial = {
      width = comp.width,
      height = comp.height,
      fps = comp.fps,
      duration_us = comp.duration_us,
      background = comp.background,
      layers = comp.layers,
    }
    if #comp.audio > 0 then initial.audio = comp.audio end
    local result = submitArgs("create", "c09_composition", {
      object_type = "c09_composition",
      properties = initial,
    })
    if result and result.accepted then
      lastSyncLayersSig = layersSig
      lastSyncAudioSig = audioSig
    end
    refreshState()
    return
  end
  local props = existing.properties or {}
  if lastSyncLayersSig == nil then
    lastSyncLayersSig = layersSignature(props.layers or {})
  end
  if lastSyncAudioSig == nil then
    lastSyncAudioSig = audioSignature(props.audio or {})
  end
  if tonumber(props.width) ~= comp.width then
    submit({ operation_type = "set", target_object_id = "c09_composition",
      target_property = "width", args = { value = comp.width } })
  end
  if tonumber(props.height) ~= comp.height then
    submit({ operation_type = "set", target_object_id = "c09_composition",
      target_property = "height", args = { value = comp.height } })
  end
  if tostring(props.fps or "60") ~= comp.fps then
    submit({ operation_type = "set", target_object_id = "c09_composition",
      target_property = "fps", args = { value = comp.fps } })
  end
  if tonumber(props.duration_us or 0) ~= comp.duration_us then
    submit({ operation_type = "set", target_object_id = "c09_composition",
      target_property = "duration_us", args = { value = comp.duration_us } })
  end
  if lastSyncLayersSig ~= layersSig then
    local result = submit({ operation_type = "set", target_object_id = "c09_composition",
      target_property = "layers", args = { value = comp.layers } })
    if result and result.accepted then lastSyncLayersSig = layersSig end
  end
  if lastSyncAudioSig ~= audioSig and #comp.audio > 0 then
    local result = submit({ operation_type = "set", target_object_id = "c09_composition",
      target_property = "audio", args = { value = comp.audio } })
    if result and result.accepted then lastSyncAudioSig = audioSig end
  end
  refreshState()
end

local function refreshPreview()
  local result = mimita.video.preview({
    action = "seek",
    project_id = PROJECT_ID,
    timeline_us = math.floor(playheadUs),
    fps = 60,
    track_id = "video",
  })
  previewInfo = type(result) == "table" and result or { ok = false }
  if previewInfo.camera_fov then
    cameraFov = tonumber(previewInfo.camera_fov) or cameraFov
  end
  if previewInfo.camera_keyframes then
    cameraKeyframeCount = tonumber(previewInfo.camera_keyframes) or cameraKeyframeCount
  end
  return previewInfo
end

local function ensureProjectSetup()
  refreshState()
  if not queryFound then
    lastError = "video project not found: " .. PROJECT_ID
    lastAction = "error:" .. lastError
    return
  end
  if not (cachedState.timelines and cachedState.timelines["main"]) then
    submitArgs("timeline.create", "", { timeline_id = "main" })
  end
  if not hasTrack("video") then
    submitArgs("timeline.track", "", { timeline_id = "main", track_id = "video", kind = "video" })
  end
  if not hasTrack("audio") then
    submitArgs("timeline.track", "", { timeline_id = "main", track_id = "audio", kind = "audio" })
  end
  setupComplete = true
  refreshState()
  syncComposition()
  refreshPreview()
end

local function importReplay(index)
  local entry = recentReplays[index]
  if not entry then
    lastAction = "no-replay-selected"
    return
  end
  if firstVideoClip() ~= nil then
    lastAction = "replay-already-imported"
    return
  end
  if entry.total_ticks <= 0 then
    lastAction = "invalid-replay-ticks"
    return
  end
  local clipId = "clip1"
  local sourceId = "source1"
  local result = submit({
    operation_type = "import",
    target_object_id = clipId,
    args = {
      clip_id = clipId,
      source_id = sourceId,
      track_id = "video",
      path = entry.path,
      source_in_tick = 0,
      source_out_tick = entry.total_ticks,
      start_us = 0,
    },
  })
  if not (result and result.accepted) then
    lastAction = "import-failed:" .. tostring(lastError)
    return
  end
  local rate = entry.tick_rate > 0 and entry.tick_rate or 60
  local durationUs = math.floor((entry.total_ticks * 1000000 + math.floor(rate / 2)) / rate)
  local tlResult = submitArgs("timeline.clip", clipId, {
    timeline_id = "main",
    track_id = "video",
    clip_id = clipId,
    action = "add",
    source_start_us = 0,
    source_end_us = durationUs,
    timeline_start_us = 0,
    timeline_end_us = durationUs,
  })
  if not (tlResult and tlResult.accepted) then
    lastAction = "timeline-clip-failed:" .. tostring(lastError)
    return
  end
  selectedReplay = entry
  selectedClipId = clipId
  totalDurationUs = durationUs
  refreshState()
  syncComposition()
  refreshPreview()
  lastAction = "imported:" .. entry.name
  mimita.notification.show({
    title = "MEDIA IMPORTED",
    message = entry.name .. " (" .. string.format("%.2f", durationUs / 1000000) .. "s)",
    duration_seconds = 2.5,
  })
end

local function importWav(path)
  if type(path) ~= "string" or #path == 0 then
    lastAction = "wav-path-empty"
    return
  end
  local lower = string.lower(path)
  if string.sub(lower, -4) ~= ".wav" then
    lastAction = "unsupported-audio-drop"
    return
  end
  local assetId = "music1"
  local clipId = "audio1"
  local result = submit({
    operation_type = "audio.import",
    target_object_id = assetId,
    args = { asset_id = assetId, path = path },
  })
  if not (result and result.accepted) then
    lastAction = "audio-import-failed:" .. tostring(lastError)
    return
  end
  refreshState()
  local asset = audioAssetsState[assetId]
  local durationUs = asset and tonumber(asset.duration_us) or 0
  if durationUs <= 0 then
    durationUs = 1000000
  end
  local clipResult = submit({
    operation_type = "audio.clip",
    target_object_id = clipId,
    args = {
      action = "add",
      timeline_id = "main",
      clip_id = clipId,
      asset_id = assetId,
      track_id = "audio",
      source_start_us = 0,
      source_end_us = durationUs,
      timeline_start_us = 0,
      volume = 1.0,
      fade_in_us = 0,
      fade_out_us = 0,
    },
  })
  if not (clipResult and clipResult.accepted) then
    lastAction = "audio-clip-failed:" .. tostring(lastError)
    return
  end
  selectedAudioClipId = clipId
  refreshState()
  syncComposition()
  refreshPreview()
  lastAction = "imported-wav:" .. string.format("%.2f", durationUs / 1000000) .. "s"
  mimita.notification.show({
    title = "MUSIC IMPORTED",
    message = path,
    duration_seconds = 2.5,
  })
end

local function setClipRange(clip, newSourceStart, newSourceEnd, newTimelineStart, newTimelineEnd)
  if newSourceEnd <= newSourceStart or newTimelineEnd <= newTimelineStart then
    lastAction = "trim-rejected:empty-range"
    return false
  end
  local deleteResult = submitArgs("timeline.clip", clip.id, {
    timeline_id = "main",
    clip_id = clip.id,
    action = "delete",
  })
  if not (deleteResult and deleteResult.accepted) then
    lastAction = "trim-delete-failed:" .. tostring(lastError)
    return false
  end
  local addResult = submitArgs("timeline.clip", clip.id, {
    timeline_id = "main",
    track_id = clip.track_id,
    clip_id = clip.id,
    action = "add",
    source_start_us = newSourceStart,
    source_end_us = newSourceEnd,
    timeline_start_us = newTimelineStart,
    timeline_end_us = newTimelineEnd,
  })
  if not (addResult and addResult.accepted) then
    lastAction = "trim-add-failed:" .. tostring(lastError)
    return false
  end
  local rate = (selectedReplay and selectedReplay.tick_rate) or 60
  local totalTicks = (selectedReplay and selectedReplay.total_ticks) or 0
  if totalTicks > 0 then
    local inTick = math.floor((newSourceStart * rate + 500000) / 1000000)
    local outTick = math.floor((newSourceEnd * rate + 500000) / 1000000)
    if inTick < 0 then inTick = 0 end
    if outTick > totalTicks then outTick = totalTicks end
    local obj = objects[clip.id]
    local current = (obj and obj.properties) or {}
    local updates = {
      { "source_in_tick", inTick },
      { "source_out_tick", outTick },
      { "start_us", newTimelineStart },
      { "duration_us", newTimelineEnd - newTimelineStart },
    }
    for _, update in ipairs(updates) do
      if tonumber(current[update[1]]) ~= update[2] then
        submit({
          operation_type = "set",
          target_object_id = clip.id,
          target_property = update[1],
          args = { value = update[2] },
        })
      end
    end
  end
  return true
end

local function trimStartAtPlayhead()
  local clip = firstVideoClip()
  if not clip then
    lastAction = "no-clip-to-trim"
    return
  end
  if playheadUs <= clip.timeline_start_us or playheadUs >= clip.timeline_end_us then
    lastAction = "playhead-outside-clip"
    return
  end
  local delta = playheadUs - clip.timeline_start_us
  local newSourceStart = clip.source_start_us + delta
  local newTimelineEnd = clip.timeline_end_us - delta
  if setClipRange(clip, newSourceStart, clip.source_end_us, clip.timeline_start_us, newTimelineEnd) then
    refreshState()
    syncComposition()
    refreshPreview()
    lastAction = "trimmed-start"
  end
end

local function trimEndAtPlayhead()
  local clip = firstVideoClip()
  if not clip then
    lastAction = "no-clip-to-trim"
    return
  end
  if playheadUs <= clip.timeline_start_us or playheadUs >= clip.timeline_end_us then
    lastAction = "playhead-outside-clip"
    return
  end
  local offset = playheadUs - clip.timeline_start_us
  local newSourceEnd = clip.source_start_us + offset
  if setClipRange(clip, clip.source_start_us, newSourceEnd, clip.timeline_start_us, playheadUs) then
    refreshState()
    syncComposition()
    refreshPreview()
    lastAction = "trimmed-end"
  end
end

local function moveClip(deltaSeconds)
  local clip = firstVideoClip()
  if not clip then
    lastAction = "no-clip-to-move"
    return
  end
  local deltaUs = math.floor(deltaSeconds * 1000000)
  local newStart = clip.timeline_start_us + deltaUs
  if newStart < 0 then newStart = 0 end
  if newStart == clip.timeline_start_us then
    lastAction = "move-clamped"
    return
  end
  -- Use the C04 timeline.clip move action so the owner emits the canonical
  -- creative.timeline.clip.moved event and keeps track ordering/overlap rules.
  local moveResult = submitArgs("timeline.clip", clip.id, {
    timeline_id = "main",
    clip_id = clip.id,
    action = "move",
    new_timeline_start_us = newStart,
  })
  if not (moveResult and moveResult.accepted) then
    lastAction = "move-failed:" .. tostring(lastError)
    return
  end
  local duration = clip.timeline_end_us - clip.timeline_start_us
  local obj = objects[clip.id]
  local current = (obj and obj.properties) or {}
  if tonumber(current.start_us) ~= newStart then
    submit({
      operation_type = "set",
      target_object_id = clip.id,
      target_property = "start_us",
      args = { value = newStart },
    })
  end
  if tonumber(current.duration_us) ~= duration then
    submit({
      operation_type = "set",
      target_object_id = clip.id,
      target_property = "duration_us",
      args = { value = duration },
    })
  end
  refreshState()
  syncComposition()
  refreshPreview()
  lastAction = "moved-clip"
end

local function addMarker()
  local id = "marker" .. tostring(markerCounter + 1)
  local result = submitArgs("timeline.marker", "", {
    timeline_id = "main",
    marker_id = id,
    action = "create",
    time_us = math.floor(playheadUs),
    label = "marker-" .. tostring(markerCounter + 1),
  })
  if result and result.accepted then
    markerCounter = markerCounter + 1
    refreshState()
    lastAction = "marker-added:" .. id
  else
    lastAction = "marker-failed:" .. tostring(lastError)
  end
end

local function ensureCameraProperty(targetId, property, propType, value, interpolation)
  local key = targetId .. "/" .. property
  if type(properties[key]) ~= "table" then
    submit({
      operation_type = "property.define",
      target_object_id = targetId,
      target_property = property,
      args = { type = propType },
    })
  end
  refreshState()
  local track = properties[targetId .. "/" .. property]
  local hasKey = false
  if type(track) == "table" and type(track.keyframes) == "table" then
    for _, frame in ipairs(track.keyframes) do
      if tonumber(frame.time_us) == 0 then hasKey = true end
    end
  end
  if not hasKey and value ~= nil then
    local result = submit({
      operation_type = "property.keyframe",
      target_object_id = targetId,
      target_property = property,
      args = {
        action = "insert",
        keyframe_id = property .. "-0",
        time_us = 0,
        value = value,
        interpolation = interpolation or "linear",
      },
    })
    if result and result.accepted then
      mimita.video.editor({
        action = "camera_keyframed",
        project_id = PROJECT_ID,
        target_id = targetId,
        property = property,
        time_us = 0,
        value = value,
        interpolation = interpolation or "linear",
      })
    end
  end
end

local function createCamera()
  ensureCameraProperty("camera-main", "transform.position", "position", { 0, 2, 6 }, "linear")
  ensureCameraProperty("camera-main", "transform.rotation", "rotation", { 0, 0, 0, 1 }, "quaternion_slerp")
  ensureCameraProperty("camera-main", "fov", "scalar", 70, "linear")
  refreshState()
  cameraCreated = true
  refreshPreview()
  lastAction = "camera-created"
end

local function adjustCameraFov(delta)
  if not cameraCreated then
    createCamera()
  end
  refreshState()
  local timeUs = math.floor(playheadUs)
  local current = evaluatePropertyAt("camera-main", "fov", timeUs)
  if type(current) ~= "number" then current = cameraFov end
  local newValue = current + delta
  if newValue < 10 then newValue = 10 end
  if newValue > 170 then newValue = 170 end
  local hasAtTime = false
  local track = properties["camera-main/fov"]
  if type(track) == "table" and type(track.keyframes) == "table" then
    for _, frame in ipairs(track.keyframes) do
      if tonumber(frame.time_us) == timeUs then hasAtTime = true end
    end
  end
  local result = submit({
    operation_type = "property.keyframe",
    target_object_id = "camera-main",
    target_property = "fov",
    args = {
      action = hasAtTime and "update" or "insert",
      keyframe_id = "fov-" .. tostring(timeUs),
      time_us = timeUs,
      value = newValue,
      interpolation = "linear",
    },
  })
  if result and result.accepted then
    cameraFov = newValue
    mimita.video.editor({
      action = "camera_keyframed",
      project_id = PROJECT_ID,
      target_id = "camera-main",
      property = "fov",
      time_us = timeUs,
      value = newValue,
      interpolation = "linear",
    })
    refreshState()
    refreshPreview()
    lastAction = "camera-fov:" .. string.format("%.1f", newValue) .. "@" .. string.format("%.2f", timeUs / 1000000) .. "s"
  end
end

local function explicitSave()
  local result = mimita.video.editor({ action = "save", project_id = PROJECT_ID })
  refreshState()
  if result and result.ok then
    lastAction = "saved:r" .. tostring(result.revision or projectRevision)
    mimita.notification.show({
      title = "PROJECT SAVED",
      message = PROJECT_TITLE .. " rev " .. tostring(result.revision or projectRevision),
      duration_seconds = 2.0,
    })
  else
    lastAction = "save-failed:" .. tostring(result and result.error or "unknown")
  end
end

local function reopenProject()
  local result = mimita.video.editor({ action = "reopen", project_id = PROJECT_ID })
  if result and result.ok then
    playing = false
    refreshState()
    refreshPreview()
    lastAction = "reopened:r" .. tostring(result.revision or projectRevision)
    mimita.notification.show({
      title = "PROJECT REOPENED",
      message = PROJECT_TITLE .. " rev " .. tostring(result.revision or projectRevision),
      duration_seconds = 2.0,
    })
  else
    lastAction = "reopen-failed:" .. tostring(result and result.error or "unknown")
  end
end

local function startExport()
  syncComposition()
  local result = mimita.video.export({
    action = "start",
    project_id = PROJECT_ID,
    width = 1920,
    height = 1080,
    fps = "60",
    container = "mp4",
    crf = 18,
    include_audio = true,
  })
  if result and result.ok then
    exportStarted = true
    exportFinished = false
    exportSuccess = false
    exportPath = ""
    exportStatus = result
    lastAction = "export-started:" .. tostring(result.job_id or "")
  else
    lastAction = "export-failed:" .. tostring(result and result.error or "unknown")
  end
end

local function renderPreviewPng()
  syncComposition()
  local result = mimita.video.export({
    action = "preview",
    project_id = PROJECT_ID,
    timeline_us = math.floor(playheadUs),
    width = 1920,
    height = 1080,
  })
  if result and result.ok then
    lastAction = "preview-rendered:" .. tostring(result.path or "")
  else
    lastAction = "preview-failed:" .. tostring(result and result.error or "unknown")
  end
end

local function openExportOutput()
  local result = mimita.video.export({
    action = "open_output",
    project_id = PROJECT_ID,
    mode = "folder",
    dry_run = false,
  })
  if result and result.ok then
    lastAction = "opened-output:" .. tostring(result.path or "")
  else
    lastAction = "open-output-failed:" .. tostring(result and result.error or "unknown")
  end
end

local function updatePlayback(dt)
  if not playing then return end
  local maxUs = totalDurationUs > 0 and totalDurationUs or 10000000
  playAccumulator = playAccumulator + dt * 1000000
  if playAccumulator >= 16666 then
    local step = playAccumulator
    playAccumulator = 0
    playheadUs = playheadUs + step
    if playheadUs >= maxUs then
      playheadUs = 0
    end
  end
end

mimita.app.register({
  id = APP,
  title = "MiMITA Video Editor",
  width = WINDOW_W,
  height = WINDOW_H,
  nav = true,
})
mimita.app.navigate(APP)

mimita.gui.on_drop(function(ev)
  local paths = (ev and ev.paths) or {}
  if #paths == 0 then return end
  local first = paths[1]
  if type(first) == "string" and #first > 0 then
    pendingWavDrop = first
  end
end)

local lastTickMs = mimita.app.now_ms()
local lastSliderSubmitted = 0
local sliderArmed = false

mimita.on_tick(function()
  local nowMs = mimita.app.now_ms()
  local dt = (nowMs - lastTickMs) / 1000
  if dt < 0 or dt > 0.5 then dt = 1 / 60 end
  lastTickMs = nowMs
  tickCounter = tickCounter + 1

  if not initialized then
    initialized = true
    ensureProjectSetup()
    lastAction = "project-ready"
  end
  if not setupComplete then
    ensureProjectSetup()
  end
  updatePlayback(dt)

  local clicked = {}
  local sliderChanged = false
  local sliderValue = 0
  local dropTargetX = 64
  local dropTargetY = 440
  local dropTargetW = 336
  local dropTargetH = 52

  local function fmtTime(us)
    local sec = (tonumber(us) or 0) / 1000000
    return string.format("%05.2f", sec)
  end

  mimita.gui.begin({ app = APP })
  local win = mimita.gui.window({
    id = "videoEditor",
    title = "MiMITA Video Editor - " .. PROJECT_TITLE,
    x = WINDOW_X,
    y = WINDOW_Y,
    w = WINDOW_W,
    h = WINDOW_H,
    color = { r = 0.055, g = 0.06, b = 0.08, a = 0.97 },
    draggable = false,
    resizable = false,
    font_size = 0.34,
  })

  mimita.gui.panel({ id = "header", x = 52, y = 64, w = 1816, h = 54,
    color = { r = 0.09, g = 0.10, b = 0.14, a = 0.95 } })
  mimita.gui.label({ id = "title", text = PROJECT_TITLE,
    x = 68, y = 76, font_size = 0.32, text_color = { r = 0.95, g = 0.97, b = 1.0, a = 1 } })
  mimita.gui.label({ id = "settings", text = "1920x1080  |  60 FPS  |  rev " .. tostring(projectRevision),
    x = 720, y = 79, font_size = 0.25, text_color = { r = 0.64, g = 0.78, b = 0.94, a = 1 } })

  local saveBtn = mimita.gui.button({ id = "saveButton", text = "Save", x = 1120, y = 74, w = 86, h = 34,
    color = { r = 0.18, g = 0.34, b = 0.54, a = 1 }, font_size = 0.25 })
  local reopenBtn = mimita.gui.button({ id = "reopenButton", text = "Reopen", x = 1214, y = 74, w = 96, h = 34,
    color = { r = 0.20, g = 0.32, b = 0.50, a = 1 }, font_size = 0.25 })
  local playBtn = mimita.gui.button({ id = "playButton", text = playing and "Pause" or "Play", x = 1318, y = 74, w = 84, h = 34,
    color = { r = 0.16, g = 0.42, b = 0.30, a = 1 }, font_size = 0.25 })
  local pauseBtn = mimita.gui.button({ id = "pauseButton", text = "Pause", x = 1410, y = 74, w = 84, h = 34,
    color = { r = 0.30, g = 0.28, b = 0.22, a = 1 }, font_size = 0.25 })
  local exportBtn = mimita.gui.button({ id = "exportButton", text = "Export", x = 1502, y = 74, w = 96, h = 34,
    color = { r = 0.48, g = 0.24, b = 0.42, a = 1 }, font_size = 0.25 })
  local openOutBtn = mimita.gui.button({ id = "openOutputButton", text = "Open Output", x = 1606, y = 74, w = 110, h = 34,
    color = { r = 0.26, g = 0.34, b = 0.44, a = 1 }, font_size = 0.22 })
  local backBtn = mimita.gui.button({ id = "backButton", text = "Menu", x = 1724, y = 74, w = 128, h = 34,
    color = { r = 0.44, g = 0.20, b = 0.20, a = 1 }, font_size = 0.25 })
  clicked.save = saveBtn.clicked
  clicked.reopen = reopenBtn.clicked
  clicked.play = playBtn.clicked
  clicked.pause = pauseBtn.clicked
  clicked.export = exportBtn.clicked
  clicked.openOutput = openOutBtn.clicked
  clicked.back = backBtn.clicked

  -- Left media panel.
  mimita.gui.panel({ id = "mediaPanel", x = 52, y = 126, w = 360, h = 480,
    color = { r = 0.075, g = 0.085, b = 0.115, a = 0.95 } })
  mimita.gui.label({ id = "mediaTitle", text = "MEDIA / RECENT RECORDINGS",
    x = 66, y = 136, font_size = 0.27, text_color = { r = 0.72, g = 0.86, b = 1.0, a = 1 } })
  for i = 1, 5 do
    local entry = recentReplays[i]
    if entry then
      local label = string.format("%d. %s  (%.1fs)", i, entry.name, entry.total_ticks / (entry.tick_rate > 0 and entry.tick_rate or 60))
      local row = mimita.gui.button({
        id = "replayBtn" .. tostring(i),
        text = label,
        x = 64, y = 166 + (i - 1) * 45, w = 336, h = 38,
        color = { r = 0.15, g = 0.19, b = 0.28, a = 1 },
        font_size = 0.22,
      })
      if row.clicked then clicked["replay" .. tostring(i)] = true end
    end
  end
  if #recentReplays == 0 then
    mimita.gui.label({ id = "noReplays", text = "No recordings yet. Record gameplay with record_start / record_stop.",
      x = 68, y = 176, font_size = 0.22, text_color = { r = 0.8, g = 0.62, b = 0.55, a = 1 } })
  end
  mimita.gui.panel({ id = "dropBg", x = dropTargetX, y = dropTargetY, w = dropTargetW, h = dropTargetH,
    color = { r = 0.10, g = 0.15, b = 0.16, a = 0.95 } })
  mimita.gui.drop_target({ id = "mediaDrop", x = dropTargetX, y = dropTargetY, w = dropTargetW, h = dropTargetH })
  mimita.gui.label({ id = "dropLabel", text = "Drop WAV music here to import",
    x = 76, y = 452, font_size = 0.24, text_color = { r = 0.66, g = 0.94, b = 0.78, a = 1 } })
  local audioAssetId = ""
  if selectedAudioClipId ~= "" and audioClipsState[selectedAudioClipId] then
    audioAssetId = tostring(audioClipsState[selectedAudioClipId].asset_id or "")
  end
  local asset = audioAssetId ~= "" and audioAssetsState[audioAssetId] or nil
  local musicText = "No music imported"
  if type(asset) == "table" then
    musicText = string.format("Music: %s | %.2fs | %dHz | %dch", tostring(asset.filename or audioAssetId),
      (tonumber(asset.duration_us) or 0) / 1000000,
      tonumber(asset.decoded_sample_rate) or 48000, tonumber(asset.decoded_channels) or 2)
  end
  mimita.gui.label({ id = "musicInfo", text = musicText, x = 66, y = 510, w = 336, font_size = 0.20,
    text_color = { r = 0.80, g = 0.86, b = 0.95, a = 1 } })
  local markerText = "Markers: " .. tostring(#timelineMarkers)
  for i, marker in ipairs(timelineMarkers) do
    if i > 1 then markerText = markerText .. "," end
    markerText = markerText .. string.format(" %.2fs", (tonumber(marker.time_us) or 0) / 1000000)
  end
  mimita.gui.label({ id = "markerInfo", text = markerText, x = 66, y = 548, w = 336, font_size = 0.20,
    text_color = { r = 0.90, g = 0.84, b = 0.70, a = 1 } })
  local clip = firstVideoClip()
  local clipText = "No video clip on timeline"
  if clip then
    clipText = string.format("Clip: %s  trim %.2f-%.2fs", tostring(clip.id),
      clip.source_start_us / 1000000, clip.source_end_us / 1000000)
  end
  mimita.gui.label({ id = "clipInfo", text = clipText, x = 66, y = 580, w = 336, font_size = 0.20,
    text_color = { r = 0.80, g = 0.86, b = 0.95, a = 1 } })

  -- Center preview.
  mimita.gui.panel({ id = "previewPanel", x = 424, y = 126, w = 1020, h = 480,
    color = { r = 0.065, g = 0.075, b = 0.10, a = 0.95 } })
  mimita.gui.label({ id = "previewTitle", text = "PREVIEW",
    x = 440, y = 138, font_size = 0.28, text_color = { r = 0.72, g = 0.86, b = 1.0, a = 1 } })
  mimita.gui.panel({ id = "previewScreen", x = 444, y = 172, w = 980, h = 270,
    color = { r = 0.025, g = 0.04, b = 0.07, a = 1.0 } })
  local progress = 0
  if totalDurationUs > 0 then progress = playheadUs / totalDurationUs end
  if progress < 0 then progress = 0 end
  if progress > 1 then progress = 1 end
  mimita.gui.draw_rect({ id = "previewProgress", x = 464, y = 452, w = 940, h = 12,
    color = { r = 0.16, g = 0.20, b = 0.28, a = 1 } })
  local fillW = math.floor(940 * progress)
  if fillW > 2 then
    mimita.gui.draw_rect({ id = "previewProgressFill", x = 464, y = 452, w = fillW, h = 12,
      color = { r = 0.28, g = 0.62, b = 0.96, a = 1 } })
  end
  local previewLine = "TL " .. fmtTime(playheadUs) .. " / " .. fmtTime(totalDurationUs) .. "s"
  if previewInfo and previewInfo.ok then
    previewLine = previewLine .. "  |  source " .. tostring(previewInfo.source_time or "") ..
      "  |  clip " .. tostring(previewInfo.clip_id or "-") ..
      "  |  frame " .. tostring(previewInfo.output_frame or 0)
  elseif previewInfo and previewInfo.error then
    previewLine = previewLine .. "  |  " .. tostring(previewInfo.error)
  end
  mimita.gui.label({ id = "previewTime", text = previewLine,
    x = 464, y = 188, w = 940, font_size = 0.27, text_color = { r = 0.90, g = 0.95, b = 1.0, a = 1 } })
  mimita.gui.label({ id = "previewCamera",
    text = string.format("Camera camera-main  |  FOV %.1f deg  |  keyframes %d", cameraFov, cameraKeyframeCount),
    x = 464, y = 224, font_size = 0.25, text_color = { r = 0.74, g = 0.88, b = 1.0, a = 1 } })
  mimita.gui.label({ id = "previewPlaying", text = playing and "PLAYING" or "PAUSED",
    x = 464, y = 260, font_size = 0.23, text_color = playing and { r = 0.45, g = 0.95, b = 0.60, a = 1 } or { r = 0.72, g = 0.74, b = 0.80, a = 1 } })
  mimita.gui.label({ id = "previewAction", text = "Last: " .. tostring(lastAction),
    x = 464, y = 300, w = 940, font_size = 0.23, text_color = { r = 0.86, g = 0.90, b = 0.96, a = 1 } })
  local exportText = "Export: idle"
  if exportStatus and type(exportStatus) == "table" then
    exportText = "Export: " .. tostring(exportStatus.stage or "") .. " " ..
      tostring(exportStatus.frames_done or 0) .. "/" .. tostring(exportStatus.frames_total or 0) ..
      (exportStatus.success and " DONE" or (exportStatus.error and (" " .. tostring(exportStatus.error)) or ""))
  end
  mimita.gui.label({ id = "previewExport", text = exportText,
    x = 464, y = 340, w = 940, font_size = 0.23, text_color = { r = 0.95, g = 0.80, b = 0.70, a = 1 } })
  if lastError ~= "" then
    mimita.gui.label({ id = "previewError", text = "Error: " .. tostring(lastError),
      x = 464, y = 380, w = 940, font_size = 0.22, text_color = { r = 1.0, g = 0.55, b = 0.50, a = 1 } })
  end

  -- Right inspector camera panel.
  mimita.gui.panel({ id = "inspectorPanel", x = 1456, y = 126, w = 412, h = 480,
    color = { r = 0.075, g = 0.085, b = 0.115, a = 0.95 } })
  mimita.gui.label({ id = "inspectorTitle", text = "INSPECTOR / CAMERA",
    x = 1472, y = 138, font_size = 0.28, text_color = { r = 0.72, g = 0.86, b = 1.0, a = 1 } })
  local createCamBtn = mimita.gui.button({ id = "createCameraButton", text = "Create Camera",
    x = 1480, y = 176, w = 180, h = 40, color = { r = 0.20, g = 0.36, b = 0.56, a = 1 }, font_size = 0.27 })
  local fovDownBtn = mimita.gui.button({ id = "fovDownButton", text = "- FOV",
    x = 1480, y = 228, w = 180, h = 40, color = { r = 0.26, g = 0.30, b = 0.40, a = 1 }, font_size = 0.27 })
  local fovUpBtn = mimita.gui.button({ id = "fovUpButton", text = "+ FOV",
    x = 1672, y = 228, w = 180, h = 40, color = { r = 0.26, g = 0.30, b = 0.40, a = 1 }, font_size = 0.27 })
  clicked.createCamera = createCamBtn.clicked
  clicked.fovDown = fovDownBtn.clicked
  clicked.fovUp = fovUpBtn.clicked
  mimita.gui.label({ id = "cameraFovLabel",
    text = string.format("FOV: %.1f deg  (%d keyframes)", cameraFov, cameraKeyframeCount),
    x = 1480, y = 286, font_size = 0.25, text_color = { r = 0.90, g = 0.94, b = 1.0, a = 1 } })
  mimita.gui.label({ id = "cameraTrackLabel", text = "Track: camera-main/fov linear",
    x = 1480, y = 320, font_size = 0.21, text_color = { r = 0.72, g = 0.80, b = 0.92, a = 1 } })
  mimita.gui.label({ id = "cameraPosLabel", text = "Position: (0, 2, 6)  Rotation: identity",
    x = 1480, y = 350, font_size = 0.21, text_color = { r = 0.72, g = 0.80, b = 0.92, a = 1 } })
  mimita.gui.label({ id = "cameraHint",
    text = "Scrub the timeline, then click + FOV to insert a keyframed camera change.",
    x = 1480, y = 400, w = 360, font_size = 0.20, text_color = { r = 0.66, g = 0.72, b = 0.84, a = 1 } })

  -- Bottom timeline.
  mimita.gui.panel({ id = "timelinePanel", x = 52, y = 616, w = 1816, h = 404,
    color = { r = 0.07, g = 0.08, b = 0.105, a = 0.95 } })
  local scrubBackBtn = mimita.gui.button({ id = "scrubBackButton", text = "Scrub -1s",
    x = 68, y = 628, w = 104, h = 34, color = { r = 0.18, g = 0.24, b = 0.36, a = 1 }, font_size = 0.22 })
  local scrubFwdBtn = mimita.gui.button({ id = "scrubForwardButton", text = "Scrub +1s",
    x = 180, y = 628, w = 104, h = 34, color = { r = 0.18, g = 0.24, b = 0.36, a = 1 }, font_size = 0.22 })
  local trimStartBtn = mimita.gui.button({ id = "trimStartButton", text = "Trim In",
    x = 292, y = 628, w = 104, h = 34, color = { r = 0.24, g = 0.32, b = 0.44, a = 1 }, font_size = 0.22 })
  local trimEndBtn = mimita.gui.button({ id = "trimEndButton", text = "Trim Out",
    x = 404, y = 628, w = 104, h = 34, color = { r = 0.24, g = 0.32, b = 0.44, a = 1 }, font_size = 0.22 })
  local moveLeftBtn = mimita.gui.button({ id = "moveLeftButton", text = "Clip -1s",
    x = 516, y = 628, w = 96, h = 34, color = { r = 0.22, g = 0.30, b = 0.40, a = 1 }, font_size = 0.20 })
  local moveRightBtn = mimita.gui.button({ id = "moveRightButton", text = "Clip +1s",
    x = 620, y = 628, w = 96, h = 34, color = { r = 0.22, g = 0.30, b = 0.40, a = 1 }, font_size = 0.20 })
  local markerBtn = mimita.gui.button({ id = "addMarkerButton", text = "Add Marker",
    x = 724, y = 628, w = 110, h = 34, color = { r = 0.44, g = 0.36, b = 0.18, a = 1 }, font_size = 0.21 })
  local undoBtn = mimita.gui.button({ id = "undoButton", text = "Undo",
    x = 842, y = 628, w = 76, h = 34, color = { r = 0.26, g = 0.26, b = 0.34, a = 1 }, font_size = 0.21 })
  local redoBtn = mimita.gui.button({ id = "redoButton", text = "Redo",
    x = 926, y = 628, w = 76, h = 34, color = { r = 0.26, g = 0.26, b = 0.34, a = 1 }, font_size = 0.21 })
  local previewBtn = mimita.gui.button({ id = "renderPreviewButton", text = "Render Preview",
    x = 1010, y = 628, w = 132, h = 34, color = { r = 0.28, g = 0.40, b = 0.34, a = 1 }, font_size = 0.21 })
  clicked.scrubBack = scrubBackBtn.clicked
  clicked.scrubForward = scrubFwdBtn.clicked
  clicked.trimStart = trimStartBtn.clicked
  clicked.trimEnd = trimEndBtn.clicked
  clicked.moveLeft = moveLeftBtn.clicked
  clicked.moveRight = moveRightBtn.clicked
  clicked.addMarker = markerBtn.clicked
  clicked.undo = undoBtn.clicked
  clicked.redo = redoBtn.clicked
  clicked.renderPreview = previewBtn.clicked

  local sliderSubmitted = playheadUs / 1000000
  local slider = mimita.gui.slider({
    id = "timelineScrub",
    text = "Playhead",
    x = 68, y = 704, w = 1784, h = 24,
    value = sliderSubmitted,
    min = 0,
    max = math.max(10.0, totalDurationUs / 1000000),
  })
  if type(slider) == "table" and type(slider.value) == "number" then
    sliderValue = slider.value
    -- The widget result is sampled from the previous render. Only treat it as
    -- a user scrub when it differs from the value submitted on that render;
    -- programmatic playhead moves (buttons/playback) are not user input.
    if sliderArmed and math.abs(sliderValue - lastSliderSubmitted) > 0.0005 then
      sliderChanged = true
    end
  end
  lastSliderSubmitted = sliderSubmitted
  sliderArmed = true

  mimita.gui.panel({ id = "timelineArea", x = 68, y = 740, w = 1784, h = 262,
    color = { r = 0.045, g = 0.052, b = 0.075, a = 1.0 } })
  local viewSpan = math.max(10.0, totalDurationUs / 1000000)
  local function timeToX(us)
    local ratio = (us / 1000000) / viewSpan
    if ratio < 0 then ratio = 0 end
    if ratio > 1 then ratio = 1 end
    return TRACK_X + math.floor(ratio * TRACK_W)
  end
  mimita.gui.label({ id = "videoTrackLabel", text = "V1 VIDEO",
    x = 80, y = 756, font_size = 0.22, text_color = { r = 0.70, g = 0.82, b = 0.98, a = 1 } })
  mimita.gui.label({ id = "audioTrackLabel", text = "A1 MUSIC",
    x = 80, y = 826, font_size = 0.22, text_color = { r = 0.70, g = 0.90, b = 0.80, a = 1 } })
  mimita.gui.label({ id = "markerTrackLabel", text = "MARKERS",
    x = 80, y = 920, font_size = 0.22, text_color = { r = 0.94, g = 0.84, b = 0.62, a = 1 } })
  local vIndex = 0
  for _, c in ipairs(timelineClips) do
    if c.kind == "video" then
      vIndex = vIndex + 1
      local x0 = timeToX(c.timeline_start_us)
      local x1 = timeToX(c.timeline_end_us)
      local w = x1 - x0
      if w < 4 then w = 4 end
      mimita.gui.draw_rect({ id = "videoClipBar" .. tostring(vIndex), x = x0, y = 752, w = w, h = 50,
        color = { r = 0.20, g = 0.42, b = 0.72, a = 0.95 } })
      mimita.gui.label({ id = "videoClipText" .. tostring(vIndex),
        text = tostring(c.id) .. " " .. string.format("%.2f-%.2fs", c.timeline_start_us / 1000000, c.timeline_end_us / 1000000),
        x = x0 + 8, y = 766, font_size = 0.22, text_color = { r = 0.94, g = 0.97, b = 1.0, a = 1 } })
    elseif c.kind == "audio" then
      local x0 = timeToX(c.timeline_start_us)
      local x1 = timeToX(c.timeline_end_us)
      local w = x1 - x0
      if w < 4 then w = 4 end
      mimita.gui.draw_rect({ id = "audioClipBar", x = x0, y = 822, w = w, h = 50,
        color = { r = 0.18, g = 0.52, b = 0.38, a = 0.95 } })
      mimita.gui.label({ id = "audioClipText",
        text = tostring(c.id) .. " " .. string.format("%.2f-%.2fs", c.timeline_start_us / 1000000, c.timeline_end_us / 1000000),
        x = x0 + 8, y = 836, font_size = 0.22, text_color = { r = 0.94, g = 1.0, b = 0.96, a = 1 } })
    end
  end
  for i, marker in ipairs(timelineMarkers) do
    local mx = timeToX(tonumber(marker.time_us) or 0)
    mimita.gui.draw_rect({ id = "markerLine" .. tostring(i), x = mx, y = 746, w = 3, h = 240,
      color = { r = 0.96, g = 0.78, b = 0.30, a = 0.9 } })
  end
  local phX = timeToX(playheadUs)
  mimita.gui.draw_rect({ id = "playheadLine", x = phX, y = 746, w = 2, h = 248,
    color = { r = 1.0, g = 0.32, b = 0.32, a = 1.0 } })

  if clicked.back then
    mimita.video.editor({ action = "close", project_id = PROJECT_ID })
    lastAction = "closed"
  end
  if clicked.save then explicitSave() end
  if clicked.reopen then reopenProject() end
  if clicked.createCamera then createCamera() end
  if clicked.fovDown then adjustCameraFov(-5) end
  if clicked.fovUp then adjustCameraFov(5) end
  for i = 1, 5 do
    if clicked["replay" .. tostring(i)] then
      importReplay(i)
    end
  end
  if clicked.scrubBack then
    playheadUs = math.max(0, playheadUs - 1000000)
    playing = false
    refreshPreview()
  end
  if clicked.scrubForward then
    playheadUs = math.min(math.max(totalDurationUs, 1000000), playheadUs + 1000000)
    playing = false
    refreshPreview()
  end
  if clicked.trimStart then trimStartAtPlayhead() end
  if clicked.trimEnd then trimEndAtPlayhead() end
  if clicked.moveLeft then moveClip(-1) end
  if clicked.moveRight then moveClip(1) end
  if clicked.addMarker then addMarker() end
  if clicked.undo then
    local r = mimita.creative.undo({ project_id = PROJECT_ID, branch_id = "main", author = "local" })
    if r and r.accepted then
      refreshState()
      refreshPreview()
      lastAction = "undo"
    else
      lastAction = "undo-unavailable"
    end
  end
  if clicked.redo then
    local r = mimita.creative.redo({ project_id = PROJECT_ID, branch_id = "main", author = "local" })
    if r and r.accepted then
      refreshState()
      refreshPreview()
      lastAction = "redo"
    else
      lastAction = "redo-unavailable"
    end
  end
  if clicked.play then
    if playing then
      playing = false
      mimita.video.preview({ action = "pause", project_id = PROJECT_ID, timeline_us = math.floor(playheadUs), fps = 60 })
      lastAction = "paused"
    else
      playing = true
      playAccumulator = 0
      mimita.video.preview({ action = "play", project_id = PROJECT_ID, timeline_us = math.floor(playheadUs), fps = 60 })
      lastAction = "playing"
    end
  end
  if clicked.pause then
    if playing then
      playing = false
      mimita.video.preview({ action = "pause", project_id = PROJECT_ID, timeline_us = math.floor(playheadUs), fps = 60 })
      lastAction = "paused"
    end
  end
  if sliderChanged then
    playheadUs = math.floor(sliderValue * 1000000)
    if playheadUs < 0 then playheadUs = 0 end
    playing = false
    refreshPreview()
    lastAction = "scrubbed:" .. string.format("%.2f", playheadUs / 1000000) .. "s"
  end
  if clicked.renderPreview then renderPreviewPng() end
  if clicked.export then startExport() end
  if clicked.openOutput then openExportOutput() end

  if pendingWavDrop ~= "" then
    local path = pendingWavDrop
    pendingWavDrop = ""
    importWav(path)
  end

  if exportStarted and not exportFinished and (tickCounter % 20) == 0 then
    local status = mimita.video.export({ action = "status", project_id = PROJECT_ID })
    if type(status) == "table" then
      exportStatus = status
      if status.finished then
        exportFinished = true
        exportSuccess = status.success == true
        if status.result and type(status.result) == "table" then
          exportPath = tostring(status.result.path or "")
          if status.success then
            lastAction = "export-complete:" .. exportPath
          else
            lastAction = "export-failed:" .. tostring(status.error or status.error_code or "")
          end
        else
          exportPath = tostring(status.output_path or "")
        end
      end
    end
  end

  if (tickCounter % 30) == 0 then
    refreshState()
  end
end)
