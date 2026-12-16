# C07 human-usable video editor — interface contract and runtime evidence

**Status:** C07 human-usable gameplay montage editor runtime-proven on generation
**1351** (`build/game/generation-1351/game-g1351.dll`, sha256
`7557af3b5c0241cc4aee3fc9069e6079c4a3f85ec0baa43453c79c3a631da3cd`) with visible
isolated scenario `video_editor_slice_v1`, run **`20261216_190534`**, verdict
**PASS**, **320 steps / 67 of 67 assertions**, execution complete. The C07
work is merged into the single canonical script
`scripts/apps/video-editor.luau` (sha256
`2f4f37dc28f54f19b3d18e81770c7104a733652cc4ff6fe3eb964963baf5c7f7`, the exact
source hash loaded by the passing run); the temporary
`scripts/apps/video-editor-c07.luau` duplicate was deleted after merge.

This is a gameplay montage editor milestone with real 3D preview/export, not a
claim of full C06/C08/C09 closure, Gate 1/Gate 2, human aesthetic acceptance, or
human responsiveness/feel acceptance. Earlier generation-1334 evidence used a
software placeholder export and is superseded; do not cite it as real 3D proof.

## Owners / files

- C07 owner: `opencode-creative-platform-agent1`, `issue-56cb9a62608a`.
- Lua editor application: `scripts/apps/video-editor.luau` (single canonical
  C07+C08 editor; capability-manifested, hot reloadable in the shared C03
  editor runtime project `video-editor-runtime`).
- C07 native launcher/bindings: `src/luau/luau-script-host.cpp`
  (`video.media`, `video.preview`, `video.editor` actions including
  `world_call`/`ui_event`/`camera_keyframed`/`save`/`reopen`/`close`, plus
  `video.export` wrappers).
- App UI image reload: `src/luau/luau-app-ui.{h,cpp}`, `src/gui/ui-system.h`,
  `src/gui/ui-system-render.cpp` (`gui.image` with `reload=true` for live 3D
  preview PNGs).
- Input determinism for visible GUI proof: `src/input/input-router.cpp`
  (host cursor callbacks/position sampling do not overwrite an
  agent-injected pointer across focus toggles; a real host mouse press
  reclaims pointer ownership).
- Main Menu double scaling fix: `src/gui/menus/main-menu.cpp`
  (`issue-ccb0a33b038f`).
- C09 real 3D provider/compositor consumed by C07 (peer owned):
  `src/replay/replay-frame-provider.cpp`, `src/creative/creative-video.cpp`
  (layer `camera_id` selection is parsed; C09 provider honors validated
  result/raw artifacts on teardown exit and agents' teardown-hang patch is in
  generation 1348+).
- C06 presentation/world owner (peer owned): `src/replay/replay-world.{h,cpp}`,
  `src/replay/video-project-store.cpp`.
- Registry/docs: `config/luau/capabilities.json`, `config/luau/mimita-api.luau`,
  `docs/specs/mods/luau-api-reference.md` (162 checked entries).
- Spec: `docs/specs/creator-tools/video-editor.md` rule
  `R-VIDEO-WORKFLOW-UI-01` and decision log.
- Visible scenario: `devscripts/scenarios/video_editor_slice_v1.json`.
- Offline checks: `devscripts/quality/test_creative_c07.py` (15/15 mutations),
  `devscripts/quality/test_creative_c08_ui.py` (15/15 mutations).

## Human editor workflow contract

### Media browser / direct schema-v2 import

- Native **Open Replay...** / **Import Music** pickers (`video.media` actions
  `pick_replay`, `pick_music`, `pick_export_path`), drag/drop, and **Refresh**
  list schema-v2 `.replaylog.jsonl` recordings through
  `video.media action="list_recordings"`.
- Browser rows display filename, duration in seconds, creation timestamp, size
  and supported/incomplete/unsupported category; clicking a row imports the
  schema-v2 stream directly through C01 `import` and C04 `timeline.clip
  action="add"` with no legacy `replay.save` JSON intermediate.
