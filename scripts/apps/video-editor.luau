-- @context editor
-- @state_schema 1
-- @capabilities app.navigate, app.now_ms, app.register, creative.query, creative.redo, creative.submit, creative.undo, gui.begin, gui.button, gui.draw_rect, gui.drop_target, gui.image, gui.label, gui.on_drop, gui.panel, gui.slider, gui.text_input, gui.window, input.cursor, input.key_down, input.key_pressed, input.mouse_down, notification.show, video.media, project.file_list, project.file_read, video.editor, video.export, video.preview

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
local pendingWavDropSource = "drop"

-- Shared timeline/audio UI state (C07/C08 first-slice controls).
local waveforms = {}
local waveformPending = {}
local waveformRetryMs = {}
local waveformShown = {}
local recentAudioPaths = {}
local pickerOpen = false
local pickerCandidates = {}
local pickerPathText = ""
local pickerSourceMode = "picker"
local bpmInputText = "120"
local lyricInputText = "la"
local snapEnabled = true
local auditionEnabled = true
local auditionStopAtMs = 0
local selectedAudioKeyframe = nil
local selectedKeyframeClipId = ""
local audioTrackOrder = {}
local dragState = nil
local prevMouseDown = false
local timelinePlayheadDragMs = 0
local lastPointerX = 0
local lastPointerY = 0
local lastVolumeSliderSubmitted = nil
local lastVolumeSliderClip = ""
local volumeSliderArmed = false
local lastFadeInSubmitted = nil
local lastFadeOutSubmitted = nil
local lastFadeClip = ""
local fadeSlidersArmed = false
local audioUiSeq = 0
local lastAudioUiAction = ""

-- C07 human-usable media browser, inline 3D preview, timeline view, camera,
-- keyboard shortcuts and export settings state. Grouped in one table to keep
-- the Lua chunk's local-variable count within the Luau compiler limit.
local c07 = {
  mediaRecordings = {},
  mediaRefreshCount = 0,
  pendingReplayDrop = "",
  previewFramePath = "",
  previewFrameInfo = nil,
  previewFrameError = "",
  previewFramePending = false,
  previewFrameDirty = true,
  previewDirtyEpoch = 0,
  previewLastRequestMs = -100000,
  previewLastRequestUs = -1,
  timelineZoom = 1.0,
  timelineScrollUs = 0,
  timelineScrollSliderLast = 0,
  timelineScrollSliderArmed = false,
  clampTimelineView = function() end,
  cameraPos = { x = 0.0, y = 2.0, z = 6.0 },
  cameraQuat = { x = 0.0, y = 0.0, z = 0.0, w = 1.0 },
  cameraPitch = 0.0,
  cameraRoll = 0.0,
  cameraYaw = 0.0,
  cameraSourceLabel = "default",
  exportOverlayOpen = false,
  exportWidth = 1920,
  exportHeight = 1080,
  exportFps = "60",
  exportContainer = "mp4",
  exportCrf = 18,
  exportAudio = true,
  exportPathText = "",
  lastCrfSubmitted = 18,
  crfSliderArmed = false,
  exportCancelRequested = false,
  worldOpen = false,
  worldObjects = {},
  worldSelected = 1,
  worldPosition = { x = 0.0, y = 0.0, z = 0.0 },
  worldVisible = true,
  worldStatus = "C06 world closed",
  cameraMode = "recorded",
  flyMode = false,
  flyLastMs = 0,
  lookDragging = false,
  lookLastX = 0,
  lookLastY = 0,
}

local function markPreviewDirty()
  c07.previewFrameDirty = true
  c07.previewDirtyEpoch = (tonumber(c07.previewDirtyEpoch) or 0) + 1
