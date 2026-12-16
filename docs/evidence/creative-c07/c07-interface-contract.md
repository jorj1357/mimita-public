# C07 first playable video editor — interface contract and implementation notes

**Status:** source implemented and runtime-proven on generation 1334 (visible
isolated scenario `video_editor_slice_v1`, run `20261216_080340`, 49/49
assertions PASS). This is the intermediate playable slice, not full C07
closure. Full C07 acceptance remains dependent on formal C06/C08/C09
requirements; no Gate 1/Gate 2 or human acceptance is claimed.

## Owner / files

- C07 owner: `opencode-creative-platform-agent1`, `issue-56cb9a62608a`.
- Lua application script: `scripts/apps/video-editor.luau` (embedded into the
  C03 editor-runtime WorldProjectStore project `video-editor-runtime` by the
  native launcher; hot reloadable through the shared C03 runtime).
- Native entry/launcher and bindings: `src/luau/luau-script-host.{h,cpp}`:
  `launchVideoEditorProject`, `editorTick`, `stopVideoEditorProject`,
  `video.preview`, `video.editor`, `video.export`.
- Native menu flow/layout: `src/gui/gui-main.{h,cpp}` and
  `config/gui/create-video-menu.json` (`GUI_MENU_CREATE_VIDEO`,
  `GUI_MENU_VIDEO_EDITOR`).
- Capability registry/docs: `config/luau/capabilities.json` (`video.preview`,
  `video.editor`, `video.export`), generated `config/luau/mimita-api.luau`,
  `docs/specs/mods/luau-api-reference.md`.
- Visible runtime scenario: `devscripts/scenarios/video_editor_slice_v1.json`.
- Offline regression/mutation checks: `devscripts/quality/test_creative_c07.py`.
- WAV fixture: `docs/evidence/creative-c07/c07_music.wav` (10 s, 8 kHz mono
  PCM16 sine; decoded to 48 kHz stereo by the shared C08/miniaudio owner).

## Shared-owner contract used by the editor

1. **Project / persistence (C01):** `creative.create_project` kind `video`
   (`replays/video-<slug>`). Every persistent edit is a
   `mimita.creative.submit` operation; no private store is introduced.
2. **Timeline and camera (C04):** timeline `main`; tracks `video` and `audio`
   (`kind=video|audio`); video replay clips use `import` + `timeline.clip`;
   markers use `timeline.marker`; camera tracks target `camera-main` with
   `transform.position` (position), `transform.rotation` (rotation quaternion)
   and `fov` (scalar) property tracks and `property.keyframe` edits. Trim uses
   `timeline.clip` delete/add plus C01 `set` of source/timeline fields; move
   uses the canonical C04 `timeline.clip action="move" new_timeline_start_us`.
   Preview seek uses `MimitaCreative::seekTimeline` with fps `"60"`, giving
   exact rational source time/frame mapping.
3. **Composition (C09):** the editor owns the `c09_composition` C01 object
   (properties `width=1920`, `height=1080`, `fps="60"`, `duration_us`,
   `background`, `layers`, `audio`). It is written through C01 `create`/`set`
   (Agent2 permissive object validation for `c09_composition`). The primary
   replay layer uses id `camera-main` so C09's existing
   `state.properties[layer.id + "/fov"]` evaluation consumes the shared C04
   camera FOV keyframes in both preview and export. Additional clips use their
   clip id. Export uses `MimitaCreative::startVideoExport` (background,
   full-decode validation), `videoExportStatus`, `renderVideoPreview` and
   `openVideoExportOutput` with MP4/H.264/AAC.
4. **Audio (C08):** `audio.import` (`{asset_id, path}`) and `audio.clip`
   (`timeline_id="main"`, `clip_id`, `asset_id`, `track_id="audio"`,
   `source_start_us/source_end_us`, `timeline_start_us`, `volume`, fades)
   populate `state.audio.assets/clips` and mirror the timeline clip; WAV
   preview transport uses `MimitaCreative::audioTransportPlay/Seek/Stop`.
   WAV first; MP3 deferred.
5. **Replay-world / independent cameras (C06):** camera contract is
   `camera-main/transform.position`, `camera-main/transform.rotation`,
   `camera-main/fov`; C06 may evaluate the same C04 tracks. The slice does not
   claim C06 world-override editing or fractional replay-world reconstruction.