- Unsupported audio formats are rejected/displayed explicitly (WAV-first C08
  contract remains).

### Real 3D inline preview (C06/C09 provider)

- `video.preview action="frame"` runs the asynchronous C09 replay provider
  (`requestReplayPreviewFrame` / `pollReplayPreviewFrame`) and displays the
  returned PNG in the editor with `gui.image` (`reload=true`).
- Preview requests 640x360 frames; Lua clamps the requested timeline to the
  last valid frame (`duration - 16.667 ms`), polls while pending, retries after
  a failure cooldown, refreshes on scrub/play/edit/camera changes, and pauses
  inline preview refresh while export is active.
- Returned metadata is displayed and asserted: `camera_id`, `source_tick`,
  `non_black_pixels`, `distinct_colors`, `mean_luma`, `frame_sha256`, path.
  Failures emit `video_editor.preview.frame_failed`; no placeholder image is
  substituted.

### Timeline arrangement, shortcuts and persistence

- Shared timeline view with video, music/audio, marker tracks and playhead;
  zoom (+) / (-) / Fit (1.0x–8.0x), horizontal scroll buttons and scroll
  slider, clamp to project duration; clip body/edge drag and explicit Trim
  In/Trim Out / Clip ±1 s controls using atomic C04 `timeline.clip` `trim` /
  `move`; Split Video at playhead creates a copied clip (`clip1` -> `clip2`)
  and emits `video_editor.timeline.split`; split/delete/duplicate covers
  multiple clips.
- Keyboard shortcuts: **M** adds a marker at the playhead; **Ctrl+S**
  explicitly saves/reopens the C01 project; Save/Reopen controls mirror them.
- Play/Pause/scrub drives C04 timeline seek at 60 fps rational timing and makes
  inline preview real 3D.

### C06 world controls and camera switching

- Camera `camera-main` is a C01 camera object with C04 property tracks:
  `transform.position` (type `position`, linear), `transform.rotation` (type
  `rotation`, quaternion `[x,y,z,w]`, `quaternion_slerp`) and `fov` (scalar).
  Pos/Rot/FOV buttons keyframe at the playhead; yaw/pitch/roll/FOV adjustments
  and **Use Recorded** copy the C06 recorded camera pose at the source tick
  into keyframes before switching to independent camera mode.
- **Cam Rec** / **Cam Main** buttons explicitly switch the replay layer
  `camera_id` (`"recorded"` vs `"camera-main"`) and call
  `replay.world.camera_activate`; the composition layer carries matching
  `camera_id` so C09 preview and export use the selected camera.
- Native `video.editor action="world_call"` forwards bounded
  `replay.world.*` calls to `ReplayWorld::capabilityCall` with `project_id`
  injected. Lua controls provide **Open World**, **Objects** (stable object
  list/selection), object **Track**, position nudge overrides, **Hide/Show**
  visibility override, and **Fly** mode (WASD/QE movement plus preview drag
  mouse-look driving both `camera-main` keyframes and `replay.world.fly
  action="input"`). Source recording/state remains immutable through C04/C06
  overrides.

### Export settings, cancellation, validation, open output

- **Export** opens a settings overlay: 1080p60 (1920x1080/60), 720p30
  (1280x720/30), 480p30 (854x480/30), container MP4/MOV toggle, CRF slider
  12–30 (default 18), audio include toggle, optional explicit output path
  chooser/default path, Start Export, Cancel Export and Close.
- Cancel Export sends `video.export action="cancel"` and emits
  `video_editor.export.cancel_requested`; C09 reports cancelled render failure.
- Final export calls `video.export action="start"` with configured
  width/height/fps/container/crf/audio/output_path, reaches
  `video_editor.export.validated` with full decode and preview/export
  alignment, shows a notification, and **Open Output** requests folder reveal
  (`dry_run=false`).

## Visible evidence — run `20261216_190534`