end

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
  local previousVideoSelection = selectedClipId
  local previousAudioSelection = selectedAudioClipId
  selectedClipId = ""
  local bestEnd = 0
  for _, clip in ipairs(timelineClips) do
    if clip.kind == "video" then
      if selectedClipId == "" then selectedClipId = clip.id end
    end
    if clip.timeline_end_us > bestEnd then bestEnd = clip.timeline_end_us end
  end
  if previousVideoSelection ~= "" then
    for _, clip in ipairs(timelineClips) do
      if clip.id == previousVideoSelection and clip.kind == "video" then
        selectedClipId = previousVideoSelection
      end
    end
  end
  selectedAudioClipId = ""
  audioTrackOrder = {}
  local seenTracks = {}
  for _, clip in ipairs(timelineClips) do
    if clip.kind == "audio" then
      if selectedAudioClipId == "" then selectedAudioClipId = clip.id end
      if not seenTracks[clip.track_id] then
        seenTracks[clip.track_id] = true
        audioTrackOrder[#audioTrackOrder + 1] = clip.track_id
      end
    end
  end
  if previousAudioSelection ~= "" and audioClipsState[previousAudioSelection] then
    for _, clip in ipairs(timelineClips) do
      if clip.id == previousAudioSelection and clip.kind == "audio" then
        selectedAudioClipId = previousAudioSelection
      end
    end
  end
  table.sort(audioTrackOrder)
  local cameraObject = objects["camera-main"]
  if type(cameraObject) == "table" and not cameraObject.deleted and tostring(cameraObject.type or "") == "camera" then
    cameraCreated = true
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
  c07.clampTimelineView()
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

local function previewCompositionMaxUs()
  -- C09 preview/export composition duration is the video layer end, not the
  -- longer audio/timeline span used by the editor scroll view. Scrubbing past
  -- the last video frame must sample the final valid composition frame instead
  -- of requesting an out-of-duration preview that emits frame_failed.
  local maxVideoEnd = 0
  for _, clip in ipairs(timelineClips) do
    if clip.kind ~= "audio" and clip.timeline_end_us > maxVideoEnd then
      maxVideoEnd = clip.timeline_end_us
    end
  end
  if maxVideoEnd <= 0 then maxVideoEnd = totalDurationUs end
  return math.max(0, math.floor(maxVideoEnd) - 16667)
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
      tostring(layer.camera_id or ""),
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
          font_role = "heading",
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
          camera_id = c07.cameraMode == "recorded" and "recorded" or "camera-main",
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

local function refreshPreview(audition)
  local result = mimita.video.preview({
    action = "seek",
    project_id = PROJECT_ID,
    timeline_us = math.floor(playheadUs),
    fps = 60,
    track_id = "video",
    audition = audition == true,
  })
  previewInfo = type(result) == "table" and result or { ok = false }
  if previewInfo.camera_fov then
    cameraFov = tonumber(previewInfo.camera_fov) or cameraFov
  end
  if previewInfo.camera_keyframes then
    cameraKeyframeCount = tonumber(previewInfo.camera_keyframes) or cameraKeyframeCount
  end
  markPreviewDirty()
  return previewInfo
end

local function preparePreviewRefresh()
  markPreviewDirty()
  c07.previewLastRequestMs = -100000
  c07.previewFramePending = false
end

-- Shared timeline and audio editing controls. These helpers are deliberately
-- independent of clip kind for geometry/hit-testing/snapping; video and audio
-- clips use the same drag/trim/select interaction model and commit through C01.
local AUDIO_LANE_Y0 = 804
local AUDIO_LANE_H = 46
local AUDIO_LANE_STEP = 50

local function emitAudioUi(kind, fields)
  audioUiSeq = audioUiSeq + 1
  lastAudioUiAction = tostring(kind)
  local payload = {
    project_id = PROJECT_ID,
    kind = tostring(kind),
    operation_id = "ui-" .. tostring(kind) .. "-" .. tostring(audioUiSeq),
    fields = fields or {},
  }
  local r = mimita.video.editor({
    action = "audio_ui",
    project_id = PROJECT_ID,
    kind = payload.kind,
    operation_id = payload.operation_id,
    fields = payload.fields,
  })
  return r
end

local function timelineBaseSpanUs()
  local span = totalDurationUs
  if span < 10000000 then span = 10000000 end
  return span
end

local function timelineViewSpanUs()
  local span = math.floor(timelineBaseSpanUs() / math.max(1.0, c07.timelineZoom))
  if span < 100000 then span = 100000 end
  return span
end

c07.clampTimelineView = function()
  local viewSpan = timelineViewSpanUs()
  local contentEnd = totalDurationUs
  if contentEnd < 1000000 then contentEnd = 1000000 end
  if contentEnd < viewSpan then contentEnd = viewSpan end
  local maxScroll = contentEnd - viewSpan
  if maxScroll < 0 then maxScroll = 0 end
  if c07.timelineScrollUs < 0 then c07.timelineScrollUs = 0 end
  if c07.timelineScrollUs > maxScroll then c07.timelineScrollUs = maxScroll end
end

local function timeToXGlobal(us)
  local ratio = ((tonumber(us) or 0) - c07.timelineScrollUs) / timelineViewSpanUs()
  if ratio < 0 then ratio = 0 end
  if ratio > 1 then ratio = 1 end
  return TRACK_X + math.floor(ratio * TRACK_W)
end

local function timeFromXGlobal(x)
  local ratio = ((tonumber(x) or TRACK_X) - TRACK_X) / TRACK_W
  if ratio < 0 then ratio = 0 end
  if ratio > 1 then ratio = 1 end
  return math.floor(c07.timelineScrollUs + ratio * timelineViewSpanUs())
end

local function audioTrackLane(trackId)
  local index = 0
  for i, id in ipairs(audioTrackOrder) do
    if id == trackId then index = i - 1 break end
  end
  if index > 1 then index = 1 end
  return index
end

local function clipRectInTimeline(clip)
  local x0 = timeToXGlobal(clip.timeline_start_us)
  local x1 = timeToXGlobal(clip.timeline_end_us)
  local w = x1 - x0
  if w < 8 then w = 8 end
  local y = 752
  local h = 50
  if clip.kind == "audio" then
    y = AUDIO_LANE_Y0 + audioTrackLane(clip.track_id) * AUDIO_LANE_STEP
    h = AUDIO_LANE_H
  end
  return x0, y, w, h
end

local function clipRegionAt(clip, x, y)
  local viewStart = c07.timelineScrollUs
  local viewEnd = c07.timelineScrollUs + timelineViewSpanUs()
  if clip.timeline_end_us < viewStart or clip.timeline_start_us > viewEnd then return nil end
  local x0, cy, w, h = clipRectInTimeline(clip)
  if x < x0 or x > x0 + w or y < cy or y > cy + h then return nil end
  local edge = 8
  if x <= x0 + edge then return "in" end
  if x >= x0 + w - edge then return "out" end
  return "body"
end

local function timelineClipAt(x, y)
  for i = #timelineClips, 1, -1 do
    local clip = timelineClips[i]
    local region = clipRegionAt(clip, x, y)
    if region then return clip, region end
  end
  return nil, nil
end

local function pointInRect(px, py, x, y, w, h)
  return px >= x and px <= x + w and py >= y and py <= y + h
end

local function allAnnotations()
  local out = {}
  local audio = cachedState and cachedState.audio or nil
  if type(audio) == "table" and type(audio.annotations) == "table" then
    for id, ann in pairs(audio.annotations) do
      if type(ann) == "table" then
        out[#out + 1] = { id = id, annotation = ann }
      end
    end
  end
  table.sort(out, function(a, b) return tostring(a.id) < tostring(b.id) end)
  return out
end

local function annotationIdForAsset(assetId)
  return "ann" .. tostring(assetId)
end

local function annotationForAsset(assetId)
  local audio = cachedState and cachedState.audio or nil
  if type(audio) ~= "table" or type(audio.annotations) ~= "table" then return nil, nil end
  local preferred = annotationIdForAsset(assetId)
  if type(audio.annotations[preferred]) == "table" then
    return preferred, audio.annotations[preferred]
  end
  for _, entry in ipairs(allAnnotations()) do
    if tostring(entry.annotation.asset_id or "") == tostring(assetId) then
      return entry.id, entry.annotation
    end
  end
  return nil, nil
end

local function primaryAudioAssetId()
  local clip = findTimelineClip(selectedAudioClipId)
  if clip then
    local meta = audioClipsState[clip.id]
    if type(meta) == "table" then return tostring(meta.asset_id or "") end
  end
  for _, clip in ipairs(timelineClips) do
    if clip.kind == "audio" then
      local meta = audioClipsState[clip.id]
      if type(meta) == "table" then return tostring(meta.asset_id or "") end
    end
  end
  return ""
end

local function snapTargets()
  local out = {}
  for _, marker in ipairs(timelineMarkers) do
    local t = tonumber(marker.time_us)
    if t then out[#out + 1] = { time_us = t, kind = "marker", id = tostring(marker.id or "") } end
  end
  for _, entry in ipairs(allAnnotations()) do
    local ann = entry.annotation
    if type(ann.beats) == "table" then
      for i, beat in ipairs(ann.beats) do
        local t = tonumber(beat.time_us)
        if t then out[#out + 1] = { time_us = t, kind = "beat", id = tostring(entry.id) .. ":beat" .. tostring(i) } end
      end
    end
    if type(ann.lyrics) == "table" then
      for i, lyric in ipairs(ann.lyrics) do
        local t = tonumber(lyric.time_us)
        if t then out[#out + 1] = { time_us = t, kind = "lyric", id = tostring(lyric.id or i) } end
      end
    end
  end
  table.sort(out, function(a, b) return a.time_us < b.time_us end)
  return out
end

local function snapTime(us, thresholdPx)
  local raw = math.floor(tonumber(us) or 0)
  if raw < 0 then raw = 0 end
  if not snapEnabled then return raw, "none", false end
  local targets = snapTargets()
  if #targets == 0 then return raw, "none", false end
  local thresholdUs = math.floor((((thresholdPx or 24) / TRACK_W) * timelineViewSpanUs()))
  if thresholdUs < 1000 then thresholdUs = 1000 end
  local best = nil
  local bestDelta = thresholdUs + 1
  for _, target in ipairs(targets) do
    local delta = math.abs(target.time_us - raw)
    if delta < bestDelta then
      best = target
      bestDelta = delta
    end
  end
  if best and bestDelta <= thresholdUs then
    return best.time_us, best.kind, true
  end
  return raw, "none", false
end

local function evaluateVolumeAutomation(clipId, timeUs)
  local v = evaluatePropertyAt(clipId, "volume", timeUs)
  if type(v) == "number" then return v end
  return 1.0
end

local function volumeKeyframesForClip(clipId)
  local track = properties[tostring(clipId) .. "/volume"]
  if type(track) == "table" and type(track.keyframes) == "table" then
    return track.keyframes
  end
  return {}
end

local function selectedAudioTimelineClip()
  local clip = findTimelineClip(selectedAudioClipId)
  if clip and clip.kind == "audio" then return clip end
  for _, c in ipairs(timelineClips) do
    if c.kind == "audio" then return c end
  end
  return nil
end

local function refreshAudioUiAfterEdit()
  refreshState()
  syncComposition()
  refreshPreview(false)
end

local function ensureVolumeProperty(clipId)
  local key = tostring(clipId) .. "/volume"
  if type(properties[key]) == "table" then return true end
  local r = submit({
    operation_type = "property.define",
    target_object_id = clipId,
    target_property = "volume",
    args = { type = "scalar" },
  })
  refreshState()
  return r and r.accepted == true
end

local function nextAudioIds()
  local assetIndex = 1
  while audioAssetsState["music" .. tostring(assetIndex)] do assetIndex = assetIndex + 1 end
  local clipIndex = 1
  while audioClipsState["audio" .. tostring(clipIndex)] do clipIndex = clipIndex + 1 end
  return "music" .. tostring(assetIndex), "audio" .. tostring(clipIndex)
end

local function audioOverlaps(trackId, startUs, endUs)
  for _, c in ipairs(timelineClips) do
    if c.kind == "audio" and c.track_id == trackId and
       startUs < c.timeline_end_us and endUs > c.timeline_start_us then
      return true
    end
  end
  return false
end

local function audioPlacementFor(durationUs)
  local hasAudio = false
  for _, c in ipairs(timelineClips) do
    if c.kind == "audio" then hasAudio = true break end
  end
  if not hasAudio then return 0, "audio" end
  local rawStart = math.floor(playheadUs)
  local snapped, _, _ = snapTime(rawStart, 24)
  if snapped >= 0 then rawStart = snapped end
  for _, trackId in ipairs({ "audio", "audio2" }) do
    if not audioOverlaps(trackId, rawStart, rawStart + durationUs) then
      return rawStart, trackId
    end
  end
  local maxEnd = 0
  for _, c in ipairs(timelineClips) do
    if c.kind == "audio" and c.timeline_end_us > maxEnd then maxEnd = c.timeline_end_us end
  end
  return maxEnd, "audio"
end

local function requestWaveformIfNeeded()
  local now = mimita.app.now_ms()
  for _, clip in ipairs(timelineClips) do
    if clip.kind == "audio" then
      local meta = audioClipsState[clip.id]
      local assetId = type(meta) == "table" and tostring(meta.asset_id or "") or ""
      if assetId ~= "" and waveforms[assetId] == nil and not waveformPending[assetId] and
         (waveformRetryMs[assetId] == nil or now >= waveformRetryMs[assetId]) then
        waveformPending[assetId] = true
        local t0 = now
        local r = mimita.video.editor({
          action = "audio_waveform",
          project_id = PROJECT_ID,
          asset_id = assetId,
          buckets = 64,
        })
        local elapsed = math.max(0, mimita.app.now_ms() - t0)
        if type(r) == "table" and r.ok and type(r.waveform) == "table" then
          local wf = r.waveform
          wf.display_ms = elapsed
          waveforms[assetId] = wf
          waveformPending[assetId] = nil
          if not waveformShown[assetId] then
            waveformShown[assetId] = true
            local peaks = type(wf.peaks) == "table" and wf.peaks or {}
            emitAudioUi("waveform.rendered", {
              asset_id = assetId,
              clip_id = clip.id,
              bucket_count = tonumber(wf.buckets) or 64,
              peaks_rendered = #peaks,
              generation_ms = tonumber(r.generation_ms) or tonumber(wf.generation_ms) or elapsed,
              display_ms = elapsed,
            })
          end
        else
          waveformPending[assetId] = nil
          waveformRetryMs[assetId] = now + 2000
        end
      end
    end
  end
end

local function updateSelectedAudioClip(patch, eventKind, extraFields)
  local clip = selectedAudioTimelineClip()
  if not clip then return nil end
  local meta = audioClipsState[clip.id]
  if type(meta) ~= "table" then return nil end
  local t0 = mimita.app.now_ms()
  local args = {
    action = "update",
    timeline_id = tostring(meta.timeline_id or "main"),
    clip_id = clip.id,
    volume = tonumber(patch.volume or meta.volume or 1.0),
    fade_in_us = math.floor(tonumber(patch.fade_in_us or meta.fade_in_us or 0)),
    fade_out_us = math.floor(tonumber(patch.fade_out_us or meta.fade_out_us or 0)),
  }
  local r = submit({
    operation_type = "audio.clip",
    target_object_id = clip.id,
    args = args,
  })
  local elapsed = math.max(0, mimita.app.now_ms() - t0)
  if r and r.accepted then
    refreshAudioUiAfterEdit()
    local fields = {
      clip_id = clip.id,
      asset_id = tostring(meta.asset_id or ""),
      volume = args.volume,
      fade_in_us = args.fade_in_us,
      fade_out_us = args.fade_out_us,
      elapsed_ms = elapsed,
    }
    if type(extraFields) == "table" then
      for k, v in pairs(extraFields) do fields[k] = v end
    end
    emitAudioUi(eventKind, fields)
    return r
  end
  return r
end

local function commitAudioMove(clip, newStartUs, elapsedMs, rawUs, snapUs, snapKind, snapApplied)
  local t0 = mimita.app.now_ms()
  local r = submit({
    operation_type = "audio.clip",
    target_object_id = clip.id,
    args = {
      action = "move",
      timeline_id = "main",
      clip_id = clip.id,
      new_timeline_start_us = math.floor(newStartUs),
    },
  })
  elapsedMs = elapsedMs or 0
  if r and r.accepted then
    refreshAudioUiAfterEdit()
    emitAudioUi("drag.committed", {
      clip_id = clip.id,
      from_us = clip.timeline_start_us,
      to_us = math.floor(newStartUs),
      raw_us = math.floor(rawUs or newStartUs),
      snap_us = math.floor(snapUs or newStartUs),
      snap_kind = tostring(snapKind or "none"),
      snap_applied = snapApplied == true,
      elapsed_ms = elapsedMs,
    })
    return true
  end
  return false
end

local function commitAudioTrim(clip, edge, newSourceStartUs, newSourceEndUs, newTimelineStartUs, elapsedMs, rawUs, snapUs, snapKind, snapApplied)
  local t0 = mimita.app.now_ms()
  local meta = audioClipsState[clip.id] or {}
  local durationUs = math.max(1, math.floor(newSourceEndUs - newSourceStartUs))
  local fadeInUs = math.min(math.floor(tonumber(meta.fade_in_us) or 0), durationUs)
  local fadeOutUs = math.min(math.floor(tonumber(meta.fade_out_us) or 0), durationUs)
  local r = submit({
    operation_type = "audio.clip",
    target_object_id = clip.id,
    args = {
      action = "trim",
      timeline_id = "main",
      clip_id = clip.id,
      source_start_us = math.floor(newSourceStartUs),
      source_end_us = math.floor(newSourceEndUs),
      timeline_start_us = math.floor(newTimelineStartUs),
      volume = tonumber(meta.volume) or 1.0,
      fade_in_us = fadeInUs,
      fade_out_us = fadeOutUs,
    },
  })
  elapsedMs = elapsedMs or 0
  if r and r.accepted then
    refreshAudioUiAfterEdit()
    emitAudioUi("trim.committed", {
      clip_id = clip.id,
      edge = tostring(edge),
      old_us = edge == "in" and clip.timeline_start_us or clip.timeline_end_us,
      new_us = edge == "in" and math.floor(newTimelineStartUs) or (math.floor(newTimelineStartUs) + math.floor(newSourceEndUs - newSourceStartUs)),
      raw_us = math.floor(rawUs or 0),
      snap_us = math.floor(snapUs or 0),
      snap_kind = tostring(snapKind or "none"),
      snap_applied = snapApplied == true,
      elapsed_ms = elapsedMs,
    })
    return true
  end
  return false
end

local function commitVideoMove(clip, newStartUs, elapsedMs, rawUs, snapUs, snapKind, snapApplied)
  local t0 = mimita.app.now_ms()
  local r = submitArgs("timeline.clip", clip.id, {
    timeline_id = "main",
    clip_id = clip.id,
    action = "move",
    new_timeline_start_us = math.floor(newStartUs),
  })
  if r and r.accepted then
    local obj = objects[clip.id]
    local current = (obj and obj.properties) or {}
    if tonumber(current.start_us) ~= math.floor(newStartUs) then
      submit({ operation_type = "set", target_object_id = clip.id,
        target_property = "start_us", args = { value = math.floor(newStartUs) } })
    end
    refreshAudioUiAfterEdit()
    lastAction = string.format("video-drag:%.2fs", math.floor(newStartUs) / 1000000)
    return true
  end
  return false
end

local function commitVideoTrim(clip, edge, newSourceStartUs, newSourceEndUs, newTimelineStartUs, newTimelineEndUs, elapsedMs)
  local r = submitArgs("timeline.clip", clip.id, {
    timeline_id = "main",
    track_id = clip.track_id,
    clip_id = clip.id,
    action = "trim",
    source_start_us = math.floor(newSourceStartUs),
    source_end_us = math.floor(newSourceEndUs),
    timeline_start_us = math.floor(newTimelineStartUs),
    timeline_end_us = math.floor(newTimelineEndUs),
  })
  if r and r.accepted then
    local rate = (selectedReplay and selectedReplay.tick_rate) or 60
    local totalTicks = (selectedReplay and selectedReplay.total_ticks) or 0
    if totalTicks > 0 then
      local inTick = math.floor((newSourceStartUs * rate + 500000) / 1000000)
      local outTick = math.floor((newSourceEndUs * rate + 500000) / 1000000)
      if inTick < 0 then inTick = 0 end
      if outTick > totalTicks then outTick = totalTicks end
      local obj = objects[clip.id]
      local current = (obj and obj.properties) or {}
      local updates = {
        { "source_in_tick", inTick },
        { "source_out_tick", outTick },
        { "start_us", math.floor(newTimelineStartUs) },
        { "duration_us", math.floor(newTimelineEndUs - newTimelineStartUs) },
      }
      for _, update in ipairs(updates) do
        if tonumber(current[update[1]]) ~= update[2] then
          submit({ operation_type = "set", target_object_id = clip.id,
            target_property = update[1], args = { value = update[2] } })
        end
      end
    end
    refreshAudioUiAfterEdit()
    lastAction = "video-trim:" .. tostring(edge)
    return true
  end
  return false
end

local function splitSelectedAudioClip()
  local clip = selectedAudioTimelineClip()
  if not clip then
    recordRejected("audio.clip", "no audio clip selected", "clip-missing", "", "clip")
    return false
  end
  if not (playheadUs > clip.timeline_start_us and playheadUs < clip.timeline_end_us) then
    recordRejected("audio.clip", "playhead must be inside selected audio clip", "invalid-split", clip.id, "split_us")
    return false
  end
  local snapped, snapKind, snapApplied = snapTime(math.floor(playheadUs), 24)
  if snapped <= clip.timeline_start_us or snapped >= clip.timeline_end_us then
    recordRejected("audio.clip", "snapped split is outside clip", "invalid-split", clip.id, "split_us")
    return false
  end
  local meta = audioClipsState[clip.id] or {}
  local suffix = 1
  local newClipId = clip.id .. "s" .. tostring(suffix)
  while audioClipsState[newClipId] do suffix = suffix + 1; newClipId = clip.id .. "s" .. tostring(suffix) end
  local t0 = mimita.app.now_ms()
  local r = submit({
    operation_type = "audio.clip",
    target_object_id = clip.id,
    args = {
      action = "split",
      timeline_id = "main",
      clip_id = clip.id,
      new_clip_id = newClipId,
      split_us = snapped,
    },
  })
  local elapsed = math.max(0, mimita.app.now_ms() - t0)
  if r and r.accepted then
    refreshAudioUiAfterEdit()
    local sourceSplit = math.floor(tonumber(meta.source_start_us) or 0) + (snapped - clip.timeline_start_us)
    emitAudioUi("split.committed", {
      clip_id = clip.id,
      new_clip_id = newClipId,
      split_us = snapped,
      source_split_us = sourceSplit,
      raw_us = math.floor(playheadUs),
      snap_us = snapped,
      snap_kind = snapKind,
      snap_applied = snapApplied,
      elapsed_ms = elapsed,
    })
    selectedAudioClipId = clip.id
    lastAction = "split:" .. clip.id .. "+" .. newClipId
    return true
  end
  return false
end

local function splitSelectedVideoClip()
  local clip = nil
  for _, c in ipairs(timelineClips) do
    if c.kind == "video" and playheadUs > c.timeline_start_us and playheadUs < c.timeline_end_us then
      if c.id == selectedClipId then clip = c break end
      if clip == nil then clip = c end
    end
  end
  if not clip then
    recordRejected("timeline.clip", "playhead must be inside a video clip", "invalid-split", selectedClipId, "split_us")
    return false
  end
  local splitUs = math.floor(playheadUs)
  if splitUs - clip.timeline_start_us < 100000 or clip.timeline_end_us - splitUs < 100000 then
    recordRejected("timeline.clip", "split point is too close to a clip edge", "invalid-split", clip.id, "split_us")
    return false
  end
  local sourceSplit = clip.source_start_us + (splitUs - clip.timeline_start_us)
  if sourceSplit <= clip.source_start_us or sourceSplit >= clip.source_end_us then
    recordRejected("timeline.clip", "source split point outside clip", "invalid-split", clip.id, "split_us")
    return false
  end
  local origObj = objects[clip.id]
  local props = {}
  if type(origObj) == "table" and type(origObj.properties) == "table" then
    for k, v in pairs(origObj.properties) do props[k] = v end
  end
  local maxClip = 0
  for _, c in ipairs(timelineClips) do
    local n = tonumber(string.match(tostring(c.id), "^clip(%d+)$")) or 0
    if n > maxClip then maxClip = n end
  end
  for id, _ in pairs(objects or {}) do
    local n = tonumber(string.match(tostring(id), "^clip(%d+)$")) or 0
    if n > maxClip then maxClip = n end
  end
  local newClipId = "clip" .. tostring(maxClip + 1)
  local trimResult = submit({
    operation_type = "timeline.clip",
    target_object_id = clip.id,
    args = {
      action = "trim", timeline_id = "main", track_id = "video", clip_id = clip.id,
      source_start_us = clip.source_start_us, source_end_us = sourceSplit,
      timeline_start_us = clip.timeline_start_us, timeline_end_us = splitUs,
    },
  })
  if not (trimResult and trimResult.accepted) then
    lastAction = "split-failed:" .. tostring(lastError)
    return false
  end
  local createResult = submitArgs("create", newClipId, {
    object_type = "clip",
    properties = props,
  })
  local addResult = nil
  if createResult and createResult.accepted then
    addResult = submit({
      operation_type = "timeline.clip",
      target_object_id = newClipId,
      args = {
        action = "add", timeline_id = "main", track_id = "video", clip_id = newClipId,
        source_start_us = sourceSplit, source_end_us = clip.source_end_us,
        timeline_start_us = splitUs, timeline_end_us = clip.timeline_end_us,
      },
    })
  end
  if not (addResult and addResult.accepted) then
    submit({
      operation_type = "timeline.clip",
      target_object_id = clip.id,
      args = {
        action = "trim", timeline_id = "main", track_id = "video", clip_id = clip.id,
        source_start_us = clip.source_start_us, source_end_us = clip.source_end_us,
        timeline_start_us = clip.timeline_start_us, timeline_end_us = clip.timeline_end_us,
      },
    })
    lastAction = "split-failed:" .. tostring(lastError)
    return false
  end
  selectedClipId = newClipId
  refreshState()
  syncComposition()
  refreshPreview()
  lastAction = "split:" .. clip.id .. "+" .. newClipId
  mimita.video.editor({
    action = "ui_event",
    project_id = PROJECT_ID,
    kind = "timeline_split",
    fields = {
      clip_id = clip.id, new_clip_id = newClipId, split_us = splitUs,
      source_split_us = sourceSplit,
    },
  })
  return true
end

local function applyTempoForSelected(newBpm)
  local clip = selectedAudioTimelineClip()
  if not clip then
    recordRejected("audio.annotation", "no audio clip selected", "asset-missing", "", "bpm")
    return false
  end
  local meta = audioClipsState[clip.id] or {}
  local assetId = tostring(meta.asset_id or "")
  if assetId == "" then
    recordRejected("audio.annotation", "audio asset missing", "asset-missing", clip.id, "bpm")
    return false
  end
  if type(newBpm) ~= "number" or newBpm < 1 or newBpm > 9999 then
    recordRejected("audio.annotation", "BPM must be in 1..9999", "invalid-tempo", assetId, "bpm")
    return false
  end
  local annId, existing = annotationForAsset(assetId)
  if not annId then annId = annotationIdForAsset(assetId) end
  local lyrics = {}
  if type(existing) == "table" and type(existing.lyrics) == "table" then
    for _, lyric in ipairs(existing.lyrics) do
      lyrics[#lyrics + 1] = {
        id = tostring(lyric.id or ""),
        time_us = math.floor(tonumber(lyric.time_us) or 0),
        end_us = lyric.end_us and math.floor(tonumber(lyric.end_us) or 0) or nil,
        text = tostring(lyric.text or ""),
      }
    end
  end
  local asset = audioAssetsState[assetId] or {}
  local rangeEnd = math.max(tonumber(asset.duration_us) or 1000000, timelineViewSpanUs())
  local t0 = mimita.app.now_ms()
  local opArgs = {
    action = "set",
    annotation_id = annId,
    asset_id = assetId,
    bpm = tostring(newBpm),
    offset_us = 0,
    beats_per_bar = 4,
    range_end_us = math.floor(rangeEnd),
  }
  if #lyrics > 0 then opArgs.lyrics = lyrics end
  local r = submit({
    operation_type = "audio.annotation",
    target_object_id = annId,
    args = opArgs,
  })
  local elapsed = math.max(0, mimita.app.now_ms() - t0)
  if r and r.accepted then
    refreshState()
    local _, ann = annotationForAsset(assetId)
    local beatCount = type(ann) == "table" and type(ann.beats) == "table" and #ann.beats or 0
    local lyricCount = type(ann) == "table" and type(ann.lyrics) == "table" and #ann.lyrics or 0
    emitAudioUi("tempo.changed", {
      annotation_id = annId,
      asset_id = assetId,
      bpm = tostring(newBpm),
      beat_count = beatCount,
      lyric_count = lyricCount,
      elapsed_ms = elapsed,
    })
    bpmInputText = tostring(newBpm)
    lastAction = "tempo:" .. tostring(newBpm) .. " bpm"
    return true
  end
  return false
end

local function addLyricAtPlayhead(text)
  local clip = selectedAudioTimelineClip()
  if not clip then
    recordRejected("audio.annotation", "no audio clip selected", "asset-missing", "", "lyrics")
    return false
  end
  local meta = audioClipsState[clip.id] or {}
  local assetId = tostring(meta.asset_id or "")
  local annId, existing = annotationForAsset(assetId)
  if not annId then
    if not applyTempoForSelected(tonumber(bpmInputText) or 120) then return false end
    annId, existing = annotationForAsset(assetId)
  end
  if type(existing) ~= "table" then return false end
  local snapped, snapKind, snapApplied = snapTime(math.floor(playheadUs), 24)
  local lyrics = {}
  if type(existing.lyrics) == "table" then
    for _, lyric in ipairs(existing.lyrics) do
      lyrics[#lyrics + 1] = {
        id = tostring(lyric.id or ""),
        time_us = math.floor(tonumber(lyric.time_us) or 0),
        end_us = lyric.end_us and math.floor(tonumber(lyric.end_us) or 0) or nil,
        text = tostring(lyric.text or ""),
      }
    end
  end
  local lyricId = "lyric" .. tostring(#lyrics + 1)
  while true do
    local exists = false
    for _, lyric in ipairs(lyrics) do if lyric.id == lyricId then exists = true end end
    if not exists then break end
    lyricId = lyricId .. "x"
  end
  local clean = tostring(text or ""):gsub("%s+", " ")
  if #clean == 0 then clean = "la" end
  if #clean > 80 then clean = string.sub(clean, 1, 80) end
  lyrics[#lyrics + 1] = { id = lyricId, time_us = snapped, text = clean }
  local asset = audioAssetsState[assetId] or {}
  local rangeEnd = math.max(tonumber(asset.duration_us) or 1000000, timelineViewSpanUs())
  local bpm = existing.bpm_text or "120"
  local r = submit({
    operation_type = "audio.annotation",
    target_object_id = annId,
    args = {
      action = "set",
      annotation_id = annId,
      asset_id = assetId,
      bpm = bpm,
      offset_us = math.floor(tonumber(existing.offset_us) or 0),
      beats_per_bar = math.floor(tonumber(existing.beats_per_bar) or 4),
      range_end_us = math.floor(rangeEnd),
      lyrics = lyrics,
    },
  })
  if r and r.accepted then
    refreshState()
    local _, ann = annotationForAsset(assetId)
    local lyricCount = type(ann) == "table" and type(ann.lyrics) == "table" and #ann.lyrics or #lyrics
    emitAudioUi("lyric.added", {
      annotation_id = annId,
      asset_id = assetId,
      lyric_id = lyricId,
      time_us = snapped,
      text = clean,
      lyric_count = lyricCount,
      snap_kind = snapKind,
      snap_applied = snapApplied,
    })
    lastAction = "lyric:" .. lyricId .. "@" .. string.format("%.2f", snapped / 1000000) .. "s"
    return true
  end
  return false
end

local function updateVolumeKeyframe(action, keyframeId, newTimeUs, newValue)
  local clip = selectedAudioTimelineClip()
  if not clip then
    recordRejected("property.keyframe", "no audio clip selected", "clip-missing", "", "volume")
    return false
  end
  if not ensureVolumeProperty(clip.id) then return false end
  local meta = audioClipsState[clip.id] or {}
  local frames = volumeKeyframesForClip(clip.id)
  local id = tostring(keyframeId or "")
  if id == "" then
    local suffix = #frames + 1
    id = "vkf" .. tostring(suffix)
    local used = true
    while used do
      used = false
      for _, frame in ipairs(frames) do
        if tostring(frame.id or "") == id then used = true break end
      end
      if used then suffix = suffix + 1; id = "vkf" .. tostring(suffix) end
    end
  end
  local t0 = mimita.app.now_ms()
  local args = { action = action, keyframe_id = id }
  local eventTimeUs = math.floor(tonumber(newTimeUs) or playheadUs)
  if action == "insert" then
    eventTimeUs = math.floor(tonumber(newTimeUs) or playheadUs)
    args.time_us = eventTimeUs
    args.value = tonumber(newValue) or tonumber(meta.volume) or 1.0
    args.interpolation = "linear"
  elseif action == "move" then
    eventTimeUs = math.floor(tonumber(newTimeUs) or playheadUs)
    args.new_time_us = eventTimeUs
  elseif action == "delete" then
    local oldTime = nil
    for _, frame in ipairs(frames) do
      if tostring(frame.id or "") == id then
        oldTime = tonumber(frame.time_us) or 0
        break
      end
    end
    eventTimeUs = math.floor(oldTime or 0)
  else
    args.time_us = eventTimeUs
  end
  local r = submit({
    operation_type = "property.keyframe",
    target_object_id = clip.id,
    target_property = "volume",
    args = args,
  })
  local elapsed = math.max(0, mimita.app.now_ms() - t0)
  if r and r.accepted then
    refreshAudioUiAfterEdit()
    if action == "delete" then
      selectedAudioKeyframe = nil
    else
      selectedAudioKeyframe = { clipId = clip.id, keyframeId = id }
      selectedKeyframeClipId = clip.id
    end
    emitAudioUi("keyframe.changed", {
      clip_id = clip.id,
      action = action,
      keyframe_id = id,
      time_us = eventTimeUs,
      value = action == "insert" and args.value or nil,
      elapsed_ms = elapsed,
    })
    lastAction = "volume-key-" .. tostring(action) .. ":" .. id
    return true
  end
  return false
end

local function deleteSelectedVolumeKeyframe()
  local clip = selectedAudioTimelineClip()
  if not clip then
    recordRejected("property.keyframe", "no audio clip selected", "clip-missing", "", "volume")
    return false
  end
  local id = ""
  if type(selectedAudioKeyframe) == "table" and tostring(selectedAudioKeyframe.clipId or "") == clip.id then
    id = tostring(selectedAudioKeyframe.keyframeId or "")
  end
  local frames = volumeKeyframesForClip(clip.id)
  if id == "" and #frames > 0 then
    id = tostring(frames[#frames].id or "")
  end
  if id == "" then
    recordRejected("property.keyframe", "no volume keyframe selected", "keyframe-missing", clip.id, "volume")
    return false
  end
  return updateVolumeKeyframe("delete", id, nil, nil)
end

local function findAudioKeyframeAt(x, y, radiusPx)
  local bestClip = nil
  local bestFrame = nil
  local bestDist = tonumber(radiusPx) or 9
  for i = #timelineClips, 1, -1 do
    local clip = timelineClips[i]
    if clip.kind == "audio" then
      local x0, cy, w, h = clipRectInTimeline(clip)
      if x >= x0 - 2 and x <= x0 + w + 2 and y >= cy and y <= cy + 24 then
        for _, frame in ipairs(volumeKeyframesForClip(clip.id)) do
          local kx = timeToXGlobal(tonumber(frame.time_us) or 0)
          local d = math.abs(x - kx)
          if d <= bestDist then
            bestDist = d
            bestClip = clip
            bestFrame = frame
          end
        end
      end
    end
  end
  return bestClip, bestFrame
end

local function pickerCandidatesRefresh()
  local out = {}
  local seen = {}
  local function add(path)
    if type(path) ~= "string" or #path == 0 then return end
    if string.sub(string.lower(path), -4) ~= ".wav" then return end
    if seen[path] then return end
    seen[path] = true
    out[#out + 1] = path
  end
  for i = #recentAudioPaths, 1, -1 do add(recentAudioPaths[i]) end
  local list = mimita.project.file_list("")
  if type(list) == "table" then
    for _, path in ipairs(list) do add(path) end
  end
  pickerCandidates = out
  return out
end

local function openAudioPicker()
  pickerOpen = true
  pickerCandidatesRefresh()
  if pickerPathText == "" and #recentAudioPaths > 0 then
    pickerPathText = recentAudioPaths[#recentAudioPaths]
  end
  emitAudioUi("picker.opened", {
    candidate_count = #pickerCandidates,
    recent_count = #recentAudioPaths,
  })
  lastAction = "audio-picker-opened"
end

local function setSelectedAudioVolume(value)
  local clip = selectedAudioTimelineClip()
  if not clip then
    recordRejected("audio.clip", "no audio clip selected", "clip-missing", "", "volume")
    return false
  end
  local v = tonumber(value) or 1.0
  if v < 0 then v = 0 end
  if v > 2 then v = 2 end
  return updateSelectedAudioClip({ volume = v }, "volume.changed", { value = v }) ~= nil
end

local function setSelectedAudioFade(fadeInUs, fadeOutUs)
  local clip = selectedAudioTimelineClip()
  if not clip then
    recordRejected("audio.clip", "no audio clip selected", "clip-missing", "", "fade")
    return false
  end
  return updateSelectedAudioClip({
    fade_in_us = math.max(0, math.floor(fadeInUs)),
    fade_out_us = math.max(0, math.floor(fadeOutUs)),
  }, "fade.changed") ~= nil
end

local function playbackSyncSample(mode)
  local clip = selectedAudioTimelineClip()
  if not clip then return end
  local t0 = mimita.app.now_ms()
  local sync = mimita.video.editor({
    action = "audio_sync",
    project_id = PROJECT_ID,
    clip_id = clip.id,
    timeline_us = math.floor(playheadUs),
    fps = "60",
  })
  if type(sync) ~= "table" or not sync.ok then return end
  local sourceSample = tonumber(sync.source_sample_index)
  local sourceUs = tonumber(sync.source_us)
  if sourceUs == nil and sourceSample ~= nil then
    sourceUs = math.floor((sourceSample * 1000000 + 24000) / 48000)
  end
  local outputFrame = tonumber(sync.video_frame_index)
  if outputFrame == nil then outputFrame = tonumber(sync.output_frame) or 0 end
  emitAudioUi("audition", {
    clip_id = clip.id,
    timeline_us = math.floor(playheadUs),
    source_us = math.floor(sourceUs or 0),
    output_frame = math.floor(outputFrame),
    audio_sample_index = tonumber(sync.audio_sample_index) or 0,
    source_sample_index = tonumber(sync.source_sample_index) or 0,
    sync_error = tonumber(sync.sync_error) or 0,
    playing = playing,
    enabled = auditionEnabled,
    mode = tostring(mode or "playback"),
    elapsed_ms = math.max(0, mimita.app.now_ms() - t0),
  })
end


local function stopAuditionIfNeeded(now)
  if auditionStopAtMs > 0 and now >= auditionStopAtMs and not playing then
    auditionStopAtMs = 0
    local clip = selectedAudioTimelineClip()
    mimita.video.preview({
      action = "stop",
      project_id = PROJECT_ID,
      timeline_us = math.floor(playheadUs),
      fps = 60,
    })
    if clip then
      emitAudioUi("audition", {
        clip_id = clip.id,
        timeline_us = math.floor(playheadUs),
        playing = false,
        mode = "stop",
        elapsed_ms = 0,
      })
    end
  end
end

local function auditionScrubAt(timelineUs, stopDelayMs)
  local now = mimita.app.now_ms()
  local t0 = now
  local result = refreshPreview(auditionEnabled)
  local clip = selectedAudioTimelineClip()
  if clip then
    local sync = mimita.video.editor({
      action = "audio_sync",
      project_id = PROJECT_ID,
      clip_id = clip.id,
      timeline_us = math.floor(timelineUs),
      fps = "60",
    })
    if type(sync) ~= "table" then sync = {} end
    local sourceSample = tonumber(sync.source_sample_index)
    local sourceUs = tonumber(sync.source_us)
    if sourceUs == nil and sourceSample ~= nil then
      sourceUs = math.floor((sourceSample * 1000000 + 24000) / 48000)
    end
    if sourceUs == nil then sourceUs = 0 end
    local outputFrame = tonumber(sync.video_frame_index)
    if outputFrame == nil then outputFrame = tonumber(sync.output_frame) or tonumber(result and result.output_frame) or 0 end
    emitAudioUi("audition", {
      clip_id = clip.id,
      timeline_us = math.floor(timelineUs),
      source_us = math.floor(sourceUs),
      output_frame = math.floor(outputFrame),
      audio_sample_index = tonumber(sync.audio_sample_index) or 0,
      source_sample_index = tonumber(sync.source_sample_index) or 0,
      sync_error = tonumber(sync.sync_error) or 0,
      playing = auditionEnabled and true or false,
      enabled = auditionEnabled,
      audio_ok = type(result) == "table" and result.audio_ok == true or false,
      audio_clip_id = type(result) == "table" and tostring(result.audio_clip_id or "") or "",
      mode = "scrub",
      elapsed_ms = math.max(0, mimita.app.now_ms() - t0),
    })
  end
  if auditionEnabled then
    auditionStopAtMs = now + (tonumber(stopDelayMs) or 300)
  end
end

local function refreshRecordings()
  local r = mimita.video.media({ action = "list_recordings" })
  if type(r) == "table" and r.ok and type(r.recordings) == "table" then
    c07.mediaRecordings = r.recordings
    c07.mediaRefreshCount = c07.mediaRefreshCount + 1
    lastAction = "recordings:" .. tostring(#c07.mediaRecordings)
    return true
  end
  lastAction = "recordings-failed:" .. tostring(type(r) == "table" and r.error or "unknown")
  return false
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
  if not hasTrack("audio2") then
    submitArgs("timeline.track", "", { timeline_id = "main", track_id = "audio2", kind = "audio" })
  end
  setupComplete = true
  refreshState()
  syncComposition()
  refreshPreview()
end

local function nextVideoClipIds()
  local maxClip = 0
  local maxSource = 0
  for _, clip in ipairs(timelineClips) do
    if clip.kind == "video" then
      local n = tonumber(string.match(tostring(clip.id), "^clip(%d+)$")) or 0
      if n > maxClip then maxClip = n end
    end
  end
  for id, _ in pairs(objects or {}) do
    local n = tonumber(string.match(tostring(id), "^clip(%d+)$")) or 0
    if n > maxClip then maxClip = n end
  end
  for id, _ in pairs((cachedState and cachedState.assets) or {}) do
    local n = tonumber(string.match(tostring(id), "^source(%d+)$")) or 0
    if n > maxSource then maxSource = n end
  end
  return "clip" .. tostring(maxClip + 1), "source" .. tostring(maxSource + 1)
end

local function importRecording(entry, source)
  source = source or "browser"
  if type(entry) ~= "table" or type(entry.path) ~= "string" or #entry.path == 0 then
    recordRejected("import", "recording path missing", "invalid-recording", "", "path")
    return false
  end
  local totalTicks = tonumber(entry.total_ticks) or 0
  local rate = tonumber(entry.tick_rate) or 60
  if rate <= 0 then rate = 60 end
  local schema = tonumber(entry.schema_version) or 0
  local complete = entry.complete == true
  if schema > 0 and schema < 2 then
    recordRejected("import", "legacy replay JSON is unsupported; import a schema-v2 .replaylog.jsonl", "unsupported-schema", "", "path")
    return false
  end
  if (entry.supported ~= nil and entry.supported ~= true) or not complete or totalTicks <= 0 then
    recordRejected("import", "recording is incomplete or unsupported", "unsupported-recording", "", "path")
    return false
  end
  local clipId, sourceId = nextVideoClipIds()
  local startUs = 0
  for _, c in ipairs(timelineClips) do
    if c.kind == "video" and c.timeline_end_us > startUs then startUs = c.timeline_end_us end
  end
  local durationUs = math.floor((totalTicks * 1000000 + math.floor(rate / 2)) / rate)
  if durationUs <= 0 then
    recordRejected("import", "recording duration is zero", "invalid-recording", clipId, "path")
    return false
  end
  local result = submit({
    operation_type = "import",
    target_object_id = clipId,
    args = {
      clip_id = clipId,
      source_id = sourceId,
      track_id = "video",
      path = entry.path,
      source_in_tick = 0,
      source_out_tick = totalTicks,
      start_us = startUs,
    },
  })
  if not (result and result.accepted) then
    lastAction = "import-failed:" .. tostring(lastError)
    return false
  end
  local tlResult = submit({
    operation_type = "timeline.clip",
    target_object_id = clipId,
    args = {
      timeline_id = "main",
      track_id = "video",
      clip_id = clipId,
      action = "add",
      source_start_us = 0,
      source_end_us = durationUs,
      timeline_start_us = startUs,
      timeline_end_us = startUs + durationUs,
    },
  })
  if not (tlResult and tlResult.accepted) then
    lastAction = "timeline-clip-failed:" .. tostring(lastError)
    return false
  end
  selectedReplay = {
    path = entry.path,
    name = tostring(entry.filename or entry.name or entry.path),
    total_ticks = totalTicks,
    tick_rate = rate,
  }
  selectedClipId = clipId
  if startUs + durationUs > totalDurationUs then totalDurationUs = startUs + durationUs end
  c07.clampTimelineView()
  refreshState()
  syncComposition()
  refreshPreview()
  lastAction = "imported:" .. selectedReplay.name
  mimita.notification.show({
    title = "MEDIA IMPORTED",
    message = selectedReplay.name .. " (" .. string.format("%.2f", durationUs / 1000000) .. "s)",
    duration_seconds = 2.5,
  })
  return true
end

local function importRecordingByPath(path, source)
  if type(path) ~= "string" or #path == 0 then
    recordRejected("import", "empty recording path", "invalid-recording", "", "path")
    return false
  end
  local meta = mimita.video.media({ action = "inspect", path = path })
  if type(meta) ~= "table" or not meta.ok then
    recordRejected("import", tostring(type(meta) == "table" and meta.error or "recordings inspect failed"), "unsupported-recording", "", "path")
    mimita.notification.show({
      title = "IMPORT REJECTED",
      message = tostring(type(meta) == "table" and meta.error or "unsupported recording"),
      duration_seconds = 3.0,
    })
    return false
  end
  if meta.media_type ~= "replay_stream" then
    recordRejected("import", "not a schema-v2 .replaylog.jsonl recording", "unsupported-recording", "", "path")
    return false
  end
  local ok = importRecording(meta, source or "path")
  refreshRecordings()
  return ok
end

local function importReplay(index)
  local entry = recentReplays[index]
  if not entry then
    lastAction = "no-replay-selected"
    return
  end
  importRecordingByPath(entry.path, "session")
end

local function importWav(path, source)
  source = source or "drop"
  if type(path) ~= "string" or #path == 0 then
    recordRejected("audio.import", "empty WAV path", "invalid-audio-import", "", "path")
    return false
  end
  local lower = string.lower(path)
  if string.sub(lower, -4) ~= ".wav" then
    recordRejected("audio.import", "WAV-first: only .wav import is supported", "unsupported-audio-format", "", "path")
    return false
  end
  local t0 = mimita.app.now_ms()
  local assetId, clipId = nextAudioIds()
  local result = submit({
    operation_type = "audio.import",
    target_object_id = assetId,
    args = { asset_id = assetId, path = path },
  })
  if not (result and result.accepted) then
    lastAction = "audio-import-failed:" .. tostring(lastError)
    return false
  end
  refreshState()
  local asset = audioAssetsState[assetId]
  local durationUs = asset and tonumber(asset.duration_us) or 0
  if durationUs <= 0 then durationUs = 1000000 end
  local startUs, trackId = audioPlacementFor(durationUs)
  local clipResult = submit({
    operation_type = "audio.clip",
    target_object_id = clipId,
    args = {
      action = "add",
      timeline_id = "main",
      clip_id = clipId,
      asset_id = assetId,
      track_id = trackId,
      source_start_us = 0,
      source_end_us = math.floor(durationUs),
      timeline_start_us = math.floor(startUs),
      volume = 1.0,
      fade_in_us = 0,
      fade_out_us = 0,
    },
  })
  if not (clipResult and clipResult.accepted) then
    lastAction = "audio-clip-failed:" .. tostring(lastError)
    return false
  end
  waveforms[assetId] = nil
  waveformShown[assetId] = nil
  waveformPending[assetId] = nil
  recentAudioPaths[#recentAudioPaths + 1] = path
  selectedAudioClipId = clipId
  pickerPathText = path
  refreshState()
  syncComposition()
  refreshPreview(false)
  local elapsed = math.max(0, mimita.app.now_ms() - t0)
  emitAudioUi("file.imported", {
    path = path,
    source = tostring(source),
    asset_id = assetId,
    clip_id = clipId,
    duration_us = math.floor(durationUs),
    track_id = trackId,
    timeline_start_us = math.floor(startUs),
    elapsed_ms = elapsed,
  })
  lastAction = "imported-wav:" .. tostring(assetId) .. "/" .. tostring(clipId) ..
    " " .. string.format("%.2f", durationUs / 1000000) .. "s @" .. string.format("%.2f", startUs / 1000000) .. "s"
  mimita.notification.show({
    title = "MUSIC IMPORTED",
    message = path,
    duration_seconds = 2.5,
  })
  return true
end

local function setClipRange(clip, newSourceStart, newSourceEnd, newTimelineStart, newTimelineEnd)
  if newSourceEnd <= newSourceStart or newTimelineEnd <= newTimelineStart then
    lastAction = "trim-rejected:empty-range"
    return false
  end
  local trimResult = submitArgs("timeline.clip", clip.id, {
    timeline_id = "main",
    track_id = clip.track_id,
    clip_id = clip.id,
    action = "trim",
    source_start_us = newSourceStart,
    source_end_us = newSourceEnd,
    timeline_start_us = newTimelineStart,
    timeline_end_us = newTimelineEnd,
  })
  if not (trimResult and trimResult.accepted) then
    lastAction = "trim-failed:" .. tostring(lastError)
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

local function ensureCameraObject()
  local existing = objects["camera-main"]
  if type(existing) == "table" and not existing.deleted and tostring(existing.type or "") == "camera" then
    return true
  end
  local result = submitArgs("create", "camera-main", {
    object_type = "camera",
    properties = {
      position = { c07.cameraPos.x, c07.cameraPos.y, c07.cameraPos.z },
      rotation = { c07.cameraPitch, c07.cameraRoll, c07.cameraYaw },
      fov = cameraFov,
    },
  })
  return result and result.accepted == true
end

local function quatNormalize(q)
  local len = math.sqrt(q.x * q.x + q.y * q.y + q.z * q.z + q.w * q.w)
  if len < 1e-9 then return { x = 0.0, y = 0.0, z = 0.0, w = 1.0 } end
  return { x = q.x / len, y = q.y / len, z = q.z / len, w = q.w / len }
end

local function quatMul(a, b)
  return {
    w = a.w * b.w - a.x * b.x - a.y * b.y - a.z * b.z,
    x = a.w * b.x + a.x * b.w + a.y * b.z - a.z * b.y,
    y = a.w * b.y - a.x * b.z + a.y * b.w + a.z * b.x,
    z = a.w * b.z + a.x * b.y - a.y * b.x + a.z * b.w,
  }
end

local function quatAxisAngle(ax, ay, az, degrees)
  local half = math.rad(degrees) * 0.5
  local s = math.sin(half)
  return { x = ax * s, y = ay * s, z = az * s, w = math.cos(half) }
end

local function quatRotateVec(q, vx, vy, vz)
  local rx = q.w * vx + q.y * vz - q.z * vy
  local ry = q.w * vy + q.z * vx - q.x * vz
  local rz = q.w * vz + q.x * vy - q.y * vx
  local rw = -q.x * vx - q.y * vy - q.z * vz
  local x = rx * q.w - rw * q.x - ry * q.z + rz * q.y
  local y = ry * q.w + rx * q.z - rw * q.y - rz * q.x
  local z = rz * q.w - rx * q.y + ry * q.x - rw * q.z
  return x, y, z
end

local function cameraEulerFromQuat(q)
  local fx, fy, fz = quatRotateVec(q, 0.0, 0.0, -1.0)
  local yaw = math.deg(math.atan2(fy, fx))
  local pitch = math.deg(math.asin(math.max(-1.0, math.min(1.0, fz))))
  local ux, uy, uz = quatRotateVec(q, 0.0, 1.0, 0.0)
  -- Project world up (0,0,1) into the camera right/up plane for roll display.
  local rx, ry, rz = quatRotateVec(q, 1.0, 0.0, 0.0)
  local roll = math.deg(math.atan2(ux * -ry + uy * rx, uz))
  return pitch, roll, yaw
end

local function cameraAtTime(timeUs)
  local pos = evaluatePropertyAt("camera-main", "transform.position", timeUs)
  local rot = evaluatePropertyAt("camera-main", "transform.rotation", timeUs)
  local fov = evaluatePropertyAt("camera-main", "fov", timeUs)
  local p = { x = c07.cameraPos.x, y = c07.cameraPos.y, z = c07.cameraPos.z }
  if type(pos) == "table" and #pos >= 3 then
    p = {
      x = tonumber(pos[1]) or p.x,
      y = tonumber(pos[2]) or p.y,
      z = tonumber(pos[3]) or p.z,
    }
  end
  local pitch, roll, yaw = c07.cameraPitch, c07.cameraRoll, c07.cameraYaw
  local q = { x = c07.cameraQuat.x, y = c07.cameraQuat.y, z = c07.cameraQuat.z, w = c07.cameraQuat.w }
  if type(rot) == "table" and #rot == 4 then
    local rq = {
      x = tonumber(rot[1]) or 0.0, y = tonumber(rot[2]) or 0.0,
      z = tonumber(rot[3]) or 0.0, w = tonumber(rot[4]) or 1.0,
    }
    if math.abs(rq.x) + math.abs(rq.y) + math.abs(rq.z) + math.abs(rq.w) > 1e-8 then
      q = quatNormalize(rq)
      pitch, roll, yaw = cameraEulerFromQuat(q)
    end
  elseif type(rot) == "table" and #rot >= 3 then
    pitch = tonumber(rot[1]) or pitch
    roll = tonumber(rot[2]) or roll
    yaw = tonumber(rot[3]) or yaw
    q = quatMul(quatAxisAngle(0, 0, 1, yaw), quatAxisAngle(1, 0, 0, pitch))
    q = quatNormalize(quatMul(q, quatAxisAngle(0, 0, 1, roll)))
  end
  if type(fov) == "number" then
    fov = math.max(1.0, math.min(179.0, fov))
  else
    fov = cameraFov
  end
  return p, pitch, roll, yaw, fov, q
end

local function setCameraTrack(property, propType, value, interpolation)
  refreshState()
  local timeUs = math.floor(playheadUs)
  if type(properties["camera-main/" .. property]) ~= "table" then
    submit({
      operation_type = "property.define",
      target_object_id = "camera-main",
      target_property = property,
      args = { type = propType },
    })
    refreshState()
  end
  local track = properties["camera-main/" .. property]
  local hasAtTime = false
  local existingId = ""
  if type(track) == "table" and type(track.keyframes) == "table" then
    for _, frame in ipairs(track.keyframes) do
      if math.floor(tonumber(frame.time_us) or -1) == timeUs then
        hasAtTime = true
        existingId = tostring(frame.id or "")
        break
      end
    end
  end
  local keyframeId = existingId ~= "" and existingId or (property .. "-" .. tostring(timeUs))
  local result = submit({
    operation_type = "property.keyframe",
    target_object_id = "camera-main",
    target_property = property,
    args = {
      action = hasAtTime and "update" or "insert",
      keyframe_id = keyframeId,
      time_us = timeUs,
      value = value,
      interpolation = interpolation or "linear",
    },
  })
  if result and result.accepted then
    mimita.video.editor({
      action = "camera_keyframed",
      project_id = PROJECT_ID,
      target_id = "camera-main",
      property = property,
      time_us = timeUs,
      value = value,
      interpolation = interpolation or "linear",
    })
    return true
  end
  return false
end

local function createCamera()
  if not ensureCameraObject() then
    lastAction = "camera-create-failed:" .. tostring(lastError)
    return false
  end
  ensureCameraProperty("camera-main", "transform.position", "position", { c07.cameraPos.x, c07.cameraPos.y, c07.cameraPos.z }, "linear")
  ensureCameraProperty("camera-main", "transform.rotation", "rotation",
    { c07.cameraQuat.x, c07.cameraQuat.y, c07.cameraQuat.z, c07.cameraQuat.w }, "quaternion_slerp")
  ensureCameraProperty("camera-main", "fov", "scalar", cameraFov, "linear")
  -- C04 camera FOV track owner: target_id = "camera-main", property = "fov".
  refreshState()
  cameraCreated = true
  c07.cameraMode = "independent"
  syncComposition()
  markPreviewDirty()
  refreshPreview()
  lastAction = "camera-created"
  return true
end

local function adjustCameraFov(delta)
  if not cameraCreated then
    if not createCamera() then return end
  end
  refreshState()
  local _, _, _, _, current = cameraAtTime(math.floor(playheadUs))
  local newValue = current + delta
  if newValue < 10 then newValue = 10 end
  if newValue > 170 then newValue = 170 end
  if setCameraTrack("fov", "scalar", newValue, "linear") then
    cameraFov = newValue
    c07.cameraMode = "independent"
    syncComposition()
    refreshState()
    markPreviewDirty()
    refreshPreview()
    lastAction = "camera-fov:" .. string.format("%.1f", newValue) .. "@" .. string.format("%.2f", playheadUs / 1000000) .. "s"
  end
end

local function adjustCameraPosition(dx, dy, dz)
  if not cameraCreated then
    if not createCamera() then return end
  end
  refreshState()
  local p = cameraAtTime(math.floor(playheadUs))
  local np = { x = p.x + dx, y = p.y + dy, z = p.z + dz }
  if setCameraTrack("transform.position", "position", { np.x, np.y, np.z }, "linear") then
    c07.cameraPos = np
    c07.cameraMode = "independent"
    syncComposition()
    preparePreviewRefresh()
    refreshState()
    refreshPreview()
    lastAction = string.format("camera-pos:%.2f,%.2f,%.2f@%.2fs", np.x, np.y, np.z, playheadUs / 1000000)
  end
end

local function adjustCameraRotation(dpitch, droll, dyaw)
  if not cameraCreated then
    if not createCamera() then return end
  end
  refreshState()
  local _, pitch, roll, yaw, _, q = cameraAtTime(math.floor(playheadUs))
  -- yaw around world Z (up), pitch around local right axis, roll around local
  -- view axis; all stored as a normalized C04 rotation quaternion.
  local nq = q
  if (dyaw or 0) ~= 0 then
    nq = quatMul(quatAxisAngle(0, 0, 1, dyaw), nq)
  end
  if (dpitch or 0) ~= 0 then
    nq = quatMul(nq, quatAxisAngle(1, 0, 0, dpitch))
  end
  if (droll or 0) ~= 0 then
    nq = quatMul(nq, quatAxisAngle(0, 0, 1, droll))
  end
  nq = quatNormalize(nq)
  if setCameraTrack("transform.rotation", "rotation",
      { nq.x, nq.y, nq.z, nq.w }, "quaternion_slerp") then
    c07.cameraQuat = nq
    c07.cameraMode = "independent"
    c07.cameraPitch, c07.cameraRoll, c07.cameraYaw = pitch + (dpitch or 0), roll + (droll or 0), yaw + (dyaw or 0)
    syncComposition()
    preparePreviewRefresh()
    refreshState()
    refreshPreview()
    lastAction = string.format("camera-rot:%.3f,%.3f,%.3f,%.3f@%.2fs",
      nq.x, nq.y, nq.z, nq.w, playheadUs / 1000000)
  end
end

local function keyframeCameraPose()
  if not cameraCreated then
    if not createCamera() then return end
  end
  refreshState()
  local p, pitch, roll, yaw, fov, q = cameraAtTime(math.floor(playheadUs))
  local ok1 = setCameraTrack("transform.position", "position", { p.x, p.y, p.z }, "linear")
  local ok2 = setCameraTrack("transform.rotation", "rotation",
    { q.x, q.y, q.z, q.w }, "quaternion_slerp")
  local ok3 = setCameraTrack("fov", "scalar", fov, "linear")
  if ok1 or ok2 or ok3 then
    c07.cameraPos, c07.cameraPitch, c07.cameraRoll, c07.cameraYaw, cameraFov, c07.cameraQuat = p, pitch, roll, yaw, fov, q
    c07.cameraMode = "independent"
    syncComposition()
    preparePreviewRefresh()
    refreshState()
    refreshPreview()
    lastAction = string.format("camera-pose-keyframed@%.2fs", playheadUs / 1000000)
  end
end

local function useRecordedCamera()
  local clip = nil
  for _, c in ipairs(timelineClips) do
    if c.kind == "video" and (c.id == selectedClipId or clip == nil) and
       playheadUs >= c.timeline_start_us and playheadUs <= c.timeline_end_us then
      clip = c
      if c.id == selectedClipId then break end
    end
  end
  if not clip then clip = firstVideoClip() end
  if not clip then
    recordRejected("camera-main", "import a replay clip before using the recorded camera", "clip-missing", "camera-main", "transform.position")
    return
  end
  local path = selectedReplay and tostring(selectedReplay.path or "") or ""
  if path == "" then
    local obj = objects[clip.id]
    local props = type(obj) == "table" and obj.properties or {}
    local sid = tostring(props.source_id or "")
    local asset = cachedState.assets and cachedState.assets[sid] or nil
    if type(asset) == "table" then
      path = tostring(asset.path or asset.source_path or "")
    end
  end
  if path == "" then
    recordRejected("camera-main", "replay path unavailable for recorded camera", "source-missing", "camera-main", "transform.position")
    return
  end
  local rate = selectedReplay and tonumber(selectedReplay.tick_rate) or 60
  if rate <= 0 then rate = 60 end
  local clampedTl = math.max(clip.timeline_start_us, math.min(clip.timeline_end_us, math.floor(playheadUs)))
  local sourceUs = math.max(0, clip.source_start_us + (clampedTl - clip.timeline_start_us))
  local tick = sourceUs * rate / 1000000
  local r = mimita.video.preview({
    action = "recorded_camera",
    project_id = PROJECT_ID,
    replay_path = path,
    tick = tick,
  })
  if type(r) ~= "table" or not r.ok then
    recordRejected("camera-main", tostring(type(r) == "table" and r.error or "recorded camera unavailable"), "recorded-camera-failed", "camera-main", "transform.position")
    return
  end
  c07.cameraPos = {
    x = tonumber(r.camera_pos_x) or c07.cameraPos.x,
    y = tonumber(r.camera_pos_y) or c07.cameraPos.y,
    z = tonumber(r.camera_pos_z) or c07.cameraPos.z,
  }
  c07.cameraPitch = tonumber(r.camera_pitch) or 0.0
  c07.cameraRoll = tonumber(r.camera_roll) or 0.0
  c07.cameraYaw = tonumber(r.camera_yaw) or 0.0
  cameraFov = math.max(10.0, math.min(170.0, tonumber(r.camera_fov) or 70.0))
  local rq = {
    x = tonumber(r.camera_quat_x) or 0.0,
    y = tonumber(r.camera_quat_y) or 0.0,
    z = tonumber(r.camera_quat_z) or 0.0,
    w = tonumber(r.camera_quat_w) or 1.0,
  }
  if math.abs(rq.x) + math.abs(rq.y) + math.abs(rq.z) + math.abs(rq.w) < 1e-8 then
    rq = { x = 0.0, y = 0.0, z = 0.0, w = 1.0 }
  end
  c07.cameraQuat = quatNormalize(rq)
  c07.cameraSourceLabel = "recorded"
  if not cameraCreated then
    if createCamera() then
      refreshState()
    end
  end
  local okPos = setCameraTrack("transform.position", "position", { c07.cameraPos.x, c07.cameraPos.y, c07.cameraPos.z }, "linear")
  local okRot = setCameraTrack("transform.rotation", "rotation",
    { c07.cameraQuat.x, c07.cameraQuat.y, c07.cameraQuat.z, c07.cameraQuat.w }, "quaternion_slerp")
  local okFov = setCameraTrack("fov", "scalar", cameraFov, "linear")
  if okPos or okRot or okFov then
    c07.cameraMode = "independent"
    if c07.worldOpen then
      c07.worldCall("replay.world.camera_activate", { camera_id = "camera-main" })
    end
    syncComposition()
    preparePreviewRefresh()
    refreshState()
    refreshPreview()
    lastAction = string.format("camera-recorded:tick=%.2f pos=%.2f,%.2f,%.2f", tick, c07.cameraPos.x, c07.cameraPos.y, c07.cameraPos.z)
    mimita.notification.show({
      title = "RECORDED CAMERA",
      message = string.format("tick %.1f  FOV %.1f  yaw %.1f pitch %.1f", tick, cameraFov, c07.cameraYaw, c07.cameraPitch),
      duration_seconds = 2.0,
    })
  end
end

c07.resolveReplayPath = function()
  local clip = firstVideoClip()
  local path = selectedReplay and tostring(selectedReplay.path or "") or ""
  if path == "" and clip then
    local obj = objects[clip.id]
    local props = type(obj) == "table" and obj.properties or {}
    local sid = tostring(props.source_id or "")
    local asset = cachedState.assets and cachedState.assets[sid] or nil
    if type(asset) == "table" then
      path = tostring(asset.path or asset.source_path or "")
    end
  end
  return path, clip
end

c07.sourceTickAtPlayhead = function()
  local clip = firstVideoClip()
  if not clip then return 0.0 end
  for _, c in ipairs(timelineClips) do
    if c.kind == "video" and playheadUs >= c.timeline_start_us and playheadUs <= c.timeline_end_us then
      clip = c
      break
    end
  end
  local rate = selectedReplay and tonumber(selectedReplay.tick_rate) or 60
  if rate <= 0 then rate = 60 end
  local tl = math.max(clip.timeline_start_us, math.min(clip.timeline_end_us, math.floor(playheadUs)))
  local sourceUs = math.max(0, clip.source_start_us + (tl - clip.timeline_start_us))
  return sourceUs * rate / 1000000
end

c07.worldCall = function(operation, options)
  local r = mimita.video.editor({
    action = "world_call", project_id = PROJECT_ID,
    operation = operation, options = options or {},
  })
  if type(r) == "table" and r.ok then return r end
  c07.worldStatus = "world error: " .. tostring(type(r) == "table" and r.error or "failed")
  lastAction = c07.worldStatus
  return nil
end

c07.syncWorldTick = function()
  if not c07.worldOpen then return end
  c07.worldCall("replay.world.seek", { tick = c07.sourceTickAtPlayhead() })
end

c07.findSelectedObjectPosition = function(state)
  local obj = c07.worldObjects[c07.worldSelected]
  if type(obj) ~= "table" or type(state) ~= "table" then return c07.worldPosition end
  local actors = state.actors
  if type(actors) ~= "table" then return c07.worldPosition end
  local address = tostring(obj.address or "")
  local id = tostring(obj.id or "")
  for _, a in ipairs(actors) do
    if type(a) == "table" and (tostring(a.address or "") == address or tostring(a.id or "") == id) then
      local p = a.position or {}
      if type(p) == "table" then
        return { x = tonumber(p[1]) or 0.0, y = tonumber(p[2]) or 0.0, z = tonumber(p[3]) or 0.0 }
      end
    end
  end
  return c07.worldPosition
end

c07.loadSelectedWorldObject = function()
  local obj = c07.worldObjects[c07.worldSelected]
  if type(obj) ~= "table" then
    c07.worldStatus = "no objects selected"
    return
  end
  if c07.worldOpen then
    local state = c07.worldCall("replay.world.reconstruct", { tick = c07.sourceTickAtPlayhead() })
    if state then c07.worldPosition = c07.findSelectedObjectPosition(state) end
  end
  c07.worldVisible = true
  c07.worldStatus = string.format("%s %s pos %.2f,%.2f,%.2f",
    tostring(obj.kind or "object"), tostring(obj.name or obj.id or ""),
    c07.worldPosition.x, c07.worldPosition.y, c07.worldPosition.z)
  lastAction = "world-selected:" .. tostring(obj.id or "")
end

c07.refreshWorldObjects = function()
  local r = c07.worldCall("replay.world.objects", {})
  if not r then return end
  local list = r.objects
  if type(list) ~= "table" then list = {} end
  c07.worldObjects = list
  if c07.worldSelected > #list then c07.worldSelected = #list end
  if c07.worldSelected < 1 then c07.worldSelected = 1 end
  if #list > 0 then c07.loadSelectedWorldObject() end
  c07.worldStatus = string.format("objects %d/%d | %s", c07.worldSelected, #list, c07.worldStatus)
  lastAction = "world-objects:" .. tostring(#list)
end

c07.openWorldSession = function()
  local path = c07.resolveReplayPath()
  if path == "" then
    c07.worldStatus = "no schema-v2 recording selected"
    lastAction = c07.worldStatus
    return false
  end
  local r = c07.worldCall("replay.world.open", {
    project_id = PROJECT_ID, replay_path = path, create = true,
  })
  if not r then return false end
  c07.worldOpen = true
  c07.worldStatus = "C06 world session open"
  lastAction = "world-opened"
  c07.refreshWorldObjects()
  return true
end

c07.nudgeWorldObject = function(dx, dy, dz)
  if not c07.worldOpen then c07.openWorldSession() end
  local obj = c07.worldObjects[c07.worldSelected]
  if type(obj) ~= "table" then
    c07.worldStatus = "open world and select an object first"
    return
  end
  c07.syncWorldTick()
  local p = {
    x = c07.worldPosition.x + dx, y = c07.worldPosition.y + dy,
    z = c07.worldPosition.z + dz,
  }
  local r = c07.worldCall("replay.world.override", {
    target_id = tostring(obj.address or obj.id or ""),
    property = "position", value = { p.x, p.y, p.z },
    interpolation = "constant", author = "local",
  })
  if r then
    c07.worldPosition = p
    c07.worldStatus = string.format("%s pos %.2f,%.2f,%.2f",
      tostring(obj.name or obj.id or obj.kind or "obj"), p.x, p.y, p.z)
    preparePreviewRefresh()
    refreshPreview()
    lastAction = "world-override-pos:" .. tostring(obj.id or "")
  end
end

c07.toggleWorldVisibility = function()
  if not c07.worldOpen then c07.openWorldSession() end
  local obj = c07.worldObjects[c07.worldSelected]
  if type(obj) ~= "table" then return end
  c07.syncWorldTick()
  c07.worldVisible = not c07.worldVisible
  local r = c07.worldCall("replay.world.override", {
    target_id = tostring(obj.address or obj.id or ""),
    property = "visible", value = c07.worldVisible,
    interpolation = "constant", author = "local",
  })
  if r then
    c07.worldStatus = string.format("%s visible=%s", tostring(obj.name or obj.id or "obj"),
      c07.worldVisible and "true" or "false")
    preparePreviewRefresh()
    refreshPreview()
    lastAction = "world-override-visible:" .. tostring(c07.worldVisible)
  end
end

c07.trackSelectedWorldObject = function()
  if not c07.worldOpen then c07.openWorldSession() end
  local obj = c07.worldObjects[c07.worldSelected]
  if type(obj) ~= "table" then return end
  if not cameraCreated then createCamera() end
  c07.syncWorldTick()
  local r = c07.worldCall("replay.world.camera_track", {
    camera_id = "camera-main",
    target_id = tostring(obj.address or obj.id or ""),
    offset = { 0.0, 0.0, 4.0 }, author = "local",
  })
  if r then
    c07.worldStatus = "tracking " .. tostring(obj.name or obj.id or "")
    preparePreviewRefresh()
    refreshPreview()
    lastAction = "world-track:" .. tostring(obj.id or "")
  end
end

c07.activateCameraMode = function(mode)
  if mode == "recorded" then
    c07.cameraMode = "recorded"
    if c07.worldOpen then
      c07.worldCall("replay.world.camera_activate", { camera_id = "recorded" })
    end
    c07.worldStatus = "camera: recorded"
  else
    if not cameraCreated then createCamera() end
    c07.cameraMode = "independent"
    if c07.worldOpen then
      c07.worldCall("replay.world.camera_activate", { camera_id = "camera-main" })
    end
    c07.worldStatus = "camera: camera-main"
  end
  syncComposition()
  preparePreviewRefresh()
  refreshPreview()
  lastAction = "camera-mode:" .. tostring(mode)
end

c07.toggleFlyMode = function()
  c07.flyMode = not c07.flyMode
  c07.lookDragging = false
  if c07.flyMode then
    if c07.cameraMode ~= "independent" then
      c07.cameraMode = "independent"
      syncComposition()
    end
    c07.worldStatus = "fly ON: WASD/QE move, drag preview to look"
  else
    c07.worldStatus = "fly OFF"
  end
  lastAction = c07.flyMode and "fly-on" or "fly-off"
end

c07.updateFlyCamera = function(nowMs, cursorX, cursorY, mouseNow, mouseEdge)
  if not c07.flyMode or pickerOpen or exportOverlayOpen then
    c07.lookDragging = false
    return
  end
  if not cameraCreated then createCamera() end
  local inPreview = cursorX >= 444 and cursorX <= 1064 and cursorY >= 166 and cursorY <= 515
  if mouseNow and inPreview then
    if mouseEdge then
      c07.lookDragging = true
      c07.lookLastX = cursorX
      c07.lookLastY = cursorY
    end
  elseif not mouseNow then
    c07.lookDragging = false
  end
  if nowMs - c07.flyLastMs < 80 then return end
  c07.flyLastMs = nowMs
  local fwd = (mimita.input.key_down("w") and 1 or 0) - (mimita.input.key_down("s") and 1 or 0)
  local right = (mimita.input.key_down("d") and 1 or 0) - (mimita.input.key_down("a") and 1 or 0)
  local up = (mimita.input.key_down("e") and 1 or 0) - (mimita.input.key_down("q") and 1 or 0)
  local flyDyaw, flyDpitch = 0.0, 0.0
  if fwd ~= 0 or right ~= 0 or up ~= 0 then
    local fx, fy, fz = quatRotateVec(c07.cameraQuat, 0, 0, -1)
    local rx, ry, rz = quatRotateVec(c07.cameraQuat, 1, 0, 0)
    local step = 4.0 * 0.08
    local dx = (fx * fwd + rx * right) * step
    local dy = (fy * fwd + ry * right) * step
    local dz = (fz * fwd) * step + up * step
    adjustCameraPosition(dx, dy, dz)
  end
  if c07.lookDragging and mouseNow then
    local ldx = cursorX - c07.lookLastX
    local ldy = cursorY - c07.lookLastY
    if math.abs(ldx) > 0.5 or math.abs(ldy) > 0.5 then
      c07.lookLastX = cursorX
      c07.lookLastY = cursorY
      flyDyaw = -ldx * 0.20
      flyDpitch = -ldy * 0.15
      adjustCameraRotation(flyDpitch, 0.0, flyDyaw)
    end
  end
  if c07.worldOpen and (fwd ~= 0 or right ~= 0 or up ~= 0 or flyDyaw ~= 0 or flyDpitch ~= 0) then
    c07.worldCall("replay.world.fly", {
      action = "input", forward = fwd, right = right, up = up,
      dt = 0.08, dyaw = flyDyaw, dpitch = flyDpitch, droll = 0.0,
    })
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

local function emitExportSettings()
  mimita.video.editor({
    action = "ui_event",
    project_id = PROJECT_ID,
    kind = "export_settings_changed",
    fields = {
      width = c07.exportWidth, height = c07.exportHeight, fps = c07.exportFps,
      container = c07.exportContainer, crf = c07.exportCrf,
      include_audio = c07.exportAudio, output_path = c07.exportPathText,
    },
  })
end

local function startExport()
  syncComposition()
  local payload = {
    action = "start",
    project_id = PROJECT_ID,
    width = c07.exportWidth,
    height = c07.exportHeight,
    fps = c07.exportFps,
    container = c07.exportContainer,
    crf = c07.exportCrf,
    include_audio = c07.exportAudio,
  }
  if c07.exportPathText ~= "" then payload.output_path = c07.exportPathText end
  local result = mimita.video.export(payload)
  if result and result.ok then
    exportStarted = true
    exportFinished = false
    exportSuccess = false
    c07.exportCancelRequested = false
    exportPath = ""
    exportStatus = result
    lastAction = "export-started:" .. tostring(result.job_id or "")
  else
    lastAction = "export-failed:" .. tostring(result and result.error or "unknown")
  end
end

local function cancelExport()
  local status = mimita.video.export({ action = "cancel", project_id = PROJECT_ID })
  c07.exportCancelRequested = true
  mimita.video.editor({
    action = "ui_event",
    project_id = PROJECT_ID,
    kind = "export_cancel_requested",
    fields = { requested = status and status.ok == true or false },
  })
  if status and status.ok then
    lastAction = "export-cancel-requested"
  else
    lastAction = "export-cancel-failed:" .. tostring(status and status.error or "unknown")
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
    local lower = string.lower(first)
    if #lower >= 15 and string.sub(lower, -15) == ".replaylog.jsonl" then
      c07.pendingReplayDrop = first
    else
      pendingWavDrop = first
    end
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
    refreshRecordings()
    lastAction = "project-ready"
  end
  if not setupComplete then
    ensureProjectSetup()
  end
  updatePlayback(dt)
  requestWaveformIfNeeded()
  stopAuditionIfNeeded(nowMs)
  c07.clampTimelineView()

  local shortcutMarker = mimita.input.key_pressed("m") == true
  local shortcutSave = mimita.input.key_down("ctrl") and mimita.input.key_pressed("s") == true
  if shortcutMarker and not pickerOpen and not c07.exportOverlayOpen then
    mimita.video.editor({
      action = "ui_event", project_id = PROJECT_ID, kind = "marker_shortcut",
      fields = { key = "M", timeline_us = math.floor(playheadUs) },
    })
    addMarker()
  end
  if shortcutSave then
    mimita.video.editor({
      action = "ui_event", project_id = PROJECT_ID, kind = "save_shortcut",
      fields = { key = "Ctrl+S", revision = projectRevision },
    })
    explicitSave()
  end

  -- Non-blocking real 3D inline preview: poll a pending provider request every
  -- tick and issue a fresh request when the playhead/composition changes.
  if queryFound and firstVideoClip() ~= nil and not playing and not (exportStarted and not exportFinished) then
    local nowPreviewMs = nowMs
    local wantRequest = c07.previewFramePending
    if not c07.previewFramePending then
      local deltaUs = c07.previewFrameInfo and math.abs(playheadUs - (c07.previewLastRequestUs or playheadUs)) or 99999999
      local cooldownDone = (nowPreviewMs - c07.previewLastRequestMs) >= (playing and 120 or 0)
      if c07.previewFrameError ~= "" and (nowPreviewMs - c07.previewLastRequestMs) < 2000 then
        cooldownDone = false
      end
      if c07.previewFrameDirty or c07.previewFramePath == "" or deltaUs >= 34000 then
        if cooldownDone then wantRequest = true end
      end
    end
    if wantRequest then
      local force = c07.previewFrameDirty
      local previewTimelineUs = math.min(math.floor(playheadUs),
        previewCompositionMaxUs())
      local r = mimita.video.preview({
        action = "frame",
        project_id = PROJECT_ID,
        timeline_us = previewTimelineUs,
        width = 640,
        height = 360,
        force = force,
        edit_epoch = tonumber(c07.previewDirtyEpoch) or 0,
      })
      if type(r) == "table" then
        if r.ok and r.ready and type(r.path) == "string" and #r.path > 0 then
          c07.previewFramePath = r.path
          c07.previewFrameInfo = r
          c07.previewFrameError = ""
          c07.previewFramePending = false
          c07.previewFrameDirty = false
          c07.previewLastRequestUs = tonumber(r.timeline_us) or math.floor(playheadUs)
          c07.previewLastRequestMs = nowPreviewMs
          lastAction = "preview-frame:" .. tostring(r.source_tick or "")
        elseif r.ok and r.pending then
          c07.previewFramePending = true
          c07.previewFrameError = ""
          c07.previewLastRequestMs = nowPreviewMs
        else
          c07.previewFramePending = false
          c07.previewFrameError = tostring(r.error or r.error_code or "preview-frame-failed")
          c07.previewLastRequestMs = nowPreviewMs
          c07.previewFrameDirty = false
          lastAction = "preview-frame-error:" .. c07.previewFrameError
        end
      end
    end
  end

  local cursorInfo = mimita.input.cursor()
  local cursorX = tonumber(cursorInfo and cursorInfo.x) or lastPointerX or 0
  local cursorY = tonumber(cursorInfo and cursorInfo.y) or lastPointerY or 0
  lastPointerX = cursorX
  lastPointerY = cursorY
  local mouseNow = mimita.input.mouse_down(0) == true
  local mouseEdge = mouseNow and not prevMouseDown
  c07.updateFlyCamera(nowMs, cursorX, cursorY, mouseNow, mouseEdge)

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
    font_role = "body",
  })

  mimita.gui.panel({ id = "header", x = 52, y = 64, w = 1816, h = 54,
    color = { r = 0.09, g = 0.10, b = 0.14, a = 0.95 } })
  mimita.gui.label({ id = "title", text = PROJECT_TITLE,
    x = 68, y = 76, font_role = "body", text_color = { r = 0.95, g = 0.97, b = 1.0, a = 1 } })
  mimita.gui.label({ id = "settings", text = "1920x1080  |  60 FPS  |  rev " .. tostring(projectRevision),
    x = 720, y = 79, font_role = "body", text_color = { r = 0.64, g = 0.78, b = 0.94, a = 1 } })

  local saveBtn = mimita.gui.button({ id = "saveButton", text = "Save", x = 1120, y = 74, w = 86, h = 34,
    color = { r = 0.18, g = 0.34, b = 0.54, a = 1 }, font_role = "body" })
  local reopenBtn = mimita.gui.button({ id = "reopenButton", text = "Reopen", x = 1214, y = 74, w = 96, h = 34,
    color = { r = 0.20, g = 0.32, b = 0.50, a = 1 }, font_role = "body" })
  local playBtn = mimita.gui.button({ id = "playButton", text = playing and "Pause" or "Play", x = 1318, y = 74, w = 84, h = 34,
    color = { r = 0.16, g = 0.42, b = 0.30, a = 1 }, font_role = "body" })
  local pauseBtn = mimita.gui.button({ id = "pauseButton", text = "Pause", x = 1410, y = 74, w = 84, h = 34,
    color = { r = 0.30, g = 0.28, b = 0.22, a = 1 }, font_role = "body" })
  local exportBtn = mimita.gui.button({ id = "exportButton", text = "Export", x = 1502, y = 74, w = 96, h = 34,
    color = { r = 0.48, g = 0.24, b = 0.42, a = 1 }, font_role = "body" })
  local openOutBtn = mimita.gui.button({ id = "openOutputButton", text = "Open Output", x = 1606, y = 74, w = 110, h = 34,
    color = { r = 0.26, g = 0.34, b = 0.44, a = 1 }, font_role = "label" })
  local backBtn = mimita.gui.button({ id = "backButton", text = "Menu", x = 1724, y = 74, w = 128, h = 34,
    color = { r = 0.44, g = 0.20, b = 0.20, a = 1 }, font_role = "body" })
  clicked.save = saveBtn.clicked
  clicked.reopen = reopenBtn.clicked
  clicked.play = playBtn.clicked
  clicked.pause = pauseBtn.clicked
  clicked.export = exportBtn.clicked
  clicked.openOutput = openOutBtn.clicked
  clicked.back = backBtn.clicked

  -- Left media browser (schema-v2 .replaylog.jsonl recordings + WAV drop).
  mimita.gui.panel({ id = "mediaPanel", x = 52, y = 126, w = 360, h = 480,
    color = { r = 0.075, g = 0.085, b = 0.115, a = 0.95 } })
  mimita.gui.label({ id = "mediaTitle", text = "MEDIA BROWSER - SCHEMA-V2 REPLAYS",
    x = 66, y = 134, font_role = "body", text_color = { r = 0.72, g = 0.86, b = 1.0, a = 1 } })
  local refreshMediaBtn = mimita.gui.button({ id = "mediaRefreshButton", text = "Refresh",
    x = 64, y = 156, w = 92, h = 28, color = { r = 0.18, g = 0.32, b = 0.48, a = 1 }, font_role = "label" })
  local openReplayBtn = mimita.gui.button({ id = "openReplayButton", text = "Open Replay...",
    x = 160, y = 156, w = 132, h = 28, color = { r = 0.20, g = 0.36, b = 0.52, a = 1 }, font_role = "label" })
  local importMusicBtn = mimita.gui.button({ id = "mediaImportMusicButton", text = "Import Music",
    x = 296, y = 156, w = 104, h = 28, color = { r = 0.20, g = 0.44, b = 0.40, a = 1 }, font_role = "label" })
  clicked.mediaRefresh = refreshMediaBtn.clicked
  clicked.openReplay = openReplayBtn.clicked
  clicked.importMusic = importMusicBtn.clicked
  local recordingRows = 4
  for i = 1, recordingRows do
    local entry = c07.mediaRecordings[i]
    if type(entry) == "table" then
      local supported = entry.supported ~= false and entry.complete ~= false and (tonumber(entry.total_ticks) or 0) > 0
      local label = tostring(entry.filename or entry.name or entry.path or ("recording " .. tostring(i)))
      if #label > 28 then label = string.sub(label, 1, 25) .. "..." end
      local row = mimita.gui.button({
        id = "recordingRow" .. tostring(i),
        text = tostring(i) .. ". " .. label,
        x = 64, y = 190 + (i - 1) * 56, w = 336, h = 26,
        color = supported and { r = 0.15, g = 0.23, b = 0.34, a = 1 } or { r = 0.25, g = 0.17, b = 0.17, a = 1 },
        font_role = "label",
      })
      if row.clicked then clicked["recordingRow" .. tostring(i)] = true end
      local metaText = ""
      if type(entry.error) == "string" and #entry.error > 0 then
        metaText = "unsupported: " .. entry.error
      else
        local durSec = tonumber(entry.duration_ms) and (tonumber(entry.duration_ms) / 1000) or 0
        local created = tostring(entry.created_utc or entry.modified_utc or "")
        if #created > 16 then created = string.sub(created, 1, 16) end
        local unsupportedCount = type(entry.categories_unsupported) == "table" and #entry.categories_unsupported or 0
        local status = supported and "OK" or "incomplete"
        if unsupportedCount > 0 then status = status .. " unsupported:" .. tostring(unsupportedCount) end
        metaText = string.format("%.1fs | %.2f MB | %s | %s", durSec, (tonumber(entry.size_bytes) or 0) / (1024 * 1024), created, status)
      end
      mimita.gui.label({ id = "recordingMeta" .. tostring(i), text = metaText,
        x = 68, y = 218 + (i - 1) * 56, w = 328, font_role = "small",
        text_color = supported and { r = 0.70, g = 0.84, b = 0.92, a = 1 } or { r = 0.90, g = 0.64, b = 0.58, a = 1 } })
    end
  end
  if #c07.mediaRecordings == 0 then
    mimita.gui.label({ id = "noReplays", text = "No schema-v2 recordings yet. Record gameplay with record_start / record_stop, then Refresh.",
      x = 68, y = 196, w = 328, font_role = "label", text_color = { r = 0.8, g = 0.62, b = 0.55, a = 1 } })
  elseif #c07.mediaRecordings > recordingRows then
    mimita.gui.label({ id = "mediaMore", text = "+" .. tostring(#c07.mediaRecordings - recordingRows) .. " more (use Open Replay...)",
      x = 68, y = 404, font_role = "small", text_color = { r = 0.68, g = 0.78, b = 0.90, a = 1 } })
  end
  mimita.gui.label({ id = "mediaCountLabel",
    text = string.format("Listed %d recordings (refresh #%d) - row click appends a video clip", #c07.mediaRecordings, c07.mediaRefreshCount),
    x = 66, y = 416, w = 336, font_role = "small", text_color = { r = 0.64, g = 0.74, b = 0.88, a = 1 } })
  mimita.gui.panel({ id = "dropBg", x = dropTargetX, y = dropTargetY, w = dropTargetW, h = dropTargetH,
    color = { r = 0.10, g = 0.15, b = 0.16, a = 0.95 } })
  mimita.gui.drop_target({ id = "mediaDrop", x = dropTargetX, y = dropTargetY, w = dropTargetW, h = dropTargetH })
  mimita.gui.label({ id = "dropLabel", text = "Drop .replaylog.jsonl or WAV here",
    x = 76, y = 458, font_role = "label", text_color = { r = 0.66, g = 0.94, b = 0.78, a = 1 } })
  local audioAssetId = ""
  if selectedAudioClipId ~= "" and audioClipsState[selectedAudioClipId] then
    audioAssetId = tostring(audioClipsState[selectedAudioClipId].asset_id or "")
  end
  local asset = audioAssetId ~= "" and audioAssetsState[audioAssetId] or nil
  local musicText = "No music imported"
  if type(asset) == "table" then
    musicText = string.format("Music: %s | %.2fs", tostring(asset.filename or audioAssetId), (tonumber(asset.duration_us) or 0) / 1000000)
  end
  mimita.gui.label({ id = "musicInfo", text = musicText, x = 66, y = 500, w = 336, font_role = "label",
    text_color = { r = 0.80, g = 0.86, b = 0.95, a = 1 } })
  local markerText = "M: markers " .. tostring(#timelineMarkers)
  for i, marker in ipairs(timelineMarkers) do
    if i > 4 then markerText = markerText .. " ..." break end
    markerText = markerText .. "," .. string.format(" %.2fs", (tonumber(marker.time_us) or 0) / 1000000)
  end
  mimita.gui.label({ id = "markerInfo", text = markerText, x = 66, y = 522, w = 336, font_role = "label",
    text_color = { r = 0.90, g = 0.84, b = 0.70, a = 1 } })
  local clip = firstVideoClip()
  local clipCount = 0
  for _, c in ipairs(timelineClips) do if c.kind == "video" then clipCount = clipCount + 1 end end
  local clipText = "No video clip on timeline"
  if clip then
    clipText = string.format("V clips %d | sel %s | trim %.2f-%.2fs | zoom %.2fx", clipCount, tostring(selectedClipId ~= "" and selectedClipId or clip.id),
      (tonumber(clip.source_start_us) or 0) / 1000000, (tonumber(clip.source_end_us) or 0) / 1000000, c07.timelineZoom)
  end
  mimita.gui.label({ id = "clipInfo", text = clipText, x = 66, y = 544, w = 336, font_role = "small",
    text_color = { r = 0.80, g = 0.86, b = 0.95, a = 1 } })
  local selectedRecording = selectedReplay and tostring(selectedReplay.name or "") or ""
  mimita.gui.label({ id = "mediaSelectedLabel", text = "Selected: " .. (selectedRecording ~= "" and selectedRecording or "-"),
    x = 66, y = 568, w = 336, font_role = "small", text_color = { r = 0.74, g = 0.88, b = 0.78, a = 1 } })

  -- Center preview: real 3D inline image from async C09 frame provider.
  mimita.gui.panel({ id = "previewPanel", x = 424, y = 126, w = 1020, h = 480,
    color = { r = 0.065, g = 0.075, b = 0.10, a = 0.95 } })
  mimita.gui.label({ id = "previewTitle", text = "REAL 3D PREVIEW (C06/C09 FRAME PROVIDER)",
    x = 440, y = 136, font_role = "body", text_color = { r = 0.72, g = 0.86, b = 1.0, a = 1 } })
  mimita.gui.panel({ id = "previewScreen", x = 444, y = 166, w = 620, h = 349,
    color = { r = 0.025, g = 0.04, b = 0.07, a = 1.0 } })
  if c07.previewFramePath ~= "" then
    mimita.gui.image({ id = "previewImage", x = 444, y = 166, w = 620, h = 349,
      path = c07.previewFramePath, reload = true })
  else
    mimita.gui.label({ id = "previewPlaceholder",
      text = c07.previewFrameError ~= "" and ("No 3D preview frame: " .. c07.previewFrameError) or "Rendering 3D preview frame...",
      x = 464, y = 320, w = 580, font_role = "label", text_color = { r = 0.72, g = 0.82, b = 0.95, a = 1 } })
  end
  local progress = 0
  if totalDurationUs > 0 then progress = playheadUs / totalDurationUs end
  if progress < 0 then progress = 0 end
  if progress > 1 then progress = 1 end
  mimita.gui.draw_rect({ id = "previewProgress", x = 444, y = 524, w = 620, h = 10,
    color = { r = 0.24, g = 0.30, b = 0.42, a = 1 } })
  local fillW = math.floor(620 * progress)
  if fillW > 2 then
    mimita.gui.draw_rect({ id = "previewProgressFill", x = 444, y = 524, w = fillW, h = 10,
      color = { r = 0.28, g = 0.62, b = 0.96, a = 1 } })
  end
  local previewLine = "TL " .. fmtTime(playheadUs) .. " / " .. fmtTime(totalDurationUs) .. "s"
  if previewInfo and previewInfo.ok then
    previewLine = previewLine .. " | src " .. tostring(previewInfo.source_time or "") .. " | clip " .. tostring(previewInfo.clip_id or "-")
  elseif previewInfo and previewInfo.error then
    previewLine = previewLine .. " | " .. tostring(previewInfo.error)
  end
  mimita.gui.label({ id = "previewTime", text = previewLine,
    x = 444, y = 542, w = 620, font_role = "label", text_color = { r = 0.90, g = 0.95, b = 1.0, a = 1 } })
  local frameStats = "Frame: pending"
  if type(c07.previewFrameInfo) == "table" then
    frameStats = string.format("Frame: %sx%s tick %s | nonblack %s | colors %s | luma %.1f | %.0fms",
      tostring(c07.previewFrameInfo.width or 640), tostring(c07.previewFrameInfo.height or 360),
      tostring(c07.previewFrameInfo.source_tick or "?"), tostring(c07.previewFrameInfo.non_black_pixels or "?"),
      tostring(c07.previewFrameInfo.distinct_colors or "?"), tonumber(c07.previewFrameInfo.mean_luma) or 0,
      tonumber(c07.previewFrameInfo.render_ms or c07.previewFrameInfo.provider_wall_ms) or 0)
  end
  mimita.gui.label({ id = "previewFrameStats", text = frameStats,
    x = 1080, y = 170, w = 348, font_role = "label", text_color = { r = 0.70, g = 0.92, b = 0.82, a = 1 } })
  mimita.gui.label({ id = "previewCamera",
    text = string.format("Camera camera-main | FOV %.1f deg | keys %d", cameraFov, cameraKeyframeCount),
    x = 1080, y = 206, w = 348, font_role = "label", text_color = { r = 0.74, g = 0.88, b = 1.0, a = 1 } })
  mimita.gui.label({ id = "previewPlaying", text = playing and "PLAYING" or "PAUSED",
    x = 1080, y = 240, font_role = "label", text_color = playing and { r = 0.45, g = 0.95, b = 0.60, a = 1 } or { r = 0.72, g = 0.74, b = 0.80, a = 1 } })
  mimita.gui.label({ id = "previewAction", text = "Last: " .. tostring(lastAction),
    x = 1080, y = 270, w = 348, font_role = "label", text_color = { r = 0.86, g = 0.90, b = 0.96, a = 1 } })
  local exportText = "Export: idle"
  if exportStatus and type(exportStatus) == "table" then
    exportText = "Export: " .. tostring(exportStatus.stage or "") .. " " ..
      tostring(exportStatus.frames_done or 0) .. "/" .. tostring(exportStatus.frames_total or 0) ..
      (exportStatus.success and " DONE" or (exportStatus.error and (" " .. tostring(exportStatus.error)) or ""))
  end
  mimita.gui.label({ id = "previewExport", text = exportText,
    x = 1080, y = 330, w = 348, font_role = "label", text_color = { r = 0.95, g = 0.80, b = 0.70, a = 1 } })
  local exportSettingsText = string.format("Settings: %dx%d %s fps | %s CRF %d | audio %s",
    c07.exportWidth, c07.exportHeight, c07.exportFps, string.upper(c07.exportContainer), c07.exportCrf, c07.exportAudio and "on" or "off")
  mimita.gui.label({ id = "previewExportSettings", text = exportSettingsText,
    x = 1080, y = 360, w = 348, font_role = "small", text_color = { r = 0.82, g = 0.82, b = 0.95, a = 1 } })
  if lastError ~= "" then
    mimita.gui.label({ id = "previewError", text = "Error: " .. tostring(lastError),
      x = 1080, y = 396, w = 348, font_role = "label", text_color = { r = 1.0, g = 0.55, b = 0.50, a = 1 } })
  end
  mimita.gui.label({ id = "previewHelp",
    text = "M = marker | Ctrl+S = save | Split Video cuts selected clip at playhead | Use Recorded copies replay camera",
    x = 444, y = 566, w = 620, font_role = "small", text_color = { r = 0.66, g = 0.74, b = 0.84, a = 1 } })

  -- C06 world / interactive camera controls.
  mimita.gui.panel({ id = "worldPanel", x = 1066, y = 414, w = 380, h = 178,
    color = { r = 0.08, g = 0.10, b = 0.13, a = 0.96 } })
  mimita.gui.label({ id = "worldTitle", text = "C06 WORLD / CAMERA TRACKING",
    x = 1074, y = 418, w = 364, font_role = "label", text_color = { r = 0.78, g = 0.90, b = 1.0, a = 1 } })
  local worldOpenBtn = mimita.gui.button({ id = "worldOpenButton", text = "Open World",
    x = 1074, y = 438, w = 82, h = 26, color = { r = 0.22, g = 0.38, b = 0.50, a = 1 }, font_role = "small" })
  local worldObjectsBtn = mimita.gui.button({ id = "worldObjectsButton", text = "Objects",
    x = 1160, y = 438, w = 58, h = 26, color = { r = 0.24, g = 0.32, b = 0.46, a = 1 }, font_role = "small" })
  local flyBtn = mimita.gui.button({ id = "flyCameraButton", text = c07.flyMode and "Fly ON" or "Fly",
    x = 1222, y = 438, w = 50, h = 26,
    color = c07.flyMode and { r = 0.40, g = 0.44, b = 0.20, a = 1 } or { r = 0.24, g = 0.32, b = 0.46, a = 1 }, font_role = "small" })
  local worldRecCamBtn = mimita.gui.button({ id = "worldCameraRecordedButton",
    text = c07.cameraMode == "recorded" and "Cam Rec*" or "Cam Rec",
    x = 1276, y = 438, w = 82, h = 26,
    color = c07.cameraMode == "recorded" and { r = 0.18, g = 0.48, b = 0.36, a = 1 } or { r = 0.24, g = 0.34, b = 0.38, a = 1 }, font_role = "small" })
  local worldMainCamBtn = mimita.gui.button({ id = "worldCameraMainButton",
    text = c07.cameraMode ~= "recorded" and "Cam Main*" or "Cam Main",
    x = 1362, y = 438, w = 82, h = 26,
    color = c07.cameraMode ~= "recorded" and { r = 0.22, g = 0.44, b = 0.56, a = 1 } or { r = 0.24, g = 0.34, b = 0.38, a = 1 }, font_role = "small" })
  local prevObjBtn = mimita.gui.button({ id = "worldPrevObjectButton", text = "Prev",
    x = 1074, y = 466, w = 58, h = 26, color = { r = 0.26, g = 0.28, b = 0.40, a = 1 }, font_role = "small" })
  local nextObjBtn = mimita.gui.button({ id = "worldNextObjectButton", text = "Next",
    x = 1136, y = 466, w = 58, h = 26, color = { r = 0.26, g = 0.28, b = 0.40, a = 1 }, font_role = "small" })
  local trackObjBtn = mimita.gui.button({ id = "worldTrackButton", text = "Track",
    x = 1198, y = 466, w = 78, h = 26, color = { r = 0.28, g = 0.42, b = 0.38, a = 1 }, font_role = "small" })
  local hideObjBtn = mimita.gui.button({ id = "worldHideButton", text = "Hide/Show",
    x = 1280, y = 466, w = 86, h = 26, color = { r = 0.40, g = 0.28, b = 0.34, a = 1 }, font_role = "small" })
  local nudgeXMinusBtn = mimita.gui.button({ id = "worldNudgeXMinusButton", text = "X-",
    x = 1074, y = 494, w = 58, h = 26, color = { r = 0.30, g = 0.28, b = 0.42, a = 1 }, font_role = "small" })
  local nudgeXPlusBtn = mimita.gui.button({ id = "worldNudgeXPlusButton", text = "X+",
    x = 1136, y = 494, w = 58, h = 26, color = { r = 0.30, g = 0.28, b = 0.42, a = 1 }, font_role = "small" })
  local nudgeYMinusBtn = mimita.gui.button({ id = "worldNudgeYMinusButton", text = "Y-",
    x = 1198, y = 494, w = 58, h = 26, color = { r = 0.30, g = 0.28, b = 0.42, a = 1 }, font_role = "small" })
  local nudgeYPlusBtn = mimita.gui.button({ id = "worldNudgeYPlusButton", text = "Y+",
    x = 1260, y = 494, w = 58, h = 26, color = { r = 0.30, g = 0.28, b = 0.42, a = 1 }, font_role = "small" })
  local nudgeZMinusBtn = mimita.gui.button({ id = "worldNudgeZMinusButton", text = "Z-",
    x = 1322, y = 494, w = 58, h = 26, color = { r = 0.30, g = 0.28, b = 0.42, a = 1 }, font_role = "small" })
  local nudgeZPlusBtn = mimita.gui.button({ id = "worldNudgeZPlusButton", text = "Z+",
    x = 1384, y = 494, w = 58, h = 26, color = { r = 0.30, g = 0.28, b = 0.42, a = 1 }, font_role = "small" })
  clicked.worldOpen = worldOpenBtn.clicked
  clicked.worldObjects = worldObjectsBtn.clicked
  clicked.flyToggle = flyBtn.clicked
  clicked.camRecorded = worldRecCamBtn.clicked
  clicked.camMain = worldMainCamBtn.clicked
  clicked.worldPrev = prevObjBtn.clicked
  clicked.worldNext = nextObjBtn.clicked
  clicked.worldTrack = trackObjBtn.clicked
  clicked.worldHide = hideObjBtn.clicked
  clicked.worldXMinus = nudgeXMinusBtn.clicked
  clicked.worldXPlus = nudgeXPlusBtn.clicked
  clicked.worldYMinus = nudgeYMinusBtn.clicked
  clicked.worldYPlus = nudgeYPlusBtn.clicked
  clicked.worldZMinus = nudgeZMinusBtn.clicked
  clicked.worldZPlus = nudgeZPlusBtn.clicked
  local selectedWorldObj = c07.worldObjects[c07.worldSelected]
  local selectedWorldText = type(selectedWorldObj) == "table" and
    string.format("Sel %d/%d: %s [%s]", c07.worldSelected, #c07.worldObjects,
      tostring(selectedWorldObj.name or selectedWorldObj.id or "?"), tostring(selectedWorldObj.kind or "?"))
    or "Sel: none (Open World then Objects)"
  mimita.gui.label({ id = "worldSelectedLabel", text = selectedWorldText,
    x = 1074, y = 526, w = 366, font_role = "small", text_color = { r = 0.78, g = 0.90, b = 0.82, a = 1 } })
  mimita.gui.label({ id = "worldStatusLabel",
    text = string.format("%s | cam %s | fly %s", tostring(c07.worldStatus), tostring(c07.cameraMode), c07.flyMode and "ON" or "off"),
    x = 1074, y = 546, w = 366, font_role = "small", text_color = { r = 0.90, g = 0.82, b = 0.64, a = 1 } })
  mimita.gui.label({ id = "worldHintLabel",
    text = "Fly: WASD move, Q/E down/up, drag preview to look. Nudge overrides selected actor position.",
    x = 1074, y = 566, w = 366, font_role = "small", text_color = { r = 0.64, g = 0.72, b = 0.82, a = 1 } })

  -- Right inspector camera panel.
  mimita.gui.panel({ id = "inspectorPanel", x = 1456, y = 126, w = 412, h = 480,
    color = { r = 0.075, g = 0.085, b = 0.115, a = 0.95 } })
  mimita.gui.label({ id = "inspectorTitle", text = "INSPECTOR / CAMERA",
    x = 1472, y = 138, font_role = "body", text_color = { r = 0.72, g = 0.86, b = 1.0, a = 1 } })
  local createCamBtn = mimita.gui.button({ id = "createCameraButton", text = "Create Camera",
    x = 1476, y = 160, w = 108, h = 30, color = { r = 0.20, g = 0.36, b = 0.56, a = 1 }, font_role = "label" })
  local useRecordedCamBtn = mimita.gui.button({ id = "useRecordedCameraButton", text = "Use Recorded",
    x = 1590, y = 160, w = 128, h = 30, color = { r = 0.24, g = 0.40, b = 0.34, a = 1 }, font_role = "label" })
  local fovDownBtn = mimita.gui.button({ id = "fovDownButton", text = "- FOV",
    x = 1724, y = 160, w = 64, h = 30, color = { r = 0.26, g = 0.30, b = 0.40, a = 1 }, font_role = "label" })
  local fovUpBtn = mimita.gui.button({ id = "fovUpButton", text = "+ FOV",
    x = 1794, y = 160, w = 64, h = 30, color = { r = 0.26, g = 0.30, b = 0.40, a = 1 }, font_role = "label" })
  local posXMinusBtn = mimita.gui.button({ id = "cameraPosXMinusButton", text = "X-",
    x = 1476, y = 196, w = 60, h = 26, color = { r = 0.22, g = 0.30, b = 0.42, a = 1 }, font_role = "label" })
  local posXPlusBtn = mimita.gui.button({ id = "cameraPosXPlusButton", text = "X+",
    x = 1540, y = 196, w = 60, h = 26, color = { r = 0.22, g = 0.30, b = 0.42, a = 1 }, font_role = "label" })
  local posYMinusBtn = mimita.gui.button({ id = "cameraPosYMinusButton", text = "Y-",
    x = 1604, y = 196, w = 60, h = 26, color = { r = 0.22, g = 0.30, b = 0.42, a = 1 }, font_role = "label" })
  local posYPlusBtn = mimita.gui.button({ id = "cameraPosYPlusButton", text = "Y+",
    x = 1668, y = 196, w = 60, h = 26, color = { r = 0.22, g = 0.30, b = 0.42, a = 1 }, font_role = "label" })
  local posZMinusBtn = mimita.gui.button({ id = "cameraPosZMinusButton", text = "Z-",
    x = 1732, y = 196, w = 60, h = 26, color = { r = 0.22, g = 0.30, b = 0.42, a = 1 }, font_role = "label" })
  local posZPlusBtn = mimita.gui.button({ id = "cameraPosZPlusButton", text = "Z+",
    x = 1796, y = 196, w = 60, h = 26, color = { r = 0.22, g = 0.30, b = 0.42, a = 1 }, font_role = "label" })
  local pitchMinusBtn = mimita.gui.button({ id = "cameraPitchMinusButton", text = "Pitch -",
    x = 1476, y = 226, w = 92, h = 24, color = { r = 0.28, g = 0.26, b = 0.42, a = 1 }, font_role = "small" })
  local pitchPlusBtn = mimita.gui.button({ id = "cameraPitchPlusButton", text = "Pitch +",
    x = 1572, y = 226, w = 92, h = 24, color = { r = 0.28, g = 0.26, b = 0.42, a = 1 }, font_role = "small" })
  local yawMinusBtn = mimita.gui.button({ id = "cameraYawMinusButton", text = "Yaw -",
    x = 1668, y = 226, w = 92, h = 24, color = { r = 0.28, g = 0.26, b = 0.42, a = 1 }, font_role = "small" })
  local yawPlusBtn = mimita.gui.button({ id = "cameraYawPlusButton", text = "Yaw +",
    x = 1764, y = 226, w = 92, h = 24, color = { r = 0.28, g = 0.26, b = 0.42, a = 1 }, font_role = "small" })
  local rollMinusBtn = mimita.gui.button({ id = "cameraRollMinusButton", text = "Roll -",
    x = 1476, y = 254, w = 92, h = 24, color = { r = 0.28, g = 0.26, b = 0.42, a = 1 }, font_role = "small" })
  local rollPlusBtn = mimita.gui.button({ id = "cameraRollPlusButton", text = "Roll +",
    x = 1572, y = 254, w = 92, h = 24, color = { r = 0.28, g = 0.26, b = 0.42, a = 1 }, font_role = "small" })
  local keyPoseBtn = mimita.gui.button({ id = "cameraKeyframePoseButton", text = "Key Pose",
    x = 1668, y = 254, w = 92, h = 24, color = { r = 0.38, g = 0.30, b = 0.22, a = 1 }, font_role = "small" })
  clicked.createCamera = createCamBtn.clicked
  clicked.useRecordedCamera = useRecordedCamBtn.clicked
  clicked.fovDown = fovDownBtn.clicked
  clicked.fovUp = fovUpBtn.clicked
  clicked.posXMinus = posXMinusBtn.clicked
  clicked.posXPlus = posXPlusBtn.clicked
  clicked.posYMinus = posYMinusBtn.clicked
  clicked.posYPlus = posYPlusBtn.clicked
  clicked.posZMinus = posZMinusBtn.clicked
  clicked.posZPlus = posZPlusBtn.clicked
  clicked.pitchMinus = pitchMinusBtn.clicked
  clicked.pitchPlus = pitchPlusBtn.clicked
  clicked.yawMinus = yawMinusBtn.clicked
  clicked.yawPlus = yawPlusBtn.clicked
  clicked.rollMinus = rollMinusBtn.clicked
  clicked.rollPlus = rollPlusBtn.clicked
  clicked.keyPose = keyPoseBtn.clicked
  mimita.gui.label({ id = "cameraFovLabel",
    text = string.format("FOV: %.1f deg | source %s | %d keys", cameraFov, c07.cameraSourceLabel, cameraKeyframeCount),
    x = 1480, y = 286, w = 380, font_role = "label", text_color = { r = 0.90, g = 0.94, b = 1.0, a = 1 } })
  mimita.gui.label({ id = "cameraTrackLabel", text = "Track: camera-main transform.position/rotation/fov",
    x = 1480, y = 306, w = 380, font_role = "small", text_color = { r = 0.72, g = 0.80, b = 0.92, a = 1 } })
  mimita.gui.label({ id = "cameraPosLabel",
    text = string.format("Position: (%.2f, %.2f, %.2f)", c07.cameraPos.x, c07.cameraPos.y, c07.cameraPos.z),
    x = 1480, y = 326, w = 380, font_role = "label", text_color = { r = 0.72, g = 0.80, b = 0.92, a = 1 } })
  mimita.gui.label({ id = "cameraRotLabel",
    text = string.format("Rotation deg: pitch %.1f  roll %.1f  yaw %.1f", c07.cameraPitch, c07.cameraRoll, c07.cameraYaw),
    x = 1480, y = 346, w = 380, font_role = "label", text_color = { r = 0.72, g = 0.80, b = 0.92, a = 1 } })
  mimita.gui.label({ id = "cameraHint",
    text = "Pose buttons keyframe camera-main at the playhead; Use Recorded copies the replay camera.",
    x = 1480, y = 366, w = 380, font_role = "small", text_color = { r = 0.66, g = 0.72, b = 0.84, a = 1 } })

  -- Right inspector audio controls (selected audio clip volume, fades and
  -- keyframe/beat/lyric status). All edits go through C01/C04/C08 ops.
  local audioControlClip = selectedAudioTimelineClip()
  local audioControlMeta = audioControlClip and audioClipsState[audioControlClip.id] or nil
  local audioControlClipId = audioControlClip and tostring(audioControlClip.id) or ""
  local audioControlDurationUs = 1000000
  if audioControlClip then
    audioControlDurationUs = audioControlClip.timeline_end_us - audioControlClip.timeline_start_us
    if audioControlDurationUs <= 0 then audioControlDurationUs = 1000000 end
  end
  local audioControlDurationSec = math.max(0.25, audioControlDurationUs / 1000000)
  local audioControlAssetId = type(audioControlMeta) == "table" and tostring(audioControlMeta.asset_id or "") or ""
  local _, audioControlAnn = annotationForAsset(audioControlAssetId)
  local audioControlBeats = type(audioControlAnn) == "table" and type(audioControlAnn.beats) == "table" and #audioControlAnn.beats or 0
  local audioControlLyrics = type(audioControlAnn) == "table" and type(audioControlAnn.lyrics) == "table" and #audioControlAnn.lyrics or 0
  local audioControlKeyCount = audioControlClipId ~= "" and #volumeKeyframesForClip(audioControlClipId) or 0
  mimita.gui.panel({ id = "audioInspectorPanel", x = 1466, y = 418, w = 392, h = 180,
    color = { r = 0.09, g = 0.11, b = 0.13, a = 0.96 } })
  mimita.gui.label({ id = "audioInspectorLabel",
    text = audioControlClipId ~= "" and ("AUDIO / " .. audioControlClipId .. "  vol " .. string.format("%.2f", tonumber(audioControlMeta and audioControlMeta.volume) or 1.0))
      or "AUDIO / no audio clip selected",
    x = 1478, y = 424, w = 372, font_role = "body", text_color = { r = 0.70, g = 0.94, b = 0.82, a = 1 } })
  local volSubmitted = 1.0
  if type(audioControlMeta) == "table" then
    volSubmitted = math.max(0, math.min(2, tonumber(audioControlMeta.volume) or 1.0))
  end
  local volSlider = mimita.gui.slider({
    id = "audioVolumeSlider", text = "Volume", x = 1476, y = 444, w = 372, h = 22,
    value = volSubmitted, min = 0, max = 2,
  })
  if volumeSliderArmed and lastVolumeSliderClip == audioControlClipId and audioControlClipId ~= "" and
     type(volSlider) == "table" and type(volSlider.value) == "number" and lastVolumeSliderSubmitted ~= nil and
     math.abs(volSlider.value - volSubmitted) > 0.005 and
     math.abs(volSlider.value - lastVolumeSliderSubmitted) > 0.005 then
    clicked.audioVolumeValue = volSlider.value
  end
  lastVolumeSliderSubmitted = volSubmitted
  lastVolumeSliderClip = audioControlClipId
  volumeSliderArmed = true

  local fadeInSubmitted = 0
  local fadeOutSubmitted = 0
  if type(audioControlMeta) == "table" then
    fadeInSubmitted = math.max(0, math.min(audioControlDurationSec, (tonumber(audioControlMeta.fade_in_us) or 0) / 1000000))
    fadeOutSubmitted = math.max(0, math.min(audioControlDurationSec, (tonumber(audioControlMeta.fade_out_us) or 0) / 1000000))
  end
  local fadeInSlider = mimita.gui.slider({
    id = "audioFadeInSlider", text = "Fade In", x = 1476, y = 472, w = 372, h = 22,
    value = fadeInSubmitted, min = 0, max = audioControlDurationSec,
  })
  local fadeOutSlider = mimita.gui.slider({
    id = "audioFadeOutSlider", text = "Fade Out", x = 1476, y = 500, w = 372, h = 22,
    value = fadeOutSubmitted, min = 0, max = audioControlDurationSec,
  })
  if fadeSlidersArmed and lastFadeClip == audioControlClipId and audioControlClipId ~= "" then
    if type(fadeInSlider) == "table" and type(fadeInSlider.value) == "number" and lastFadeInSubmitted ~= nil and
       math.abs(fadeInSlider.value - fadeInSubmitted) > 0.005 and
       math.abs(fadeInSlider.value - lastFadeInSubmitted) > 0.005 then
      clicked.audioFadeInUs = math.floor(fadeInSlider.value * 1000000)
    end
    if type(fadeOutSlider) == "table" and type(fadeOutSlider.value) == "number" and lastFadeOutSubmitted ~= nil and
       math.abs(fadeOutSlider.value - fadeOutSubmitted) > 0.005 and
       math.abs(fadeOutSlider.value - lastFadeOutSubmitted) > 0.005 then
      clicked.audioFadeOutUs = math.floor(fadeOutSlider.value * 1000000)
    end
  end
  lastFadeInSubmitted = fadeInSubmitted
  lastFadeOutSubmitted = fadeOutSubmitted
  lastFadeClip = audioControlClipId
  fadeSlidersArmed = true
  local audioBpmText = type(audioControlAnn) == "table" and tostring(audioControlAnn.bpm_text or bpmInputText) or bpmInputText
  mimita.gui.label({ id = "audioStatusLabel",
    text = string.format("BPM %s | beats %d | lyrics %d | keys %d | snap %s | audition %s",
      audioBpmText, audioControlBeats, audioControlLyrics, audioControlKeyCount,
      snapEnabled and "ON" or "OFF", auditionEnabled and "ON" or "OFF"),
    x = 1478, y = 530, w = 372, font_role = "label", text_color = { r = 0.86, g = 0.90, b = 0.98, a = 1 } })
  mimita.gui.label({ id = "audioHintLabel",
    text = "Drag clip body to move, edges to trim, keyframe squares to move; click lane to scrub-audition.",
    x = 1478, y = 558, w = 372, font_role = "label", text_color = { r = 0.66, g = 0.74, b = 0.84, a = 1 } })
  if lastAudioUiAction ~= "" then
    mimita.gui.label({ id = "audioLastUiLabel", text = "Audio UI: " .. tostring(lastAudioUiAction),
      x = 1478, y = 584, w = 372, font_role = "label", text_color = { r = 0.72, g = 0.86, b = 0.70, a = 1 } })
  end

  -- Bottom timeline.
  mimita.gui.panel({ id = "timelinePanel", x = 52, y = 616, w = 1816, h = 404,
    color = { r = 0.07, g = 0.08, b = 0.105, a = 0.95 } })
  local scrubBackBtn = mimita.gui.button({ id = "scrubBackButton", text = "Scrub -1s",
    x = 68, y = 628, w = 104, h = 34, color = { r = 0.18, g = 0.24, b = 0.36, a = 1 }, font_role = "label" })
  local scrubFwdBtn = mimita.gui.button({ id = "scrubForwardButton", text = "Scrub +1s",
    x = 180, y = 628, w = 104, h = 34, color = { r = 0.18, g = 0.24, b = 0.36, a = 1 }, font_role = "label" })
  local trimStartBtn = mimita.gui.button({ id = "trimStartButton", text = "Trim In",
    x = 292, y = 628, w = 104, h = 34, color = { r = 0.24, g = 0.32, b = 0.44, a = 1 }, font_role = "label" })
  local trimEndBtn = mimita.gui.button({ id = "trimEndButton", text = "Trim Out",
    x = 404, y = 628, w = 104, h = 34, color = { r = 0.24, g = 0.32, b = 0.44, a = 1 }, font_role = "label" })
  local moveLeftBtn = mimita.gui.button({ id = "moveLeftButton", text = "Clip -1s",
    x = 516, y = 628, w = 96, h = 34, color = { r = 0.22, g = 0.30, b = 0.40, a = 1 }, font_role = "label" })
  local moveRightBtn = mimita.gui.button({ id = "moveRightButton", text = "Clip +1s",
    x = 620, y = 628, w = 96, h = 34, color = { r = 0.22, g = 0.30, b = 0.40, a = 1 }, font_role = "label" })
  local markerBtn = mimita.gui.button({ id = "addMarkerButton", text = "Add Marker",
    x = 724, y = 628, w = 110, h = 34, color = { r = 0.44, g = 0.36, b = 0.18, a = 1 }, font_role = "label" })
  local undoBtn = mimita.gui.button({ id = "undoButton", text = "Undo",
    x = 842, y = 628, w = 76, h = 34, color = { r = 0.26, g = 0.26, b = 0.34, a = 1 }, font_role = "label" })
  local redoBtn = mimita.gui.button({ id = "redoButton", text = "Redo",
    x = 926, y = 628, w = 76, h = 34, color = { r = 0.26, g = 0.26, b = 0.34, a = 1 }, font_role = "label" })
  local previewBtn = mimita.gui.button({ id = "renderPreviewButton", text = "Render Preview",
    x = 1010, y = 628, w = 132, h = 34, color = { r = 0.28, g = 0.40, b = 0.34, a = 1 }, font_role = "label" })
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

  local audioImportBtn = mimita.gui.button({ id = "audioImportButton", text = "Import Audio",
    x = 1150, y = 628, w = 104, h = 34, color = { r = 0.20, g = 0.44, b = 0.40, a = 1 }, font_role = "label" })
  local audioSplitBtn = mimita.gui.button({ id = "audioSplitButton", text = "Split Audio",
    x = 1260, y = 628, w = 104, h = 34, color = { r = 0.32, g = 0.40, b = 0.52, a = 1 }, font_role = "label" })
  local addKeyBtn = mimita.gui.button({ id = "addVolumeKeyframeButton", text = "Add Vol Key",
    x = 1370, y = 628, w = 104, h = 34, color = { r = 0.42, g = 0.28, b = 0.46, a = 1 }, font_role = "label" })
  local delKeyBtn = mimita.gui.button({ id = "deleteVolumeKeyframeButton", text = "Del Vol Key",
    x = 1480, y = 628, w = 104, h = 34, color = { r = 0.44, g = 0.26, b = 0.34, a = 1 }, font_role = "label" })
  local snapBtn = mimita.gui.button({ id = "snapToggleButton", text = snapEnabled and "Snap ON" or "Snap OFF",
    x = 1590, y = 628, w = 104, h = 34,
    color = snapEnabled and { r = 0.20, g = 0.38, b = 0.56, a = 1 } or { r = 0.28, g = 0.28, b = 0.34, a = 1 }, font_role = "label" })
  local auditionBtn = mimita.gui.button({ id = "auditionToggleButton", text = auditionEnabled and "Audition ON" or "Audition OFF",
    x = 1700, y = 628, w = 148, h = 34,
    color = auditionEnabled and { r = 0.22, g = 0.42, b = 0.34, a = 1 } or { r = 0.28, g = 0.28, b = 0.34, a = 1 }, font_role = "label" })
  clicked.audioImport = audioImportBtn.clicked
  clicked.audioSplit = audioSplitBtn.clicked
  clicked.addVolumeKey = addKeyBtn.clicked
  clicked.deleteVolumeKey = delKeyBtn.clicked
  clicked.snapToggle = snapBtn.clicked
  clicked.auditionToggle = auditionBtn.clicked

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

  local splitVideoBtn = mimita.gui.button({ id = "splitVideoButton", text = "Split Video",
    x = 68, y = 668, w = 102, h = 28, color = { r = 0.32, g = 0.40, b = 0.56, a = 1 }, font_role = "label" })
  local zoomOutBtn = mimita.gui.button({ id = "zoomOutButton", text = "Zoom -",
    x = 176, y = 668, w = 76, h = 28, color = { r = 0.22, g = 0.30, b = 0.42, a = 1 }, font_role = "label" })
  local zoomInBtn = mimita.gui.button({ id = "zoomInButton", text = "Zoom +",
    x = 256, y = 668, w = 76, h = 28, color = { r = 0.22, g = 0.30, b = 0.42, a = 1 }, font_role = "label" })
  local zoomFitBtn = mimita.gui.button({ id = "zoomFitButton", text = "Fit",
    x = 336, y = 668, w = 56, h = 28, color = { r = 0.22, g = 0.30, b = 0.42, a = 1 }, font_role = "label" })
  local scrollLeftBtn = mimita.gui.button({ id = "timelineScrollLeftButton", text = "Scroll <",
    x = 396, y = 668, w = 78, h = 28, color = { r = 0.22, g = 0.30, b = 0.42, a = 1 }, font_role = "label" })
  local scrollRightBtn = mimita.gui.button({ id = "timelineScrollRightButton", text = "Scroll >",
    x = 478, y = 668, w = 78, h = 28, color = { r = 0.22, g = 0.30, b = 0.42, a = 1 }, font_role = "label" })
  clicked.splitVideo = splitVideoBtn.clicked
  clicked.zoomOut = zoomOutBtn.clicked
  clicked.zoomIn = zoomInBtn.clicked
  clicked.zoomFit = zoomFitBtn.clicked
  clicked.scrollLeft = scrollLeftBtn.clicked
  clicked.scrollRight = scrollRightBtn.clicked
  mimita.gui.label({ id = "timelineZoomLabel",
    text = string.format("Zoom %.2fx | view %.2f-%.2fs", c07.timelineZoom, c07.timelineScrollUs / 1000000, (c07.timelineScrollUs + timelineViewSpanUs()) / 1000000),
    x = 566, y = 674, w = 270, font_role = "label", text_color = { r = 0.78, g = 0.86, b = 0.98, a = 1 } })
  local maxScrollUs = math.max(1, math.max(totalDurationUs, 1000000) - timelineViewSpanUs())
  local scrollSubmitted = math.max(0, math.min(1, c07.timelineScrollUs / maxScrollUs))
  local scrollSlider = mimita.gui.slider({ id = "timelineScrollSlider", text = "Scroll",
    x = 840, y = 668, w = 1012, h = 26, value = scrollSubmitted, min = 0, max = 1 })
  if type(scrollSlider) == "table" and type(scrollSlider.value) == "number" then
    if c07.timelineScrollSliderArmed and math.abs(scrollSlider.value - c07.timelineScrollSliderLast) > 0.002 then
      c07.timelineScrollUs = math.floor(scrollSlider.value * maxScrollUs)
      c07.clampTimelineView()
      mimita.video.editor({
        action = "ui_event", project_id = PROJECT_ID, kind = "timeline_scroll",
        fields = { scroll_us = c07.timelineScrollUs, view_span_us = timelineViewSpanUs() },
      })
    end
  end
  c07.timelineScrollSliderLast = scrollSubmitted
  c07.timelineScrollSliderArmed = true
  mimita.gui.panel({ id = "timelineArea", x = 68, y = 740, w = 1784, h = 262,
    color = { r = 0.045, g = 0.052, b = 0.075, a = 1.0 } })
  local viewSpan = timelineViewSpanUs() / 1000000
  local function timeToX(us)
    return timeToXGlobal(us)
  end
  mimita.gui.label({ id = "videoTrackLabel", text = "V1 VIDEO",
    x = 80, y = 756, font_role = "label", text_color = { r = 0.70, g = 0.82, b = 0.98, a = 1 } })
  mimita.gui.label({ id = "audioTrackLabel", text = "A1 MUSIC",
    x = 80, y = 812, font_role = "label", text_color = { r = 0.70, g = 0.90, b = 0.80, a = 1 } })
  mimita.gui.label({ id = "audioTrackLabel2", text = "A2 MUSIC",
    x = 80, y = 862, font_role = "label", text_color = { r = 0.64, g = 0.86, b = 0.78, a = 1 } })
  mimita.gui.label({ id = "markerTrackLabel", text = "MARKERS / BEATS / LYRICS",
    x = 80, y = 918, font_role = "label", text_color = { r = 0.94, g = 0.84, b = 0.62, a = 1 } })
  local vIndex = 0
  local aIndex = 0
  local timelineViewStartUs = c07.timelineScrollUs
  local timelineViewEndUs = c07.timelineScrollUs + timelineViewSpanUs()
  for _, c in ipairs(timelineClips) do
    local visibleInView = not (c.timeline_end_us < timelineViewStartUs or c.timeline_start_us > timelineViewEndUs)
    local x0, cy, cw, ch = clipRectInTimeline(c)
    if not visibleInView then
      -- Clip lies outside the zoomed/scroll view window.
    elseif c.kind == "video" then
      vIndex = vIndex + 1
      local selected = (selectedClipId == c.id)
      mimita.gui.draw_rect({ id = "videoClipBar" .. tostring(vIndex), x = x0, y = cy, w = cw, h = ch,
        color = selected and { r = 0.26, g = 0.56, b = 0.90, a = 0.98 } or { r = 0.20, g = 0.42, b = 0.72, a = 0.95 } })
      mimita.gui.label({ id = "videoClipText" .. tostring(vIndex),
        text = tostring(c.id) .. " " .. string.format("%.2f-%.2fs", c.timeline_start_us / 1000000, c.timeline_end_us / 1000000),
        x = x0 + 8, y = cy + 14, font_role = "label", text_color = { r = 0.94, g = 0.97, b = 1.0, a = 1 } })
    elseif c.kind == "audio" then
      aIndex = aIndex + 1
      local meta = audioClipsState[c.id] or {}
      local assetId = tostring(meta.asset_id or "")
      local selected = (selectedAudioClipId == c.id)
      local clipIdSuffix = aIndex == 1 and "" or tostring(aIndex)
      local clipDur = c.timeline_end_us - c.timeline_start_us
      mimita.gui.draw_rect({ id = "audioClipBar" .. clipIdSuffix, x = x0, y = cy, w = cw, h = ch,
        color = selected and { r = 0.20, g = 0.62, b = 0.44, a = 0.98 } or { r = 0.15, g = 0.46, b = 0.34, a = 0.95 } })
      -- Waveform peaks from C08 owner (64 buckets per asset by default).
      local wf = waveforms[assetId]
      local peaks = type(wf) == "table" and type(wf.peaks) == "table" and wf.peaks or {}
      if #peaks > 0 then
        local bucketCount = #peaks
        local bucketW = cw / bucketCount
        local maxH = ch - 20
        if maxH < 4 then maxH = 4 end
        for i = 1, bucketCount do
          local peak = math.abs(tonumber(peaks[i]) or 0)
          if peak > 1 then peak = 1 end
          local bx = math.floor(x0 + (i - 1) * bucketW)
          local bw = math.floor(bucketW)
          if bw < 1 then bw = 1 end
          if bucketW >= 4 and bw > 1 then bw = bw - 1 end
          if bx + bw > x0 + cw then bw = math.max(1, x0 + cw - bx) end
          local bh = math.max(2, math.floor(peak * maxH))
          local by = math.floor(cy + ch - 4 - bh)
          mimita.gui.draw_rect({ id = "audioWaveBar_" .. tostring(c.id) .. "_" .. tostring(i),
            x = bx, y = by, w = bw, h = bh,
            color = selected and { r = 0.58, g = 0.95, b = 0.78, a = 0.95 } or { r = 0.48, g = 0.84, b = 0.68, a = 0.85 } })
        end
      else
        mimita.gui.label({ id = "audioWavePending_" .. tostring(c.id), text = "waveform...",
          x = x0 + 6, y = cy + 22, font_role = "label", text_color = { r = 0.70, g = 0.88, b = 0.78, a = 1 } })
      end
      -- Fade-in / fade-out curves (visible envelope ramps).
      local fadeInUs = math.floor(tonumber(meta.fade_in_us) or 0)
      local fadeOutUs = math.floor(tonumber(meta.fade_out_us) or 0)
      if clipDur > 0 and cw >= 12 then
        if fadeInUs > 0 then
          local fw = math.floor(cw * math.min(1, fadeInUs / clipDur))
          if fw >= 4 then
            for i = 1, 8 do
              local gain = i / 8
              local bx = x0 + math.floor((i - 1) * fw / 8)
              local bw = math.max(1, math.floor(fw / 8))
              local by = cy + 8 + math.floor((1 - gain) * 16)
              mimita.gui.draw_rect({ id = "audioFadeIn_" .. tostring(c.id) .. "_" .. tostring(i),
                x = bx, y = by, w = bw, h = 2,
                color = { r = 1.0, g = 0.82, b = 0.36, a = 0.95 } })
            end
          end
        end
        if fadeOutUs > 0 then
          local fw = math.floor(cw * math.min(1, fadeOutUs / clipDur))
          if fw >= 4 then
            local fx0 = x0 + cw - fw
            for i = 1, 8 do
              local gain = 1 - (i - 1) / 8
              local bx = fx0 + math.floor((i - 1) * fw / 8)
              local bw = math.max(1, math.floor(fw / 8))
              local by = cy + 8 + math.floor((1 - gain) * 16)
              mimita.gui.draw_rect({ id = "audioFadeOut_" .. tostring(c.id) .. "_" .. tostring(i),
                x = bx, y = by, w = bw, h = 2,
                color = { r = 1.0, g = 0.72, b = 0.30, a = 0.95 } })
            end
          end
        end
      end
      -- Volume automation curve and keyframe markers.
      local keyframes = volumeKeyframesForClip(c.id)
      if #keyframes > 0 and clipDur > 0 and cw >= 12 then
        local segments = 32
        for i = 0, segments - 1 do
          local ta = c.timeline_start_us + math.floor(clipDur * i / segments)
          local gain = evaluatePropertyAt(c.id, "volume", ta)
          if type(gain) ~= "number" then gain = tonumber(meta.volume) or 1.0 end
          local norm = math.max(0, math.min(1, gain / 2))
          local bx = x0 + math.floor(cw * i / segments)
          local bw = math.max(1, math.floor(cw / segments))
          local by = cy + ch - 6 - math.floor(norm * (ch - 18))
          mimita.gui.draw_rect({ id = "audioAutomation_" .. tostring(c.id) .. "_" .. tostring(i),
            x = bx, y = by, w = bw, h = 2,
            color = { r = 0.82, g = 0.70, b = 1.0, a = 0.95 } })
        end
        for _, frame in ipairs(keyframes) do
          local t = tonumber(frame.time_us) or 0
          local fid = tostring(frame.id or t)
          local kx = timeToX(t)
          if kx >= x0 - 4 and kx <= x0 + cw + 4 then
            local isSel = type(selectedAudioKeyframe) == "table" and
              tostring(selectedAudioKeyframe.clipId or "") == c.id and
              tostring(selectedAudioKeyframe.keyframeId or "") == fid
            local size = isSel and 12 or 8
            mimita.gui.draw_rect({ id = "audioKeyframeMarker_" .. tostring(c.id) .. "_" .. fid,
              x = kx - math.floor(size / 2), y = cy + 8, w = size, h = size,
              color = isSel and { r = 1.0, g = 0.94, b = 0.42, a = 1.0 } or { r = 0.94, g = 0.48, b = 1.0, a = 1.0 } })
          end
        end
      end
      local label = tostring(c.id) .. string.format(" %.2f-%.2fs v%.2f", c.timeline_start_us / 1000000, c.timeline_end_us / 1000000, tonumber(meta.volume) or 1.0)
      if #keyframes > 0 then label = label .. " k" .. tostring(#keyframes) end
      mimita.gui.label({ id = "audioClipText" .. clipIdSuffix,
        text = label, x = x0 + 6, y = cy + 1, w = math.max(20, cw - 12), font_role = "label",
        text_color = { r = 0.94, g = 1.0, b = 0.96, a = 1 } })
    end
  end
  for i, marker in ipairs(timelineMarkers) do
    local mt = tonumber(marker.time_us) or 0
    if mt >= timelineViewStartUs and mt <= timelineViewEndUs then
      local mx = timeToX(mt)
      mimita.gui.draw_rect({ id = "markerLine" .. tostring(i), x = mx, y = 746, w = 3, h = 198,
        color = { r = 0.96, g = 0.78, b = 0.30, a = 0.9 } })
    end
  end
  for _, entry in ipairs(allAnnotations()) do
    local ann = entry.annotation
    if type(ann) == "table" and type(ann.beats) == "table" then
      for i, beat in ipairs(ann.beats) do
        local t = tonumber(beat.time_us)
        if t then
          local bx = timeToX(t)
          if bx >= TRACK_X and bx <= TRACK_X + TRACK_W then
            mimita.gui.draw_rect({ id = "beatLine_" .. tostring(entry.id) .. "_" .. tostring(i),
              x = bx, y = 744, w = 2, h = 198,
              color = { r = 0.36, g = 0.78, b = 0.96, a = 0.55 } })
          end
        end
      end
    end
    if type(ann) == "table" and type(ann.lyrics) == "table" then
      for i, lyric in ipairs(ann.lyrics) do
        local t = tonumber(lyric.time_us)
        if t then
          local lx = timeToX(t)
          mimita.gui.draw_rect({ id = "lyricLine_" .. tostring(entry.id) .. "_" .. tostring(i),
            x = lx, y = 744, w = 2, h = 198,
            color = { r = 0.86, g = 0.52, b = 0.98, a = 0.85 } })
          mimita.gui.label({ id = "lyricLabel_" .. tostring(entry.id) .. "_" .. tostring(i),
            text = tostring(lyric.text or ""), x = lx + 4, y = 928, font_role = "label",
            text_color = { r = 0.90, g = 0.72, b = 1.0, a = 1 } })
        end
      end
    end
  end
  if playheadUs >= timelineViewStartUs and playheadUs <= timelineViewEndUs then
    local phX = timeToX(playheadUs)
    mimita.gui.draw_rect({ id = "playheadLine", x = phX, y = 746, w = 2, h = 198,
      color = { r = 1.0, g = 0.32, b = 0.32, a = 1.0 } })
  end

  -- BPM / lyric marker controls in the marker lane.
  local bpmBox = mimita.gui.text_input({ id = "audioBpmInput", x = 80, y = 952, w = 56, h = 28,
    text = bpmInputText, placeholder = "BPM" })
  if type(bpmBox) == "table" and bpmBox.focused and type(bpmBox.text) == "string" and bpmBox.text ~= bpmInputText then
    bpmInputText = bpmBox.text
  end
  local bpmDownBtn = mimita.gui.button({ id = "audioBpmDownButton", text = "-", x = 140, y = 952, w = 28, h = 28,
    color = { r = 0.24, g = 0.30, b = 0.42, a = 1 }, font_role = "label" })
  local bpmUpBtn = mimita.gui.button({ id = "audioBpmUpButton", text = "+", x = 172, y = 952, w = 28, h = 28,
    color = { r = 0.24, g = 0.34, b = 0.46, a = 1 }, font_role = "label" })
  local applyBpmBtn = mimita.gui.button({ id = "audioApplyBpmButton", text = "Set BPM", x = 204, y = 952, w = 86, h = 28,
    color = { r = 0.30, g = 0.42, b = 0.34, a = 1 }, font_role = "label" })
  local lyricBox = mimita.gui.text_input({ id = "audioLyricInput", x = 298, y = 952, w = 136, h = 28,
    text = lyricInputText, placeholder = "lyric" })
  if type(lyricBox) == "table" and lyricBox.focused and type(lyricBox.text) == "string" and lyricBox.text ~= lyricInputText then
    lyricInputText = lyricBox.text
  end
  local addLyricBtn = mimita.gui.button({ id = "audioAddLyricButton", text = "Add Lyric", x = 438, y = 952, w = 84, h = 28,
    color = { r = 0.38, g = 0.30, b = 0.46, a = 1 }, font_role = "label" })
  clicked.audioBpmDown = bpmDownBtn.clicked
  clicked.audioBpmUp = bpmUpBtn.clicked
  clicked.audioApplyBpm = applyBpmBtn.clicked
  clicked.audioAddLyric = addLyricBtn.clicked
  local audioInfoText = string.format("BPM %s  beats %d  lyrics %d  keys %d  |  last: %s",
    tostring(bpmInputText), audioControlBeats, audioControlLyrics, audioControlKeyCount, tostring(lastAction))
  mimita.gui.label({ id = "audioControlsInfo", text = audioInfoText, x = 532, y = 958, w = 1310,
    font_role = "label", text_color = { r = 0.76, g = 0.86, b = 0.92, a = 1 } })

  -- Visible audio file-picker overlay (WAV-first; Browse uses native dialog).
  if pickerOpen then
    mimita.gui.panel({ id = "audioPickerPanel", x = 560, y = 240, w = 800, h = 420,
      color = { r = 0.09, g = 0.11, b = 0.15, a = 0.98 } })
    mimita.gui.label({ id = "audioPickerTitle", text = "IMPORT AUDIO (WAV-FIRST) - pick a recent WAV, type a path, or Browse",
      x = 584, y = 258, w = 752, font_role = "body", text_color = { r = 0.74, g = 0.94, b = 0.84, a = 1 } })
    local pickerPathBox = mimita.gui.text_input({ id = "audioPickerPathInput", x = 584, y = 300, w = 590, h = 36,
      text = pickerPathText, placeholder = "path/to/music.wav" })
    if type(pickerPathBox) == "table" and pickerPathBox.focused and type(pickerPathBox.text) == "string" and pickerPathBox.text ~= pickerPathText then
      pickerPathText = pickerPathBox.text
    end
    local pickerImportPathBtn = mimita.gui.button({ id = "audioPickerImportPathButton", text = "Import Path",
      x = 1186, y = 300, w = 150, h = 36, color = { r = 0.22, g = 0.44, b = 0.36, a = 1 }, font_role = "label" })
    local pickerBrowseBtn = mimita.gui.button({ id = "audioPickerBrowseButton", text = "Browse WAV...",
      x = 584, y = 348, w = 150, h = 34, color = { r = 0.24, g = 0.34, b = 0.52, a = 1 }, font_role = "label" })
    local pickerCancelBtn = mimita.gui.button({ id = "audioPickerCancelButton", text = "Cancel",
      x = 748, y = 348, w = 104, h = 34, color = { r = 0.34, g = 0.26, b = 0.28, a = 1 }, font_role = "label" })
    clicked.pickerImportPath = pickerImportPathBtn.clicked
    clicked.pickerBrowse = pickerBrowseBtn.clicked
    clicked.pickerCancel = pickerCancelBtn.clicked
    mimita.gui.label({ id = "audioPickerCandidatesTitle", text = "RECENT / PROJECT WAV FILES",
      x = 584, y = 390, font_role = "label", text_color = { r = 0.68, g = 0.80, b = 0.96, a = 1 } })
    local candidateRows = math.min(#pickerCandidates, 6)
    for i = 1, candidateRows do
      local row = mimita.gui.button({ id = "audioPickerCandidateButton" .. tostring(i),
        text = tostring(pickerCandidates[i]), x = 584, y = 414 + (i - 1) * 36, w = 752, h = 32,
        color = { r = 0.16, g = 0.24, b = 0.30, a = 1 }, font_role = "label" })
      if row.clicked then clicked["pickerCandidate" .. tostring(i)] = true end
    end
    if candidateRows == 0 then
      mimita.gui.label({ id = "audioPickerNoCandidates",
        text = "No recent WAV yet: drop a WAV on the media panel or type its path above.",
        x = 584, y = 422, w = 752, font_role = "label", text_color = { r = 0.84, g = 0.72, b = 0.62, a = 1 } })
    end
  end

  -- Export settings / progress overlay with configurable size, fps, format,
  -- CRF, audio and output path.
  if c07.exportOverlayOpen then
    mimita.gui.panel({ id = "exportPanel", x = 500, y = 200, w = 920, h = 420,
      color = { r = 0.09, g = 0.11, b = 0.15, a = 0.98 } })
    mimita.gui.label({ id = "exportTitle", text = "EXPORT SETTINGS (C09 REAL 3D EXPORT)",
      x = 524, y = 214, w = 860, font_role = "body", text_color = { r = 0.76, g = 0.90, b = 1.0, a = 1 } })
    local p1080 = mimita.gui.button({ id = "exportPreset1080Button", text = "1080p 60fps",
      x = 524, y = 252, w = 160, h = 38, color = (c07.exportWidth == 1920 and c07.exportHeight == 1080 and c07.exportFps == "60") and { r = 0.22, g = 0.46, b = 0.60, a = 1 } or { r = 0.20, g = 0.26, b = 0.36, a = 1 }, font_role = "label" })
    local p720 = mimita.gui.button({ id = "exportPreset720Button", text = "720p 30fps",
      x = 692, y = 252, w = 160, h = 38, color = (c07.exportWidth == 1280 and c07.exportHeight == 720 and c07.exportFps == "30") and { r = 0.22, g = 0.46, b = 0.60, a = 1 } or { r = 0.20, g = 0.26, b = 0.36, a = 1 }, font_role = "label" })
    local p480 = mimita.gui.button({ id = "exportPreset480Button", text = "480p 30fps",
      x = 860, y = 252, w = 160, h = 38, color = (c07.exportWidth == 854 and c07.exportHeight == 480 and c07.exportFps == "30") and { r = 0.22, g = 0.46, b = 0.60, a = 1 } or { r = 0.20, g = 0.26, b = 0.36, a = 1 }, font_role = "label" })
    local containerBtn = mimita.gui.button({ id = "exportContainerButton", text = "Format: " .. string.upper(c07.exportContainer),
      x = 1028, y = 252, w = 160, h = 38, color = { r = 0.30, g = 0.28, b = 0.42, a = 1 }, font_role = "label" })
    local audioBtn = mimita.gui.button({ id = "exportAudioButton", text = c07.exportAudio and "Audio: ON" or "Audio: OFF",
      x = 1196, y = 252, w = 160, h = 38, color = c07.exportAudio and { r = 0.22, g = 0.42, b = 0.34, a = 1 } or { r = 0.32, g = 0.24, b = 0.26, a = 1 }, font_role = "label" })
    clicked.exportPreset1080 = p1080.clicked
    clicked.exportPreset720 = p720.clicked
    clicked.exportPreset480 = p480.clicked
    clicked.exportContainer = containerBtn.clicked
    clicked.exportAudio = audioBtn.clicked
    mimita.gui.label({ id = "exportCrfLabel", text = string.format("CRF quality: %d (lower is higher quality)", c07.exportCrf),
      x = 524, y = 304, w = 500, font_role = "label", text_color = { r = 0.84, g = 0.90, b = 0.98, a = 1 } })
    local crfSlider = mimita.gui.slider({ id = "exportCrfSlider", text = "CRF",
      x = 524, y = 330, w = 500, h = 26, value = c07.exportCrf, min = 12, max = 30 })
    if type(crfSlider) == "table" and type(crfSlider.value) == "number" then
      if c07.crfSliderArmed and math.abs(crfSlider.value - c07.lastCrfSubmitted) >= 0.5 then
        c07.exportCrf = math.max(12, math.min(30, math.floor(crfSlider.value + 0.5)))
      end
    end
    c07.lastCrfSubmitted = c07.exportCrf
    c07.crfSliderArmed = true
    mimita.gui.label({ id = "exportSummaryLabel",
      text = string.format("Output: %dx%d @ %s fps | %s | CRF %d | audio %s",
        c07.exportWidth, c07.exportHeight, c07.exportFps, string.upper(c07.exportContainer), c07.exportCrf, c07.exportAudio and "on" or "off"),
      x = 524, y = 366, w = 840, font_role = "label", text_color = { r = 0.76, g = 0.92, b = 0.84, a = 1 } })
    local pathBox = mimita.gui.text_input({ id = "exportPathInput",
      x = 524, y = 398, w = 600, h = 32, text = c07.exportPathText, placeholder = "default: replays/exports/<project>-<job>.mp4" })
    if type(pathBox) == "table" and pathBox.focused and type(pathBox.text) == "string" and pathBox.text ~= c07.exportPathText then
      c07.exportPathText = pathBox.text
    end
    local browseOutBtn = mimita.gui.button({ id = "exportBrowsePathButton", text = "Choose Output...",
      x = 1132, y = 398, w = 132, h = 32, color = { r = 0.24, g = 0.34, b = 0.52, a = 1 }, font_role = "label" })
    local clearOutBtn = mimita.gui.button({ id = "exportClearPathButton", text = "Default Path",
      x = 1272, y = 398, w = 116, h = 32, color = { r = 0.28, g = 0.28, b = 0.36, a = 1 }, font_role = "label" })
    clicked.exportBrowsePath = browseOutBtn.clicked
    clicked.exportClearPath = clearOutBtn.clicked
    local exportStateText = "Export: idle"
    if exportStarted and not exportFinished then
      exportStateText = "Export running: " .. tostring(exportStatus and exportStatus.stage or "") .. " " ..
        tostring(exportStatus and exportStatus.frames_done or 0) .. "/" .. tostring(exportStatus and exportStatus.frames_total or 0)
    elseif exportFinished then
      exportStateText = exportSuccess and ("Export DONE: " .. exportPath) or ("Export failed/cancelled: " .. tostring(lastAction))
    end
    mimita.gui.label({ id = "exportStateLabel", text = exportStateText,
      x = 524, y = 446, w = 860, font_role = "label", text_color = { r = 0.94, g = 0.86, b = 0.72, a = 1 } })
    local startBtn = mimita.gui.button({ id = "exportStartButton", text = "Start Export",
      x = 524, y = 488, w = 150, h = 40, color = (exportStarted and not exportFinished) and { r = 0.26, g = 0.26, b = 0.30, a = 1 } or { r = 0.24, g = 0.48, b = 0.36, a = 1 }, font_role = "label" })
    local cancelBtn = mimita.gui.button({ id = "exportCancelButton", text = "Cancel Export",
      x = 686, y = 488, w = 150, h = 40, color = (exportStarted and not exportFinished) and { r = 0.52, g = 0.22, b = 0.22, a = 1 } or { r = 0.28, g = 0.22, b = 0.26, a = 1 }, font_role = "label" })
    local closeBtn = mimita.gui.button({ id = "exportCloseButton", text = "Close",
      x = 848, y = 488, w = 120, h = 40, color = { r = 0.28, g = 0.32, b = 0.42, a = 1 }, font_role = "label" })
    clicked.exportStart = startBtn.clicked
    clicked.exportCancel = cancelBtn.clicked
    clicked.exportClose = closeBtn.clicked
    mimita.gui.label({ id = "exportHelpLabel",
      text = "Choose settings, then Start Export. Cancel Export requests C09 job cancellation; output uses the real 3D frame provider.",
      x = 524, y = 548, w = 860, font_role = "label", text_color = { r = 0.66, g = 0.74, b = 0.84, a = 1 } })
  end

  if clicked.mediaRefresh then
    refreshRecordings()
  end
  if clicked.openReplay then
    local picked = mimita.video.media({ action = "pick_replay" })
    if type(picked) == "table" and picked.ok and type(picked.path) == "string" then
      importRecordingByPath(picked.path, "native_picker")
    else
      lastAction = "replay-picker-cancelled"
    end
  end
  if clicked.importMusic then openAudioPicker() end
  for i = 1, 4 do
    if clicked["recordingRow" .. tostring(i)] and c07.mediaRecordings[i] then
      importRecording(c07.mediaRecordings[i], "browser")
      break
    end
  end

  if c07.exportOverlayOpen then
    if clicked.exportPreset1080 then c07.exportWidth, c07.exportHeight, c07.exportFps = 1920, 1080, "60"; emitExportSettings() end
    if clicked.exportPreset720 then c07.exportWidth, c07.exportHeight, c07.exportFps = 1280, 720, "30"; emitExportSettings() end
    if clicked.exportPreset480 then c07.exportWidth, c07.exportHeight, c07.exportFps = 854, 480, "30"; emitExportSettings() end
    if clicked.exportContainer then
      c07.exportContainer = c07.exportContainer == "mp4" and "mov" or "mp4"
      emitExportSettings()
    end
    if clicked.exportAudio then
      c07.exportAudio = not c07.exportAudio
      emitExportSettings()
    end
    if clicked.exportBrowsePath then
      local picked = mimita.video.media({ action = "pick_export_path" })
      if type(picked) == "table" and picked.ok and type(picked.path) == "string" then
        c07.exportPathText = picked.path
        emitExportSettings()
      else
        lastAction = "export-path-picker-cancelled"
      end
    end
    if clicked.exportClearPath then
      c07.exportPathText = ""
      emitExportSettings()
    end
    if clicked.exportStart then
      if exportStarted and not exportFinished then
        lastAction = "export-busy"
      else
        startExport()
      end
    end
    if clicked.exportCancel then cancelExport() end
    if clicked.exportClose then c07.exportOverlayOpen = false end
  end

  if clicked.back then
    mimita.video.editor({ action = "close", project_id = PROJECT_ID })
    lastAction = "closed"
  end
  if clicked.save then explicitSave() end
  if clicked.reopen then reopenProject() end
  if clicked.createCamera then createCamera() end
  if clicked.useRecordedCamera then useRecordedCamera() end
  if clicked.fovDown then adjustCameraFov(-5) end
  if clicked.fovUp then adjustCameraFov(5) end
  if clicked.posXMinus then adjustCameraPosition(-0.5, 0, 0) end
  if clicked.posXPlus then adjustCameraPosition(0.5, 0, 0) end
  if clicked.posYMinus then adjustCameraPosition(0, -0.5, 0) end
  if clicked.posYPlus then adjustCameraPosition(0, 0.5, 0) end
  if clicked.posZMinus then adjustCameraPosition(0, 0, -0.5) end
  if clicked.posZPlus then adjustCameraPosition(0, 0, 0.5) end
  if clicked.pitchMinus then adjustCameraRotation(-5, 0, 0) end
  if clicked.pitchPlus then adjustCameraRotation(5, 0, 0) end
  if clicked.yawMinus then adjustCameraRotation(0, 0, -10) end
  if clicked.yawPlus then adjustCameraRotation(0, 0, 10) end
  if clicked.rollMinus then adjustCameraRotation(0, -5, 0) end
  if clicked.rollPlus then adjustCameraRotation(0, 5, 0) end
  if clicked.keyPose then keyframeCameraPose() end
  if clicked.worldOpen then c07.openWorldSession() end
  if clicked.worldObjects then
    if not c07.worldOpen then c07.openWorldSession() else c07.refreshWorldObjects() end
  end
  if clicked.flyToggle then c07.toggleFlyMode() end
  if clicked.camRecorded then c07.activateCameraMode("recorded") end
  if clicked.camMain then c07.activateCameraMode("independent") end
  if clicked.worldRecorded then useRecordedCamera() end
  if clicked.worldPrev then
    if #c07.worldObjects > 0 then
      c07.worldSelected = c07.worldSelected - 1
      if c07.worldSelected < 1 then c07.worldSelected = #c07.worldObjects end
      c07.loadSelectedWorldObject()
    end
  end
  if clicked.worldNext then
    if #c07.worldObjects > 0 then
      c07.worldSelected = c07.worldSelected + 1
      if c07.worldSelected > #c07.worldObjects then c07.worldSelected = 1 end
      c07.loadSelectedWorldObject()
    end
  end
  if clicked.worldTrack then c07.trackSelectedWorldObject() end
  if clicked.worldHide then c07.toggleWorldVisibility() end
  if clicked.worldXMinus then c07.nudgeWorldObject(-0.5, 0, 0) end
  if clicked.worldXPlus then c07.nudgeWorldObject(0.5, 0, 0) end
  if clicked.worldYMinus then c07.nudgeWorldObject(0, -0.5, 0) end
  if clicked.worldYPlus then c07.nudgeWorldObject(0, 0.5, 0) end
  if clicked.worldZMinus then c07.nudgeWorldObject(0, 0, -0.5) end
  if clicked.worldZPlus then c07.nudgeWorldObject(0, 0, 0.5) end
  if clicked.splitVideo then splitSelectedVideoClip() end
  if clicked.zoomIn then
    local center = c07.timelineScrollUs + timelineViewSpanUs() / 2
    c07.timelineZoom = math.min(8.0, c07.timelineZoom * 1.5)
    c07.timelineScrollUs = math.max(0, math.floor(center - timelineViewSpanUs() / 2))
    c07.clampTimelineView()
    mimita.video.editor({
      action = "ui_event", project_id = PROJECT_ID, kind = "timeline_zoom",
      fields = { zoom = c07.timelineZoom, scroll_us = c07.timelineScrollUs, view_span_us = timelineViewSpanUs() },
    })
    lastAction = string.format("zoom:%.2fx", c07.timelineZoom)
  end
  if clicked.zoomOut then
    local center = c07.timelineScrollUs + timelineViewSpanUs() / 2
    c07.timelineZoom = math.max(1.0, c07.timelineZoom / 1.5)
    c07.timelineScrollUs = math.max(0, math.floor(center - timelineViewSpanUs() / 2))
    c07.clampTimelineView()
    mimita.video.editor({
      action = "ui_event", project_id = PROJECT_ID, kind = "timeline_zoom",
      fields = { zoom = c07.timelineZoom, scroll_us = c07.timelineScrollUs, view_span_us = timelineViewSpanUs() },
    })
    lastAction = string.format("zoom:%.2fx", c07.timelineZoom)
  end
  if clicked.zoomFit then
    c07.timelineZoom = 1.0
    c07.timelineScrollUs = 0
    c07.clampTimelineView()
    mimita.video.editor({
      action = "ui_event", project_id = PROJECT_ID, kind = "timeline_zoom",
      fields = { zoom = c07.timelineZoom, scroll_us = c07.timelineScrollUs, view_span_us = timelineViewSpanUs() },
    })
    lastAction = "zoom:fit"
  end
  if clicked.scrollLeft or clicked.scrollRight then
    local step = math.floor(timelineViewSpanUs() * 0.35)
    if clicked.scrollLeft then c07.timelineScrollUs = c07.timelineScrollUs - step else c07.timelineScrollUs = c07.timelineScrollUs + step end
    c07.clampTimelineView()
    mimita.video.editor({
      action = "ui_event", project_id = PROJECT_ID, kind = "timeline_scroll",
      fields = { scroll_us = c07.timelineScrollUs, view_span_us = timelineViewSpanUs() },
    })
    lastAction = string.format("scroll:%.2fs", c07.timelineScrollUs / 1000000)
  end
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

  -- Visible C08 audio editing controls.
  if clicked.audioImport then openAudioPicker() end
  if clicked.audioSplit then splitSelectedAudioClip() end
  if clicked.addVolumeKey then
    local clip = selectedAudioTimelineClip()
    if clip then
      updateVolumeKeyframe("insert", "", playheadUs, tonumber(audioClipsState[clip.id] and audioClipsState[clip.id].volume) or 1.0)
    else
      recordRejected("property.keyframe", "no audio clip selected", "clip-missing", "", "volume")
    end
  end
  if clicked.deleteVolumeKey then deleteSelectedVolumeKeyframe() end
  if clicked.snapToggle then
    snapEnabled = not snapEnabled
    emitAudioUi("snap.changed", { enabled = snapEnabled })
    lastAction = "snap:" .. (snapEnabled and "on" or "off")
  end
  if clicked.auditionToggle then
    auditionEnabled = not auditionEnabled
    if not auditionEnabled then
      auditionStopAtMs = 0
      mimita.video.preview({ action = "stop", project_id = PROJECT_ID, timeline_us = math.floor(playheadUs), fps = 60 })
    end
    local clip = selectedAudioTimelineClip()
    emitAudioUi("audition", {
      clip_id = clip and tostring(clip.id) or "",
      timeline_us = math.floor(playheadUs),
      playing = false,
      enabled = auditionEnabled,
      mode = "toggle",
      elapsed_ms = 0,
    })
    lastAction = "audition:" .. (auditionEnabled and "on" or "off")
  end
  if clicked.audioVolumeValue ~= nil then
    setSelectedAudioVolume(clicked.audioVolumeValue)
  end
  if clicked.audioFadeInUs ~= nil or clicked.audioFadeOutUs ~= nil then
    local clip = selectedAudioTimelineClip()
    if clip then
      local meta = audioClipsState[clip.id] or {}
      local fadeIn = clicked.audioFadeInUs
      if fadeIn == nil then fadeIn = math.floor(tonumber(meta.fade_in_us) or 0) end
      local fadeOut = clicked.audioFadeOutUs
      if fadeOut == nil then fadeOut = math.floor(tonumber(meta.fade_out_us) or 0) end
      setSelectedAudioFade(fadeIn, fadeOut)
    end
  end
  if clicked.audioBpmDown then
    local v = math.max(1, math.floor((tonumber(bpmInputText) or 120) - 5))
    bpmInputText = tostring(v)
  end
  if clicked.audioBpmUp then
    local v = math.min(9999, math.floor((tonumber(bpmInputText) or 120) + 5))
    bpmInputText = tostring(v)
  end
  if clicked.audioApplyBpm then applyTempoForSelected(tonumber(bpmInputText) or 120) end
  if clicked.audioAddLyric then addLyricAtPlayhead(lyricInputText) end

  if clicked.pickerImportPath then
    local path = string.match(tostring(pickerPathText or ""), "^%s*(.-)%s*$")
    pickerOpen = false
    importWav(path or "", "picker")
  end
  if clicked.pickerBrowse then
    local picked = mimita.video.media({ action = "pick_music" })
    if type(picked) == "table" and picked.ok and type(picked.path) == "string" and #picked.path > 0 then
      pickerOpen = false
      importWav(picked.path, "native_picker")
    else
      lastAction = "picker-native-cancelled"
    end
  end
  if clicked.pickerCancel then
    pickerOpen = false
    lastAction = "picker-cancelled"
  end
  for i = 1, 6 do
    if clicked["pickerCandidate" .. tostring(i)] and pickerCandidates[i] then
      local path = pickerCandidates[i]
      pickerOpen = false
      importWav(path, "picker")
      break
    end
  end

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
      markPreviewDirty()
      mimita.video.preview({ action = "pause", project_id = PROJECT_ID, timeline_us = math.floor(playheadUs), fps = 60 })
      lastAction = "paused"
    else
      playing = true
      playAccumulator = 0
      markPreviewDirty()
      mimita.video.preview({ action = "play", project_id = PROJECT_ID, timeline_us = math.floor(playheadUs), fps = 60 })
      lastAction = "playing"
      playbackSyncSample("playback_start")
    end
  end
  if clicked.pause then
    if playing then
      playing = false
      markPreviewDirty()
      mimita.video.preview({ action = "pause", project_id = PROJECT_ID, timeline_us = math.floor(playheadUs), fps = 60 })
      lastAction = "paused"
    end
  end
  if sliderChanged then
    playheadUs = math.floor(sliderValue * 1000000)
    if playheadUs < 0 then playheadUs = 0 end
    playing = false
    markPreviewDirty()
    auditionScrubAt(playheadUs, 350)
    lastAction = "scrubbed:" .. string.format("%.2f", playheadUs / 1000000) .. "s"
  end
  if clicked.renderPreview then renderPreviewPng() end
  if clicked.export then
    c07.exportOverlayOpen = not c07.exportOverlayOpen
    lastAction = c07.exportOverlayOpen and "export-panel-open" or "export-panel-closed"
  end
  if clicked.openOutput then openExportOutput() end

  -- Shared timeline pointer interactions (video and audio clips use the same
  -- body/edge handles; audio keyframe squares and empty-lane playhead seek).
  local pointerInTimeline = cursorX >= 68 and cursorX <= 1852 and cursorY >= 740 and cursorY <= 946
  if not pickerOpen then
    if mouseEdge and pointerInTimeline then
      local kfClip, kfFrame = findAudioKeyframeAt(cursorX, cursorY, 10)
      if kfClip and kfFrame then
        selectedAudioClipId = kfClip.id
        selectedAudioKeyframe = { clipId = kfClip.id, keyframeId = tostring(kfFrame.id or "") }
        selectedKeyframeClipId = kfClip.id
        dragState = {
          type = "keyframe", clipId = kfClip.id, keyframeId = tostring(kfFrame.id or ""),
          origTimeUs = tonumber(kfFrame.time_us) or 0,
          startX = cursorX, startY = cursorY, startMs = nowMs, spanUs = timelineViewSpanUs(),
        }
        lastAction = "selected-keyframe:" .. tostring(kfFrame.id or "")
      else
        local hitClip, region = timelineClipAt(cursorX, cursorY)
        if hitClip then
          if hitClip.kind == "audio" then
            selectedAudioClipId = hitClip.id
            selectedAudioKeyframe = nil
            selectedKeyframeClipId = hitClip.id
          else
            selectedClipId = hitClip.id
          end
          local meta = audioClipsState[hitClip.id] or {}
          local asset = audioAssetsState[tostring(meta.asset_id or "")] or {}
          dragState = {
            type = "clip", clip = hitClip, clipId = hitClip.id, kind = hitClip.kind,
            region = region, startX = cursorX, startY = cursorY, startMs = nowMs,
            spanUs = timelineViewSpanUs(),
            origTimelineStart = hitClip.timeline_start_us,
            origTimelineEnd = hitClip.timeline_end_us,
            origSourceStart = hitClip.source_start_us,
            origSourceEnd = hitClip.source_end_us,
            assetDurationUs = tonumber(asset.duration_us) or hitClip.source_end_us,
          }
          lastAction = "selected:" .. hitClip.id .. ":" .. tostring(region)
        else
          local seekRaw = timeFromXGlobal(cursorX)
          local snapped = snapTime(seekRaw, 18)
          playheadUs = snapped
          playing = false
          auditionScrubAt(playheadUs, 350)
          dragState = { type = "playhead", startX = cursorX, startY = cursorY, startMs = nowMs,
            lastSeekX = cursorX, spanUs = timelineViewSpanUs() }
          lastAction = string.format("timeline-seek:%.2fs", playheadUs / 1000000)
        end
      end
    end

    if dragState ~= nil then
      if mouseNow then
        if dragState.type == "playhead" and math.abs(cursorX - (dragState.lastSeekX or dragState.startX)) >= 4 then
          local seekRaw = timeFromXGlobal(cursorX)
          local snapped = snapTime(seekRaw, 18)
          if snapped ~= playheadUs then
            playheadUs = snapped
            playing = false
            auditionScrubAt(playheadUs, 350)
            lastAction = string.format("timeline-seek:%.2fs", playheadUs / 1000000)
          end
          dragState.lastSeekX = cursorX
        end
      else
        local ds = dragState
        dragState = nil
        local elapsedMs = math.max(0, nowMs - (ds.startMs or nowMs))
        local deltaUs = math.floor(((cursorX - ds.startX) / TRACK_W) * (ds.spanUs or timelineViewSpanUs()))
        if ds.type == "keyframe" then
          if math.abs(cursorX - ds.startX) >= 2 then
            local rawTime = ds.origTimeUs + deltaUs
            if rawTime < 0 then rawTime = 0 end
            local snapped = snapTime(rawTime, 24)
            local clip = findTimelineClip(ds.clipId)
            if clip then
              if snapped < clip.timeline_start_us then snapped = clip.timeline_start_us end
              if snapped > clip.timeline_end_us then snapped = clip.timeline_end_us end
            end
            if snapped ~= ds.origTimeUs then
              updateVolumeKeyframe("move", ds.keyframeId, snapped, nil)
            end
          end
        elseif ds.type == "clip" and math.abs(cursorX - ds.startX) >= 2 then
          if ds.kind == "audio" then
            local clip = ds.clip
            if ds.region == "body" then
              local raw = ds.origTimelineStart + deltaUs
              if raw < 0 then raw = 0 end
              local snapped, snapKind, snapApplied = snapTime(raw, 24)
              commitAudioMove(clip, snapped, elapsedMs, raw, snapped, snapKind, snapApplied)
            elseif ds.region == "in" then
              local raw = ds.origTimelineStart + deltaUs
              if raw < 0 then raw = 0 end
              local snapped, snapKind, snapApplied = snapTime(raw, 24)
              if snapped < 0 then snapped = 0 end
              local newSrcStart = ds.origSourceStart + (snapped - ds.origTimelineStart)
              local minDur = math.max(1000, math.floor((ds.spanUs or 10000000) / TRACK_W))
              if newSrcStart < 0 then
                newSrcStart = 0
                snapped = ds.origTimelineStart + (newSrcStart - ds.origSourceStart)
              end
              if ds.origSourceEnd - newSrcStart < minDur then
                newSrcStart = ds.origSourceEnd - minDur
                snapped = ds.origTimelineStart + (newSrcStart - ds.origSourceStart)
              end
              if newSrcStart >= 0 and newSrcStart < ds.origSourceEnd then
                commitAudioTrim(clip, "in", newSrcStart, ds.origSourceEnd, snapped, elapsedMs, raw, snapped, snapKind, snapApplied)
              end
            else
              local raw = ds.origTimelineEnd + deltaUs
              local snapped, snapKind, snapApplied = snapTime(raw, 24)
              local newSrcEnd = ds.origSourceEnd + (snapped - ds.origTimelineEnd)
              local minDur = math.max(1000, math.floor((ds.spanUs or 10000000) / TRACK_W))
              if newSrcEnd > ds.assetDurationUs then
                newSrcEnd = ds.assetDurationUs
                snapped = ds.origTimelineEnd + (newSrcEnd - ds.origSourceEnd)
              end
              if newSrcEnd - ds.origSourceStart < minDur then
                newSrcEnd = ds.origSourceStart + minDur
                snapped = ds.origTimelineEnd + (newSrcEnd - ds.origSourceEnd)
              end
              if newSrcEnd > ds.origSourceStart then
                commitAudioTrim(clip, "out", ds.origSourceStart, newSrcEnd, ds.origTimelineStart, elapsedMs, raw, snapped, snapKind, snapApplied)
              end
            end
          else
            local clip = ds.clip
            if ds.region == "body" then
              local raw = ds.origTimelineStart + deltaUs
              if raw < 0 then raw = 0 end
              local snapped, snapKind, snapApplied = snapTime(raw, 24)
              commitVideoMove(clip, snapped, elapsedMs, raw, snapped, snapKind, snapApplied)
            elseif ds.region == "in" then
              local raw = ds.origTimelineStart + deltaUs
              if raw < 0 then raw = 0 end
              local snapped = snapTime(raw, 24)
              local newSrcStart = ds.origSourceStart + (snapped - ds.origTimelineStart)
              if newSrcStart < 0 then
                newSrcStart = 0
                snapped = ds.origTimelineStart + (newSrcStart - ds.origSourceStart)
              end
              if newSrcStart >= 0 and newSrcStart < ds.origSourceEnd then
                commitVideoTrim(clip, "in", newSrcStart, ds.origSourceEnd, snapped, ds.origTimelineEnd, elapsedMs)
              end
            else
              local raw = ds.origTimelineEnd + deltaUs
              local snapped = snapTime(raw, 24)
              local newSrcEnd = ds.origSourceEnd + (snapped - ds.origTimelineEnd)
              if newSrcEnd > ds.origSourceStart then
                local newTlEnd = ds.origTimelineEnd + (newSrcEnd - ds.origSourceEnd)
                commitVideoTrim(clip, "out", ds.origSourceStart, newSrcEnd, ds.origTimelineStart, newTlEnd, elapsedMs)
              end
            end
          end
        end
      end
    end
  else
    dragState = nil
  end

  prevMouseDown = mouseNow
  if playing and (tickCounter % 30) == 0 then
    playbackSyncSample("playback")
  end
  if pendingWavDrop ~= "" then
    local path = pendingWavDrop
    pendingWavDrop = ""
    importWav(path)
  end
  if c07.pendingReplayDrop ~= "" then
    local path = c07.pendingReplayDrop
    c07.pendingReplayDrop = ""
    importRecordingByPath(path, "drop")
  end

  if exportStarted and not exportFinished and (tickCounter % 20) == 0 then
    local status = mimita.video.export({ action = "status", project_id = PROJECT_ID })
    if type(status) == "table" then
      exportStatus = status
      if status.finished then
        exportFinished = true
        exportSuccess = status.success == true
        exportStarted = false
        if status.result and type(status.result) == "table" then
          exportPath = tostring(status.result.path or "")
          if status.success then
            lastAction = "export-complete:" .. exportPath
          elseif status.cancelled or c07.exportCancelRequested then
            lastAction = "export-cancelled"
          else
            lastAction = "export-failed:" .. tostring(status.error or status.error_code or "")
          end
        else
          exportPath = tostring(status.output_path or "")
          if status.success then
            lastAction = "export-complete:" .. exportPath
          elseif status.cancelled or c07.exportCancelRequested then
            lastAction = "export-cancelled"
          else
            lastAction = "export-failed:" .. tostring(status.error or status.error_code or "")
          end
        end
      end
    end
  end

  if (tickCounter % 30) == 0 then
    refreshState()
  end
end)