6. **C03 app layer:** the editor is an editor-context Luau script rendered via
   `LuauAppUi` widgets inside `GUI_MENU_VIDEO_EDITOR`; `editorTick` polls/runs
   the shared editor runtime while in the menu. Native Create -> Video calls
   `launchVideoEditorProject(projectId, title, error)`; the session file
   `video-editor-session.txt` supplies project id/title and up to eight recent
   saved replay JSONs (`listReplayClips`). The session writer joins fields
   with a literal tab (`"\t"`) and the Luau parser splits with `string.find`
   plain search (Lua patterns have no `%t`). The 1024x768 isolated window
   renders legacy Main Menu buttons double-scaled; the visible scenario keeps
   the design-coordinate click and also clicks the actually rendered CREATE
   button at design `(509,406)`, a harmless fallback when the first click
   succeeds. Tech-debt issue `issue-ccb0a33b038f` records the
   `src/gui/menus/main-menu.cpp` layout pre-scale plus `uiButton` design
   transform defect.

## Lua capability contract added

- `video.preview`: `{action="seek"|"play"|"pause"|"stop", project_id,
  timeline_us, fps, track_id}`. Emits `video_editor.preview.scrubbed`,
  `.played`, `.paused`, `.stopped`, `.failed` plus C04
  `creative.keyframe.evaluated` for `camera-main/fov` when present and C08
  `audio_editor.transport.*` when audio preview is active.
- `video.editor`: `{action="save"|"reopen"|"close"|"camera_keyframed"|
  "edit_rejected", project_id, ...}`. Save emits
  `video_editor.project.saved` (`source="editor_explicit_save"`); reopen uses
  `CreativeKernel::clearCache()` + `openProject` to reload durable state and
  emits `video_editor.project.opened`; camera keyframes emit
  `video_editor.camera.keyframed`; rejected edits emit
  `video_editor.edit.rejected`; close requests menu exit.
- `video.export`: `{action="start"|"status"|"cancel"|"preview"|
  "open_output", project_id, ...}` wrapping C09 APIs and surfacing C09 events
  (`creative.render.*`, `video_editor.export.*`).

## Visible workflow exercised by `video_editor_slice_v1.json`

1. `record_start gameplay`; wait 10 s; `replay.save` (JSON clip for the video
   project); `record_stop`.
2. `mainmenu` leaves gameplay to Main Menu.
3. Synthetic pointer/mouse clicks on native Main Menu `CREATE` ->
   Create `VIDEO` -> prefilled ISO-8601 `project_suffix` default `"video"` ->
   `CREATE PROJECT`; the app window opens automatically.
4. Project defaults 1920x1080/60 fps are shown/created.
5. Click `replayBtn1` imports the newest saved replay through C01 import +
   C04 timeline clip.
6. Timeline displays video/music/markers; play/pause and scrub to 4.0 s exercise
   `video.preview` + C04 seek.
7. Create camera, scrub 4.0 s, `+FOV` inserts 75-degree keyframe after the
   70-degree key at 0.
8. Drop WAV fixture on media drop target; C08 audio import + audio clip.
9. Trim Out at 4.0 s, move clip +1 s/-1 s, scrub to 2.0 s.
10. Add marker at 2.0 s.
11. Render C09 preview PNG at 2.0 s (midpoint of 4 s export).
12. Save and Reopen; revisions match.
13. Click Export -> C09 background MP4 (1920x1080, 60 fps, 240 frames,
    H.264/AAC) with full-decode validation and preview alignment.
14. Open Output requests folder reveal; Menu closes editor to Main Menu.

The scenario also asserts prohibited events are absent: script failure/API
denial, export failure/invalid and rejected C01 operations.

## Runtime evidence (generation 1334, run 20261216_080340)

- Scenario: `python devscripts/dev-loop.py --scenario
  devscripts/scenarios/video_editor_slice_v1.json`, pinned isolated visible
  run `20261216_080340`, verdict PASS, 49/49 assertions, execution complete.
  Game DLL: `build/game/generation-1334/game-g1334.dll`, sha256
  `7ba6b3da0ca0b501f3a9634503383a50347e1a367c803c1a70bdf23f9c3826e2`
  (host-load verified for both `client-01` and `server-01`). Build request
  `build-request-1140a9e645e3` (Agent3 C09 FFmpeg validation fix, note
  `273777f1c604`); C07 source compiled into this generation and C07 build note
  `8f425ae4da6a` was attached earlier.
- Persisted result: `docs/evidence/creative-c07/video_editor_slice_v1-result.json`;
  client journal `logs/2026-12-16/20261216_080340/client-01/events.jsonl`;
  dev-loop journal `logs/2026-12-16/20261216_080340/dev-loop/events.jsonl`.
  Measurement report: `docs/evidence/creative-c07/measure-events-20261216_080340.json`
  (`python devscripts/measure-events.py 20261216_080340 --instance client ...`).