- Build: generation **1351** (`build-request-aceffd31f060`, attempt
  `game-dll-20261216T185642407195Z-c62b07`, postmortem
  `.dev/build-timings/game-dll-20261216T185642407195Z-c62b07.json`; input-router
  agent-pointer ownership guard). Earlier generations on the path:
  1346 (attempt `0ee3dd`, C07 world bridge + C09 camera_id parse + provider
  teardown acceptance), 1347/1348 (C09 provider normal teardown + early
  terminate), 1349/1350 (input-router unfocused host cursor guard), 1351
  (agent cursor preserved across focus toggles).
- Scenario command: `python devscripts/dev-loop.py --scenario-file
  devscripts/scenarios/video_editor_slice_v1.json --json`.
- Result: verdict **PASS**, `execution_complete=true`, step failures none,
  **67/67 assertions passed**. Scenario result persisted at
  `logs/2026-12-16/20261216_190534/scenario-results/video_editor_slice_v1-scenario-video_editor_slice_v1-7c8d3f25.json`
  and copied to `docs/evidence/creative-c07/video_editor_slice_v1-result.json`.
- Journals: `logs/2026-12-16/20261216_190534/client-01/events.jsonl`,
  `logs/2026-12-16/20261216_190534/dev-loop/events.jsonl`.
- Loaded script: `scripts/video-editor.luau` (logical script path; actual file
  `scripts/apps/video-editor.luau`) source hash
  `2f4f37dc28f54f19b3d18e81770c7104a733652cc4ff6fe3eb964963baf5c7f7`; after
  merge the canonical file has the same sha256 byte-for-byte.

### Runtime event facts

- **Direct media import:** `video_editor.media.recordings.listed` with
  `action=list_recordings`; recording row click imported schema-v2 recording
  (`source_hash` `3f048f...`) and created `clip1` duration 10.6 s; no
  `replay.save` legacy intermediate.
- **Real 3D preview metrics:**
  - recorded camera, timeline 0 us/source tick 0: `non_black_pixels=97664`,
    `distinct_colors=10355`, `mean_luma=38.48`, `frame_sha256=d9f51b97...`.
  - recorded camera, timeline 4.0 s/source tick 240: `non_black_pixels=97914`,
    `distinct_colors=10266`, `mean_luma=38.95`, `frame_sha256=c4506b49...`.
  - independent `camera-main` at 2.0 s after keyframe/track/override/fly edits:
    `non_black_pixels=58241`, `distinct_colors=9043`, `mean_luma=20.98`,
    `frame_sha256=5378441a...` (camera selection/motion clearly changes
    rendered pixels; recorded -> camera-main switch emits
    `replay.world.camera.activated` and preview `camera_id` changes).
  - 1920x1080 `creative.render.preview` at 2.0 s:
    `non_black_pixels=523597`, `distinct_colors=23980`, `mean_luma=20.9878`,
    `frame_sha256=1abb7866...`; copied to
    `docs/evidence/creative-c07/c07_preview_2s_1920x1080.png`.
- **Timeline/camera/C06:** trim OUT at 4.0 s (`creative.timeline.clip.trimmed`
  end 4000000 us), clip +1 s then back, camera position/FOV/rotation
  keyframes (`video_editor.camera.keyframed` target `camera-main`), Use
  Recorded, split `clip1 -> clip2` at 2,000,000 us, zoom in and fit
  (`video_editor.timeline.zoom`, 2 events), scroll, marker `marker1` at 2.0 s
  via M shortcut, explicit save via Ctrl+S. C06 world: `replay.world.opened`
  (`project_id=video-video`), `replay.world.objects.listed` (27 objects),
  `replay.world.camera.tracked` (`camera-main` -> actor), position and
  visibility `replay.world.override.set` (position + visible false/true),
  `replay.world.fly.updated`, `replay.world.camera.activated` for `recorded`
  and `camera-main`.
- **Audio:** WAV drop imported `music1`, created `audio1` (0–10,000,000 us)
  through C08.
- **Save/reopen:** `video_editor.project.saved` explicit save revision 56,
  `video_editor.project.opened` revision 56, clip_count 2, missing_sources 0.
- **Export cancel + final:** export settings overlay changed preset
  720p30/1080p60, MOV/MP4, audio off/on; first export job
  `video-export-101437933681` cancelled (`video_editor.export.cancel_requested`
  requested=true + `creative.render.failed reason_code=cancelled`); final
  export job produced
  `replays/exports/video-video-video-export-101441503683.mp4` and emitted
  `video_editor.export.validated` width 1920, height 1080, fps 60,
  video_frames 240, `full_decode=true`, `preview_export_aligned=true`,
  `audio_present=true`; `creative.render.completed` followed;
  `video_editor.export.open_requested` mode=folder, dry_run=false,
  launched=true; `video_editor.app.close_requested`.
- **Prohibited events absent:** no `luau.script.failed`,
  `luau.api.denied`, `video_editor.export.invalid`,
  `creative.operation.rejected`, `process.crash`, or
  `video_editor.preview.frame_failed`.

### Independent export verification

Durable copies in `docs/evidence/creative-c07/`:

- `c07_real3d_export_20261216_190534.mp4` (sha256 matches source export;
  7,486,969 bytes, H.264 1920x1080 60/1 fps 240 frames + AAC 48 kHz stereo
  4.000 s, ~14.97 Mb/s; system `ffprobe`).
- `frames_20261216_190534/frame_{0_1,1_0,2_0,3_0,3_9}.png` extracted by system
  `ffmpeg`.
- `c07_preview_2s_1920x1080.png` (C09 1920x1080 preview at 2.0 s).

Pixel inspection with Python/PIL (full 1920x1080 frames):

| frame | nonblack px | distinct colors | mean luma | luma std |
|---|---:|---:|---:|---:|
| 0.1 s | 546814 | 137187 | 21.97 | 43.39 |
| 1.0 s | 533516 | 126071 | 21.04 | 41.50 |
| 2.0 s | 518632 | 82967 | 20.75 | 42.02 |
| 3.0 s | 513410 | 82182 | 19.99 | 40.59 |
| 3.9 s | 520829 | 85729 | 19.05 | 39.61 |

The frames contain non-uniform reconstructed 3D geometry, ground surface,
actors/objects and particles (visual inspection of extracted frame 2.0 s);
frames change over time as camera/animation state changes. Preview vs export
alignment at 2.0 s: RGB mean absolute error **3.153** (H.264 compression)
with 75.22% of pixels exact. Audio is non-silent (`volumedetect` mean
-17.9 dB, max -14.6 dB). System `ffmpeg -v error -i ... -map 0:a:0` / stream
decode exits cleanly.

## Verification runbook

- Offline: `python devscripts/quality/test_creative_c07.py` (15/15),
  `python devscripts/quality/test_creative_c08_ui.py` (15/15),
  `python devscripts/luau-api-docs.py --check`,
  `python devscripts/quality/test_capability_registry.py`,
  `python devscripts/quality/test_lua_app_layer.py`.
- Runtime: `python devscripts/dev-loop.py --scenario-file
  devscripts/scenarios/video_editor_slice_v1.json --json` on a published
  generation containing the C07/C09/C06 sources. Note provider previews take
  ~7–9 s each in this environment, so the full scenario takes ~3.5–4 min.
- Known non-C07 environment notes: preview render can fail transiently if an
  in-flight request becomes out of duration after an edit shortens the
  composition; the human workflow waits for the 4 s preview before trimming
  (scenario step `wait_preview_frame_4s`), and Lua retries after a cooldown.
  The C09 provider teardown crash root cause remains owned by C09; parent-side
  acceptance/termination handles it.
- Remaining open scope: full C06 gizmo/object-transform breadth, C08 advanced
  audio/effects/microphone/human listening, C09 full effect set and human
  aesthetic/performance acceptance; no Gate 1/Gate 2/human acceptance claimed.