- Editor app launched through native Main Menu -> Create -> Video: project
  `video-video` title `2026-12-16T08:04:10Z-video`, C03 runtime project
  `video-editor-runtime`, script `scripts/video-editor.luau` source hash
  `a8ba9586b0e3aa4226c9822757c996c1b0b64288aa49f1c43ea6473ca1c563c1`.
- Editing proof: replay clip import, play/pause/seek to 4.0 s (exact
  rational times e.g. `269/250` s), camera `camera-main` FOV keyframes 70 at
  0 s and 75 at 4.0 s with C04 evaluated 72.5 at 2.0 s and 73.75 at 3.0 s;
  WAV `music1` imported (48 kHz stereo, 10 s, 480000 frames, waveform hash
  recorded); audio clip `audio1` mirrored on timeline `main`; trim to
  `0..4000000` us source/timeline and two `creative.timeline.clip.moved`
  events (+1 s then 0); marker at 2.0 s; save revision 32 reopened revision
  32 with 1 clip/1 track and 0 missing sources.
- Preview: `creative.render.preview` id `preview-61656443075`, 1920x1080 PNG,
  frame 120 at 2.0 s, pixel sha256
  `18c1d6281be5ce6814178ed36af623488eb417f525871fc42b2260dad8b0d6b5`.
  Copied to `docs/evidence/creative-c07/c07_preview_2s_1920x1080.png`
  (file sha256
  `934697a27155840e999179b8cc8cdc6c28d0fb237c1639a8ac0366a3365a1821`,
  independent `ffprobe` decode 1920x1080 rgb24 PNG).
- Export: job `video-export-61663643412` reached validate and completed in
  background (`worker_ms` ~93.2 s, main-thread max poll ~0.51 ms).
  `video_editor.export.validated` reports mp4/H.264 High 1920x1080 60 fps,
  240 frames / 4000 ms, AAC 48 kHz stereo 384000 decoded samples, audio sync
  error 0 ms, full decode true, preview/export aligned mean diff 0.0,
  decoded-video comparison unavailable via MFCreateSourceReaderFromURL
  (`decoded_mean_diff=255` sentinel, `decoded_frame_compared=false`).
  MP4 output:
  `replays/exports/video-video-video-export-61663643412.mp4`, 356421 bytes,
  sha256 `11e0d64a3920462571d066a9fe8544ccd231549187282ab535b06a80fd1955b3`
  (copied to `docs/evidence/creative-c07/c07_export_1920x1080_60fps_4s.mp4`).
- Independent verification with system ffprobe/ffmpeg (not bundled tool):
  `ffprobe -show_format -show_streams -count_frames` confirms H.264 High
  1920x1080 yuv420p 60/1 fps and AAC LC 48000 Hz stereo; `ffmpeg -v error -i
  ... -f null -` exits 0; `volumedetect` mean -17.9 dB / max -14.6 dB across
  4.00 s duration (non-silent audio present).
- Notification/open/close: `video_editor.export.notification.shown` with
  `shown=true`, `video_editor.export.open_requested`
  (`dry_run=false`, `launched=true`, folder mode on `replays/exports`), and
  `video_editor.app.close_requested` action `close`.
- Prohibited events (script failure, API denial, export failed/invalid,
  rejected edit) absent. C09 notes: bundled `tools/ffmpeg.exe` is file-protocol
  only, so C09 validation now decodes via libx264 to null and writes
  `-progress` to a file; earlier C07 attempts failed validation on `-progress
  pipe:1` (run `20261216_075431`) or low disk at render (freed C07 failed
  workdir; Agent3 retried build).

## Verification runbook

- Offline: `python devscripts/luau-api-docs.py --check`,
  `python devscripts/quality/test_capability_registry.py`,
  `python devscripts/quality/test_creative_c07.py`,
  `python devscripts/quality/test_lua_app_layer.py`.
- Build: root dev-loop only, after `build-note.py` and approved build request.
  C07 notes: `fb3601b21fbc` (initial) and `8f425ae4da6a` (follow-up).
  Generation 1334 was published by `build-request-1140a9e645e3`.
- Runtime: `python devscripts/dev-loop.py --scenario
  devscripts/scenarios/video_editor_slice_v1.json` (pinned isolated visible
  run; record run id/generation/journal and inspect the exported MP4).
- Human acceptance of responsiveness/CapCut-like feel and full C06/C08/C09
  capabilities remain separate and open.
