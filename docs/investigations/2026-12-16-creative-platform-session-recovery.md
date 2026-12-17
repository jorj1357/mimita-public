# Creative platform session recovery — 2026-12-16

**Recovery snapshot:** 2026-12-17T00:50Z (19:50 EST, 2026-12-16)  
**Repository:** `C:\mimita-v9`  
**Master issue:** `issue-7fa82d2dcce5`  
**Recovery branch / HEAD:** `codex/creative-studio` @ `8ccb85b0058f1c9bb4abe219739f41c8868579e3`  
**Purpose:** recover the state after the OpenCode session database was deleted, without restarting completed work or
silently promoting unverified requirements to done.

> **Bottom line.** The creative platform reached a real, merged, pushed milestone on 2026-12-16: the C07 Lua video
> editor can import schema-v2 gameplay recordings, edit a timeline, use a real C06/C09 3D preview and export a real
> 3D H.264/AAC MP4. Generation 1351 proved the full 67-assertion editor scenario, and generation 1352 proved the
> real-3D compositor scenarios (main 67/67 and perf 11/11). Those changes are committed in `8ccb85b00` and pushed to
> `origin/codex/creative-studio`. Recovery then ran the canonical C07 scenario on current generation 1352: all 65
> functional/positive assertions passed and a valid 4 s real-3D MP4 was produced, but the strict run **FAILED 65/67**
> because the provider child still produced one `process.crash` (access violation) and the editor emitted 14
> `preview-busy` failures during preview refresh. This is not a clean current-generation proof. C10 source work was
> lost with a temporary directory; C11–C13 are unimplemented; C06/C07/C08/C09 still have explicit partial scope; and
> human use has not been captured as structured Gate 2 evidence.

## 1. Current branch and commit

| Item | State |
|---|---|
| Current branch | `codex/creative-studio` |
| HEAD | `8ccb85b0058f1c9bb4abe219739f41c8868579e3` (`rocket leuage mode like actual match like what`) |
| Upstream | `origin/codex/creative-studio` at the same commit (ahead 0 / behind 0 before recovery runtime checks) |
| Remote | `git@github.com-jorj:jorj1357/mimita-public.git` |
| Pre-existing uncommitted changes | `config/analytics.json` (launch-count update only), `devscripts/blender-ai` submodule/dirty status. None are creative source. |
| Recovery-time runtime output | The isolated C07 rerun rewrites the tracked demo project under `creative-projects/video-video/`; this is runtime output, not new source work. |

The branch contains unrelated concurrent work (Vehicle Match / RocketGPU / Whiskers AI). The creative work was committed
inside the same shared-checkout commits rather than in its own merge commits, so commit subjects are not a reliable index
of creative state. The durable index is the changelog, specification, issue discussion, evidence file and the files
themselves.

## 2. Latest verified pushed state

The last pushed creative implementations are in `8ccb85b00` (2026-12-16 15:15:11 -0500 / 20:15Z), which includes the
creative work whose latest source edits finished at 19:28Z. The earlier creative foundation commit is `ae7f3c390`
(`supposeddl working ivdido editor general capabiltis`, 2026-12-15 23:51 -0500).

The final creative proof chain before that commit was:

| Workstream | Latest proof before session loss | Persisted evidence |
|---|---|---|
| C07 editor | gen 1351, `video_editor_slice_v1`, run `20261216_190534`, PASS 67/67 (320 steps), proof `evidence-cbe439586ecf` | `docs/evidence/creative-c07/` |
| C08 audio UI | gen 1342, `video_editor_audio_controls_v1`, run `20261216_173458`, PASS 62/62, proof `evidence-2767789af967` | `docs/evidence/creative-c08/` |
| C09 real 3D | gen 1352, `creative_c09_video_export_v1`, run `20261216_192435`, PASS 67/67; perf run `20261216_192157`, PASS 11/11 | `docs/measurements/2026-12-16-c09-real3d-{export,perf}.json` |
| C06 generalized presentation | gen 1346, `creative_c06_replay_world_v1` PASS 76/76 and `creative_c06_presentation_v1` PASS 23/23; later consumed by C09/C07 | `docs/changelogs/2026-12-16/20261216_1854-*.md` |
| C01/C02/C04/C05/C03/C14/C15 foundations | gen 1316–1321 issue-scoped proofs (details below) | `docs/evidence/`, `docs/investigations/` |

**Commit/push does not mean issue closure.** The issue board still has C01, C02, C04, C05, C06, C07, C08, C10, C14,
C15 as `assigned` and C11–C13 as `new`; only C03 and C09 are `done`. Issue state is therefore stale relative to the
runtime evidence in both directions (see §13).

**Post-merge canonical rerun.** Before session loss, reruns after merging the temporary C07 script into canonical
`scripts/apps/video-editor.luau` were blocked at isolated test-server startup. Recovery executed the canonical scenario
on current generation 1352 (run `20261217_004646`): it completed all steps and exported a valid real-3D MP4, but
returned **FAIL 65/67** on strict absence assertions (`process.crash` and `preview-busy` failures). See §10 and the
addendum for exact evidence. This is a new current-generation finding, not a reason to discard the gen 1351 proof.

## 3. Current build generation and canonical artifact

| Item | Value |
|---|---|
| Published game generation at the start of recovery | **1352** (`build/game/current.json`) |
| DLL | `build/game/generation-1352/game-g1352.dll` |
| DLL SHA-256 | `d9540af58a07489b04ee6302ba9882f54a683a9e729fc081700073efa7b1262a` |
| Source revision | `b36377a7d219b2fd11359fb202517702670aee41bc2aa79dd97ddd096313baf4` |
| Build attempt / request | `game-dll-20261216T190300768350Z-46bacd` / `build-request-ebdddc0946fd` |
| Total build | 357.6 s (compile 198.3 s, link 58.5 s); slowest file `src/creative/creative-video.cpp` at 192.9 s |
| Canonical C07 script | `scripts/apps/video-editor.luau` SHA-256 `2f4f37dc28f54f19b3d18e81770c7104a733652cc4ff6fe3eb964963baf5c7f7` |

Recovery compared the generation-1352 build snapshot with the current tree for the creative native files:
`src/creative/creative-video.cpp`, `creative-kernel.cpp`, `replay/replay-world.cpp`,
`replay/replay-frame-provider.cpp`, `luau/luau-script-host.cpp`, and `input/input-router.cpp` are byte-identical.
The canonical Lua script is loaded from the working tree and is the hash proved by the last scenario before merge.
**Generation 1352 is therefore the current integrated generation for creative work**, even though it predates the final
Vehicle Match commit and the later push.

Caveats:

- The shared dev-loop was still running a different pinned EXE artifact from 2026-12-15 (`b72fd6d5...`, source
  generation 39) with unrelated batch changes pending. A normal launch through that shared loop is not automatically the
  same as an isolated run pinned to generation 1352. Use `--start-test-run --test-game-generation 1352` or a current
  isolated run for creative verification until the shared loop is intentionally relaunched.
- Higher historical generations (none above 1352 at recovery time) are not automatically current; compare manifests,
  DLL hashes and build records.
- The C09 perf scenario's generated replay fixture and MP4 are runtime outputs under `replays/`, not tracked source.

## 4. Recovered agent responsibilities

The four creative agents are all `inactive`/session-ended. Their coordination records and leases show no live creative
ownership. Do not treat their old `active` agent rows as current work.

| Agent | Actual last scope | Key ownership / files | State |
|---|---|---|---|
| Agent 1: `opencode-creative-platform-agent1` | C14 verification foundation, C15 licensing, C10 first-slice design, then C07 integration and human editor workflow | `scripts/apps/video-editor.luau`; C07 native bindings in `src/luau/luau-script-host.cpp`; `src/luau/luau-app-ui.*`; GUI image reload; `src/gui/menus/main-menu.cpp`; `src/input/input-router.cpp`; C14 scripts/fixtures; C15 decisions/notices | Session ended 19:16Z. C14/C15 docs/tests and C07 editor committed. C10 first slice was never merged. |
| Agent 2: `creative-kernel-agent2` | C01 creative kernel, C04 properties/keyframes/time/timelines, C08 audio backend and visible audio controls | `src/creative/creative-kernel.*`, `creative-property.*`, `creative-time.*`, `creative-timeline.*`, `creative-service.*`, `creative-commands.*`, `creative-audio*`; C08 Lua/native bindings and tests | Session ended 17:40Z. C01/C04/C08 source and runtime proofs are in the tree; full DAW remains open. |
| Agent 3: `creative-c02-agent3` | C02 capability registry, C03 Lua application layer, C09 compositor/effects/real-3D provider/export | `src/luau/capability-registry.*`, `src/luau/luau-app-ui.*`, `src/luau/luau-runtime.*`; `src/creative/creative-video.*`, `src/replay/replay-frame-provider.*`; C09 scenarios/verifiers | Session ended 19:28Z. Real-3D provider proof on gen 1352 is committed; C09 issue marked done with explicit follow-ups. |
| Agent 4: `opencode-creative-platform-agent4` | C05 recording completeness follow-up, C06 replay-world reconstruction/cameras/presentation, C07/C09 integration support | `src/replay/replay-world.*`, `src/replay/video-project-store.cpp`, C06 scenarios/tests | Session ended 19:13Z. Generalized `PresentationFrame`, direct schema-v2 import and bounded event summaries are committed. |

Other coordination records (`vehicle-match-ui`, `vehicle-ai-impl`, etc.) belong to unrelated Vehicle Match work and
were still live/active at recovery time. Do not stop or adopt them.

### Coordination evidence found

- `devscripts/agent-coord.py board` shows the four creative agents inactive; their leases are released or expired.
- No pending creative build request remains. The last creative request was C09 request 899 / gen 1352, `published`.
  Request 894 was rejected as superseded; later requests were Vehicle Match.
- No durable handoff file exists for the four creative agents. Their changelogs are the de-facto handoff records; the
  specs and issue discussions contain the decisions and interface contracts.
- Exact session database/chat transcripts are gone. The `.dev/agent-coord/brain.db` and `events.jsonl` survive, as do
  the repository files, changelogs, scenario results and evidence directories.

## 5. Completed workstreams (issue-scoped, not full program acceptance)

No workstream is fully complete against every original requirement, but these foundations are implemented and have
credible runtime evidence:

| Workstream | What is completed | Evidence | What is not claimed |
|---|---|---|---|
| C01 Creative kernel | Project/branch/revision/journal operations, operation pipeline, persistence/reopen, canonical serialization, undo hooks, offline authority path, Lua/console access | gen 1316 runs `040701` 25/25, `040738` 24/24, `040812` 2/2, `040830` 5/5; later C01 console/Lua/persist regressions in gen 1332; stage-4 ledger | Full cross-process replication/network authority and full program Gate 1 |
| C02 Capability registry | Schema-v2 `config/luau/capabilities.json`, `functions list/describe/call/remote`, console/Lua discovery, permission/remote-safe enforcement, docs/stub generation, CI validation | `capability_registry_v1` gen 1312 run `20261216_023508` PASS 33/33; gen 1316 run `040849`; ledger runtime proof; 11 tests | Remote execution/collaboration use, full permission governance |
| C03 Lua application layer | Lua-authored windows/widgets/input/render targets/dialogs/clipboard/jobs/notifications; sandbox fixes; per-script hot reload with state migration and last-good; 156-entry registry | gen 1321 `lua_app_layer_v1` run `20261216_044230` PASS 49/49; `lua_sandbox_regression_v1` PASS 11/11; proof `evidence-a0b9e6c22600`; issue marked done | Shader-defined effects beyond PostFX, native interactive dialog depth, collaborative replication, Gate 2 |
| C04 Shared creative infrastructure | Typed properties; generalized keyframes/interpolation; rational clocks/time remapping; timelines/tracks/clips/markers; operations; Lua exposure; shared helpers | Offline 263 checks + mutations; gen 1321 `creative_c04_demo_v1` 41/41, `creative_c04_reload_v1` 6/6, `creative_c04_lua_v1` 23/23; tested again through C07/C08/C09 | Full property inspector/gizmo/shortcut UI reuse, all curve types, runtime budgets |
| C05 Recording completeness | Schema-v2 `.replaylog.jsonl`; stable IDs; actor/vehicle/world/HUD/effects/audio capture in supported categories; checkpoints/sidecar; hashing; verify/inspect/async dispatch; explicit unsupported categories | gen 1316 completeness 40/40, vehicle 29/29, mutations 6/6; runs `040913`, `041108`, `041313`; evidence directory | Full skeletal rig, ragdoll joint physics, captions, voice chat (explicitly unsupported); end-to-end acceptance belongs to C07/C09 |
| C14 foundation (partial) | `creative-verify.py` fixtures/mutations/convergence/perf/Gate-1 pack/fault matrix; evaluator duplicate-id and tolerance support; suite-runner docs; persisted verification report | Changelog `20261215_1908-*`; 17+20+15 offline tests at the time; no product-source change | Product-dependent live harness coverage, full Gate 1/2 protocol, current-generation revalidation |
| C15 decisions/notices (partial) | Notice file, machine-readable decisions for all 16 external candidates, licensing spec/codec owner matrix, checker and 13 tests | `2026-12-15-creative-platform-license-decisions.json`; checker tests | Owner gates and redistribution compliance are still open |

## 6. Partially completed workstreams

| Workstream | Implemented | Remaining |
|---|---|---|
| C06 Replay-world editing / cameras | Stable addresses; schema-v2 direct import in C04; C01/C04 overrides; inserted objects/lights; effect visibility; independent cameras; position/quaternion/roll/FOV; tracking; fly; generalized worker-safe `PresentationFrame` with entities/HUD/assets/weapons/projectiles/lifecycle; bounded event summary; Lua/console exposure; C07/C09 integration | Full 3D transform gizmos; property inspector breadth; editing weapons/projectiles/HUD styling/decals/particles beyond recorded semantics; human usability; full skeletal/ragdoll/captions/voice-chat unsupported; consume every presentation channel in C09 rendering |
| C07 Video editor | Canonical single Lua editor `scripts/apps/video-editor.luau`; direct schema-v2 import, refreshable media browser/pickers/drag-drop; real async 3D inline preview; timeline zoom/scroll/play/scrub/trim/split/move/multiple clips; markers M; Ctrl+S; save/reopen; camera pose/FOV keyframes; Use Recorded; Cam Rec/Cam Main; world object list/tracking/nudge position/visibility overrides/fly/mouse-look; WAV audio controls; export settings/cancel/real MP4/MOV export/open output | Human-driven polish and responsiveness; full inspector/gizmos; full effect/track breadth (titles/transitions/adjustment UI, multiple overlays, broad media); more robust plan/undo visibility; missing-media relink UI verification; structured human acceptance; portable package UX; full C06/C08/C09 closure |
| C08 Audio / DAW | WAV decode/probe/waveform; multiple clips; drag/trim/split; volume; fades; volume keyframes; BPM/beat/lyric markers & annotation storage; musical snapping; scrub audition; shared undo; mix/export; visible Lua controls | MP3 encoding (license decision), advanced DAW arrangement/pattern/piano-roll/effects rack, live speed/pitch/resample beyond the first slice, microphones/voice chat, broader codecs, effects, human listening acceptance |
| C09 Compositor / effects / export | Deterministic offscreen compositor; per-layer effect stack; adjustment layers; image/text overlays; declarative/Lua effect path; audio mix; FFmpeg external-process encode; MP4/MOV; full-decode validation; background job/notification/open; portable package roundtrip; **real process-isolated 3D replay frame provider** replacing placeholders; C04 camera/remap; C06 state/override consumption; async preview; performance fixture | Full C06 entity/HUD/weapon/projectile rendering (available in C06 API, not all consumed); imported arbitrary video-file decoding; true temporal motion blur; broader formats (MKV/AVI); package-in-MP4; GL/PostFX offscreen shader path breadth; provider teardown crash root cause (mitigated by parent acceptance/termination); export performance; Gate 2/human visual acceptance; redistribution compliance |
| C10 Servers/assets | Only Stage 1–2 specification and a design note in the architecture spec | No source in the repository. The external WIP under `Temp/opencode/c10wip/` did not survive. Asset registry/sync, offline/private/public policy, transfer queue/dashboard, auto-download policy and tests must be started from the spec, not recovered as files. |

## 7. Missing workstreams

- **C11 Collaboration core** (`issue-85aa7124fd13`): spec complete in investigation/architecture; no implementation. Canon,
  mirror, view, fork, authoritative ordering, per-operation conflict handling, presence/following, convergence, project
  history UI and sync/reconnect/fork workflows are absent. This is not a small C07 follow-up; it depends on C01 and C10.
- **C12 Governance and safety** (`issue-caa9d07795b2`): spec complete; no implementation. Granular permissions, durable
  approval requests/inbox, author-scoped collaborative undo/redo beyond local single-author undo, script/asset
  security boundaries and destructive-action policy remain missing.
- **C13 Durability and host migration** (`issue-af4e159c96e5`): spec complete; no implementation/proof. Autosave/crash
  recovery, reconnect/offline fork, authority epochs/fencing, stale-host rejection, partition guarantees and host
  migration remain missing.
- **C10 asset service** (`issue-e60d14559ef0`): source missing as above.
- **Program-wide Gate 1 and Gate 2**: individual scenarios are green, but the whole original capability ledger and the
  human acceptance protocol have not been closed. Do not describe the platform as finished.

## 8. Remaining verification gaps

1. **Canonical current-generation rerun is FAIL (65/67), not clean.** The recovery run on gen 1352 completed the full
   workflow and produced a validated 4 s real-3D export, but failed the two strict negative assertions
   `A-V07-ABSENT-PROCESS-CRASH` (one access violation in the replay/export child) and
   `A-V07-ABSENT-VIDEO_EDITOR-PREVIEW-FRAME_FAILED` (14 `preview-busy: too many outstanding replay preview requests`
   events). The gen 1351 PASS 67/67 remains valid historical evidence for that build; the current generation needs these
   two defects fixed and re-proved before claiming a clean current-generation C07 Gate 1. Do not weaken either assertion.
2. **Proof/issue bookkeeping is inconsistent.** The issue-evidence table for C09 still shows only the gen 1334 proof
   (`evidence-0cd1fa7d6c4b`/`evidence-779e3c36fd7e`) even though the changelog and measurements prove real 3D on gen
   1352. C01/C02/C04/C05 runtime proofs are ledger/doc records rather than all attached to the issue; C06 has proofs
   through gen 1351; C07 has `evidence-cbe439586ecf`; C08 has gen 1342 proof. Issue state (assigned vs done) and proof
   links need reconciliation, without deleting the historical gen 1334 records.
3. **Capability ledger is stale.** The latest `docs/investigations/2026-12-15-creative-platform-capability-matrix.json`
   still reflects the stage-4 snapshot around 04:08Z (C06/C07/C08/C09 are marked "pending claim"/"unlocked", C09 still
   carries placeholder-era capability descriptions). It has not been updated for the 17:30–19:28Z real-3D/editor proofs.
   Counts remain 102 capabilities / 36 requirements, with 38 MISSING, 32 PARTIAL, 28 IMPLEMENTED, 1 DUPLICATED,
   1 NATIVE_ONLY, 2 VERIFIED at that snapshot. Those counts are historical, not current truth.
4. **C09 spec/issue closure is broader than the proof.** Marking `issue-54de55cb8e5e` done is justified only for its
   Gate 1 first slice, not for imported video decode, full effect roster, temporal motion blur, MKV/AVI, all C06
   channels, or human acceptance; those remain written follow-ups in the spec.
5. **No program Gate 1.** The historical C14 Gate-1 pack validates 23 visible scenarios/36 prompt steps as artifacts,
   but not every scenario runs on the current canonical generation and not every workstream proof is current. Some
   proofs on gen 1351/1352 post-date the C14 pack.
6. **Human acceptance (Gate 2) is not recorded.** The owner's statement that the editor worked is valuable feedback,
   but no structured per-requirement human review exists (see §9).
7. **C10–C13 have no runtime or tests.** C14's fault/convergence/perf harness pieces exist only as foundation tests until
   product behavior exists to exercise.
8. **Post-merge / current-generation C08 UI and C06/C09 integration reruns** should be tracked explicitly if the C07
   rerun is not extended to them. C08's visible proof is gen 1342; C09's perf is gen 1352; C06's latest is gen 1346
   plus C07/C09 integration evidence on later gens.

## 9. Existing human testing evidence

The owner reports personally seeing the video editor working on 2026-12-16 and subsequently pushing changes. That is
real human feedback, but it is not a structured acceptance record and does not prove every subsystem.

What can actually be recovered:

- No dedicated human-test record, console history, user-session transcript, or January-style gate-2 log for the video
  editor exists in the repository/coordination state. The per-run logs for 2026-12-16 were pruned: only five latest run
  directories remained, none an obvious long-lived human editor session. The owner-used generation is therefore not
  reliably identified.
- Durable runtime artifacts that may be from pre-final human use include
  `replays/exports/video-video-video-export-101123615351.mp4` (7,060,636 bytes, modified 2026-12-16 19:03:19Z, 4.000 s,
  1920x1080 60 fps H.264 + 48 kHz stereo AAC) and the preceding `creative-projects/video-video` state. The final
  scenario export `video-video-video-export-101441503683.mp4` is 7,486,969 bytes at 19:08:49Z and is evidenced by
  `docs/evidence/creative-c07/c07_real3d_export_20261216_190534.mp4`. The 19:03 artifact is consistent with a real 3D
  export rather than the earlier placeholder (the placeholder evidence file is only 356 KB), but without its journal
  and session identity we cannot attribute it to a particular human action or generation. Do not present it as a human
  acceptance proof.
- The final visible isolated scenario exercised real GUI controls and logged `video_editor.*`, `replay.world.*`,
  `creative.render.replay_frame` and export validation events. It proves the path is operational; it is not a human
  playtest.
- The user context record (`ctx-209b63d6f493`, 2026-12-16T15:20Z) shows the owner-directed priority: all four initial
  workstreams had delivered runtime evidence, and the next step was to prove actual reconstructed 3D content rather
  than placeholder imagery, then prepare the editor for human usage. This explains why the final day focused on the real
  3D provider, direct schema-v2 import and human-facing controls.

Not established by durable evidence: which generation the owner used, which individual features they exercised, whether
they produced a final export with intended music/camera edits, whether they hit errors/rejected operations, whether any
control confused them, or any responsiveness measurement. The recovery rerun in §10 produces fresh machine evidence; it
still is not human acceptance. **Gate 2 is unmarked / not passed.**

## 10. Current usable video editor capabilities

Verified on gen 1351/1352 through visible isolated scenarios, with the gen 1352 strict recovery rerun caveat below
(65/67: all functional assertions passed, two negative safety assertions failed), and perspective of the canonical Lua script:

- **Entry and project:** Main Menu → Create → Video; create project with custom/ISO-style default name; 1920x1080/60
  defaults; configurable project settings; Lua app launched in the editor runtime project.
- **Media:** native Open Replay / Import Music pickers, drag/drop, Refresh recording browser listing schema-v2
  `.replaylog.jsonl` rows with filename/duration/creation/size/category support; direct immutable schema-v2 import
  without legacy replay conversion (legacy files are not a substitute).
- **Preview and playback:** asynchronous C09/C06 real 3D offscreen preview at 640x360 via `gui.image` reload; play,
  pause, scrub, 60 fps rational timeline seek, displayed camera/source-tick/metrics; no placeholder fallback. Preview
  refresh pauses during export.
- **Timeline:** zoom (+/−/Fit, 1x–8x), horizontal scroll/buttons, playhead; trim in/out, move, split into multiple clips,
  delete/duplicate, multiple video/audio clips; marker with M; Ctrl+S save/reopen. Shared C01/C04 operations back every
  edit and local undo/redo history exists at the operation level.
- **Camera and world:** `camera-main` with C04 position, quaternion rotation and FOV keyframes; pose nudges and
  Use Recorded; Cam Rec/Cam Main switching of the layer camera; recorded camera vs independent camera in preview and
  export; Open World/Objects, stable object selection, Track, position nudge, Hide/Show, Fly WASD/QE, preview drag
  mouse-look. Source recordings are never rewritten.
- **Audio:** WAV import, waveform on timeline, multiple audio clips, drag, trim, split, volume, fades, volume keyframes,
  BPM, beat markers, lyric markers, musical snapping, scrub audition, shared undo/redo; mixed into export.
- **Export:** settings overlay (1080p60/720p30/480p30, MP4/MOV, CRF 12–30, audio include, optional output path), Start,
  Cancel in-flight export, background job, full-decode validation, notification/open-output action. Real 3D provider
  renders reconstructed gameplay; verification checks frame count, duration, audio presence, preview/export alignment,
  and that frames are not synthetic uniform/gradient placeholders.
- **Evidence-backed limits:** C09 effects first slice and portable package roundtrip exist at API/operation level; C07
  exposure of a complete effects rack/package workflow is not established. The editor is a strong gameplay-montage
  milestone, not yet a CapCut/Resolve/After Effects replacement.

### Recovery current-generation verification

- **Run:** isolated `video_editor_slice_v1` on pinned generation 1352, run `20261217_004646` (started
  2026-12-17T00:46:46Z), executable artifact `2026-12-15T15:49:16.422206Z:b72fd6d5...`, DLL
  `build/game/generation-1352/game-g1352.dll` SHA-256 `d9540af5...1262a`, canonical script SHA-256 `2f4f37dc...f7f7`.
- **Verdict:** **FAIL, 65 of 67 assertions passed**, execution complete, 320 steps all completed. All positive
  functional assertions passed: recording, Main Menu/Create/Video navigation, project creation, media listing/direct
  import, real 3D inline preview metrics, play/pause/scrub, trim/move, camera keyframe creation, world controls/camera
  switch, timeline zoom/scroll/split, WAV audio drop, marker M, save/reopen, export settings/cancel, final export
  validation, open output and close.
- **Failed assertions (strict negative checks, not weakened):**
  - `A-V07-ABSENT-PROCESS-CRASH`: one `process.crash`, PID 26524, at 2026-12-17T00:48:53Z, `ACCESS_VIOLATION
    (0xc0000005)` at `mimita.exe+0x14cc04` (read at `0xffffffffffffffff`). Crash report:
    `logs/2026-12-17/20261217_004646/crashes/crash-2026-12-16_19-48-52-26524.txt`. This is the replay/export child
    teardown crash class already noted for C09; the parent's accept-then-terminate mitigation did not prevent the crash
    event from being recorded.
  - `A-V07-ABSENT-VIDEO_EDITOR-PREVIEW-FRAME_FAILED`: 14 events with
    `error="preview-busy: too many outstanding replay preview requests"`, timeline_us 2000000, starting at tick 2854.
    The Lua editor retried and later obtained preview frames, so the functional preview assertions passed; the
    request-storm/backpressure behavior remains a real bug.
- **Final exported artifact:** `replays/exports/video-video-video-export-16331618897.mp4` (7,288,112 bytes, SHA-256
  `032fe44da6e8f515243738f442fa8a1b36133892e91825ca9e0ca65ebd9097a0` from `video_editor.export.completed`). Scenario
  validation reports H.264 1920x1080 60 fps 240 frames, AAC 48 kHz stereo, duration 4000 ms, `full_decode=true`,
  `audio_present=true`, `preview_export_aligned=true`. C09's Windows Media Foundation decode comparison reported
  `decoded_frame_compared=false` / `decoded_mean_diff=255.0` (`MFCreateSourceReaderFromURL failed`), so that in-run
  comparison did not independently inspect decoded pixels.
- **Independent recovery check of that MP4:** system `ffprobe` reports H.264 1920x1080 60/1, 240 frames, AAC 48 kHz
  stereo, duration 4.000 s, 7,288,112 bytes; system `ffmpeg` full decode (`-f null -`) exited 0 with no errors; a
  decoded frame at 2.0 s is 1920x1080 with RGB mean 12.82/9.71/8.20 and stddev 32.77/27.87/24.34, i.e. non-uniform real
  imagery, not a placeholder. This recovery did not run the full C09 independent verifier or a pixel-by-pixel comparison
  against the gen 1351 frame.
- **Result record copied durably:** `docs/evidence/creative-c07/video_editor_slice_v1-recovery-20261217_004646-result.json`;
  journals remain under `logs/2026-12-17/20261217_004646/`.
- **Interpretation:** the product workflow works end to end on the current generation, but the strict scenario is
  **not green**. A clean current-generation proof requires fixing the provider crash and preview request backpressure,
  publishing a new generation and rerunning the unchanged 67 assertions. Do not cite this rerun as 67/67 PASS and do
  not delete either absence assertion to get green.

## 11. Known bugs and usability problems

| Problem | Status / evidence |
|---|---|
| Preview frames take ~3–5 s idle and ~7–9 s under host/build contention; full 67-assertion scenario takes ~3.5–4 min | C07 contract and changelog; perf measurements show provider ~8.7 s of a 4 s/240-frame 1080p60 export, with compositing dominating at 28.6 s |
| C09 4 s 1080p60 export takes ~53 s | `docs/measurements/2026-12-16-c09-real3d-perf.json`; composite 28.6 s, encode 5.7 s, provider 8.7 s, audio mix 0.15 s, validate 1.66 s; worker 1.759x faster than placeholder baseline, not yet interactive/real-time |
| C09 replay provider child still crashes during teardown after producing valid artifacts | **Confirmed on current gen 1352** by recovery run `20261217_004646`: `process.crash` PID 26524, ACCESS_VIOLATION at `mimita.exe+0x14cc04`, during the C07 export workflow. Root cause not fixed; parent accepts validated result/raw artifacts then terminates child ~250 ms later (gen 1348+). Clean-generation rerun cannot pass while this is emitted |
| Preview requests exceed the C09 outstanding-request limit and emit `preview-busy` failures | **Confirmed on gen 1352**: 14 `video_editor.preview.frame_failed` events with `preview-busy: too many outstanding replay preview requests` at timeline 2 s while the editor refreshed preview around scrub/camera/world edits. Lua retries eventually succeed, but users can see stale/failed preview states and the strict scenario fails |
| Transient preview failure when an in-flight 4 s preview becomes out of duration after trim shortens composition | Lua waits for the preview before trimming and retries after cooldown; mitigation, not elimination of the race |
| `src/creative/creative-video.cpp` is a ~312 KB TU and took 192.9 s to compile in gen 1352 | Build contention / RAM pressure; split or reduce include/compile work as build-infrastructure follow-up |
| Shared dev-loop may be serving a stale pinned EXE/artifact and unrelated pending batch; the current published DLL is 1352 | `dev-loop --status` at recovery: running artifact `b72fd6d5...` from 2026-12-15, build `published_stale`, batch pending on unrelated camera/vehicle files. Do not assume the shared window is generation 1352 |
| InputRouter has test-only agent-pointer ownership guard; real host mouse press reclaims ownership | Implemented in `src/input/input-router.cpp` for deterministic visible GUI proof; human feel/responsiveness not measured |
| Undo/redo is operation-level but not prominently verified as a human editor workflow | C01/C04/C08 shared undo exists; full human-facing undo UX/history visibility is not proven by the C07 scenario |
| Missing-media relink, failure explanation, crash recovery, and autosave UX are not demonstrated in the human flow | Specs require them; C07/C13 evidence does not establish them |
| Save/reopen UI is functional but no human session confirms it is understandable under real use | Scenario logs show save/reopen events; Gate 2 unmarked |
| C07 export/editor uses MP4/MOV via external FFmpeg only; no MP3/advanced formats | C08/C09 specs and C15 decisions; avoid promising codec breadth |

### Recovery environment issue (build infrastructure, not C07 behavior)

- The shared dev-loop showed `BUILD JOBS: 1 cpu=96% ram_mb=2546.9` and a batch pending. This is not a creative regression
  but it explains why preview latency and build time vary and why isolated runs must pin a generation.

## 12. Missing video editor capabilities (status of previously reported gaps)

| Capability | Status at recovery |
|---|---|
| Interactive 3D transform gizmos | **Missing** as interactive drag gizmos; C07 has nudge buttons/fly/mouse-look and object list/selection. C06/C04 still need shared gizmo UI reuse |
| Full property inspector | **Partial/missing**: camera pose/FOV buttons and object controls exist; a general shared inspector for all properties/effects is not built |
| Complete recorded weapons/projectiles/entities/HUD/effects rendering | **Partial**: C05 records supported channels; C06 `PresentationFrame` parses/exposes them; C09 provider renders actors/effects/inserted/cameras/remap but full entities/HUD/weapons/projectiles rendering is explicitly not claimed |
| Full skeletal rig recording/reconstruction | **Missing/unsupported** (`skeletal_full_rig`; only recorded 6-part rig plus limited animation/body parts) |
| Ragdoll joint physics | **Missing/unsupported** (`ragdoll_joint_physics`) |
| Captions and voice-chat recording | **Missing/unsupported** (`captions`, `voice_chat`) |
| Advanced shader effects | **Partial**: PostFX parameters, Lua/declarative effect first slice exist; shader-defined compositor effects and full effect roster are follow-ups |
| True temporal motion blur | **Missing** (single-frame path; explicit follow-up) |
| Imported conventional video decoding | **Missing** (schema-v2 replay, WAV, image/text/etc. first-slice; arbitrary video-file decode is an explicit gap) |
| Broader media-format support | **Partial/limited**: WAV-first audio; MP4/MOV export; MP3, MKV/AVI, broader video decode, GIF/animation import not established |
| Advanced DAW functionality | **Missing** beyond first slice: pattern arrangement, piano roll, effects rack, live speed/pitch/resample, microphone/voice recording, advanced meters |
| MP3 encoding | **Missing/deferred** pending licensing-approved encoder |
| Portable editable-video packaging | **Partial**: C09 package create/import/verify roundtrip exists and was verified in scenarios; no full C07 human package workflow, and package-in-MP4 / embedding is a follow-up |
| Export performance | **Not solved**: 53 s for 4 s 1080p60; target budgets not yet defined/attained |
| Human-tested interface responsiveness | **Missing**: no structured human responsiveness session |
| Complete collaborative editing | **Missing** (C11 no source) |
| Automatic asset synchronization | **Missing** (C10 source lost; no registry/transfer queue) |
| Collaborative permissions and requests | **Missing** (C12 no source; only local single-principal project permissions in project metadata) |
| Host migration | **Missing** (C13 no source) |
| External dependency redistribution compliance | **Partial**: decisions/notices/checker exist; owner gates and redistribution approval for GPL FFmpeg binary / LGPL choices are unresolved |

Additional gaps against the complete reference workflow (not new invented requirements; drawn from the existing specs):
multi-track tracks beyond the first video/audio slice, transitions and adjustment-layer UI, text/title workflow,
multi-camera/multi-project organization, effect presets/rack, waveform/audio automation UI depth, media relink and project
repair, autosave/crash recovery, background job management/history, portable package export from the editor, and
inspectable networking/transfer UX.

## 13. Collaboration and networking status

- **C10:** unimplemented source. Existing project metadata has only local principal/permission scaffolding
  (`"principals": {"local": ["*"]}`); no content-addressed asset registry, manifest/hash transfer, resumable peer
  transfer, automatic download policy, transfer queue/dashboard, offline/private/public server-mode unification, or
  bandwidth/GC/provenance. The prior C10 WIP under
  `C:\Users\guita\AppData\Local\Temp\opencode\c10wip\` is absent; no tracked source references its service. Only the
  architecture-spec first-slice contract remains.
- **C11:** no canon/mirror/view/fork implementation, no authoritative multi-client ordering/conflict resolution, no
  presence/following, no convergence harness on product behavior. C01's operation/revision/journal model is a
  single-authority/local foundation, not completed collaboration.
- **C12:** no granular remote/AI permissions, unified approval request inbox, host/admin delegation, or collaborative
  author-scoped undo; local undo stacks exist only.
- **C13:** no host migration, authority epoch/fencing, stale-host rejection, reconnect/offline fork, or tested partition
  guarantees.
- Existing MiMITA networking (servers/sessions/ICE/auth/vehicle multiplayer) exists and is unrelated/reusable
  infrastructure, but it has not been wired to the creative project/operation/asset model.
- No multiplayer creative run exists; `V-MULTI-05` and all collaboration scenarios are unverified.

## 14. Build infrastructure status

Recovered from `docs/investigations/2026-12-16-agent-command-queue-investigation.md`, the build changelogs, the
coordination DB and current dev-loop state:

| Issue | Status at recovery |
|---|---|
| Intermittent command-queue delivery stalls | **Fixed and runtime-confirmed**: persistent-handle reader fix was compiled into gen 1314 and confirmed again on gen 1316; isolated reader tests passed sequential/delayed/concurrent/restart cases (1/10/100/1000 commands) and mutation, with no recurrence in the later runs examined. Do not redo this investigation |
| Concurrent source edits invalidating active builds / shared-build contention | **Mitigated, not eliminated**: agents still share one checkout; batch/train coordination and snapshots are used. Gen 1352 was a clean pinned integration; peer changes still landed after it. Large single-TU compile and RAM pressure remain |
| Stale generated packet ledgers | **Known/recurring** during C03/C09 work; regenerated when packet registry changed. Still a preflight failure class to watch |
| Build queue delays / waits over budget | **Open/recurring**: many unowned `Wait over budget: game-dll-build at game_build` issues on 2026-12-16; tracked under `issue-49896f4102c8` and related. Gen 1352 total 357.6 s for one changed creative TU |
| Excessive header dependency fanout | **Open**: gen 1352 postmortem top fanout includes `src/pch.h` 760, `structured-log.h` 384, `physics-types.h` 314, `map-mesh-types.h` 300, etc.; broad architecture cost remains |
| Long native compilation times | **Open**: `creative-video.cpp` 192.9 s is the largest observed creative TU; broad `src/creative` split warranted |
| Lost pending build notes | **Risk remains**; process now requires queue-before-save notes and postmortem checks. A failed preflight can still consume pending notes (`issue-aa030847fd26`) |
| Stale client PIDs causing false candidate failures / verifying stale dead PID | **Open**: `issue-aa030847fd26` (`new`) documents false-negative post-build verification and consumed pending notes |
| New generations interrupting runtime tests | **Mitigated by isolated test runs pinned to a build/generation**; use `--start-test-run --test-game-generation <gen>` for evidence. Shared loop still follows latest |
| Disk pressure | **Occurred and recovered** by compressing old quarantined object-cache/log backups without deleting evidence; `issue-916633ab3313` assigned. Monitor before large builds; gen 1352 postmortem showed RAM dropping to ~0.9–1.5 GB |
| Command-queue delivery failures due to Windows file-open timing | **Fixed** as above; persistent handler remains the correct path |
| Build worker git checks opening visible terminal windows | `issue-87fbb3b881fc` (`new`), open tooling quality issue |
| End-to-end build speed investigation | `issue-136d4553ff92` is `in_review` with stage-attribution work; a separate dedicated build-performance investigation was not found beyond it and the friction issues. Do not invent a duplicate |

The C07/C09 milestone also exposed build-process friction worth preserving: a stale `creative-video.cpp` snapshot in one
attempt required a fresh build; a source-snapshot race once missed external headers; C09 request 894 was superseded by
request 895/896 rather than rebuilt blindly. Current dev-loop `--status` at recovery reports `published_stale`, idle
build, one running shared server and unrelated pending batch.

## 15. Licensing decisions and blockers

Authority: `docs/specs/creator-tools/creative-platform-licensing.md`,
`docs/investigations/2026-12-15-creative-platform-license-decisions.json`, `docs/third-party-licenses.md`, and checker
`devscripts/check-third-party-licenses.py` (+13 tests).

- Project is MIT. Existing permissive dependencies (Luau MIT, flecs MIT, manifold Apache-2.0, libjuice MPL-2.0,
  Recast zlib, miniaudio/stb/nlohmann/tinygltf/cgltf/tiny_obj_loader/qoi/GLFW/zlib/etc.) are recorded with reuse decisions
  and notices.
- **No new media/collaboration library was integrated** in this wave. Default is do not add a dependency without an
  explicit decision and notice update.
- **FFmpeg:** `tools/ffmpeg.exe` is a GPL-enabled local binary used only as an external subprocess. GPL linking/copying
  into MiMITA is forbidden. Redistribution of that binary requires owner gate
  `C15-GATE-FFMPEG-BINARY-REDISTRIBUTION`; LGPL dynamic-library alternatives require owner approval, notices, relink and
  shared-modification compliance, with no GPL/x264 in a linked LGPL build.
- **MLT (LGPL):** deferred; owner gate required before dynamic linking.
- **OpenTimelineIO (Apache-2.0):** deferred optional interchange; not approved/integrated.
- GPL/AGPL-heavy tools (Blender, Kdenlive, OpenShot, Olive, aubio, Git, etc.) are rejected as copy/link dependencies and
  retained only as architectural references.
- **Blockers:** owner decisions on FFmpeg redistribution and any LGPL library; accurate codec/notice review; any future
  MP3 encoder choice; shipped package must carry notices and not silently redistribute the GPL binary. `issue-9e9f2c635018`
  remains assigned and not fully closed.

## 16. Lost or unrecoverable work

| Item | Recovery outcome |
|---|---|
| OpenCode chat/conversation history for all four agents | **Lost** with the deleted session database. Durable substitutes: changelogs, specs decision logs, issue discussions, evidence files, git history, `.dev/agent-coord/brain.db/events.jsonl`. Do not spend time trying to reconstruct chat transcripts |
| C10 first-slice asset-service implementation staged in `Temp/opencode/c10wip/` | **Lost.** Directory is absent; no source files or build artifacts were merged. Only spec/contract/design note survives. Reimplement from the spec; do not assume recoverable file fragments |
| Temporary C07 duplicate script `scripts/apps/video-editor-c07.luau` | Not lost: merged byte-for-byte into canonical `scripts/apps/video-editor.luau` and duplicate deleted intentionally. Passing hash matches canonical |
| Uncommitted creative modifications | None lost: working tree before recovery had no creative source diffs; final commit contains the 98-file creative and Vehicle Match integration. Runtime outputs/project samples are tracked and committed |
| Pending creative build notes/requests | No pending creative request found; completed request 899 and rejected 894 are recorded. Unrelated pending Vehicle Match batch exists and is not lost work |
| Historical proof records / logs | Evidence directories, measurements, result JSON, changelogs and proof records survive. Per-run raw logs for many 2026-12-16 runs were pruned by normal retention; durable summaries are the surviving record. Do not claim to re-inspect pruned logs |
| Human usage logs | No dedicated human-session record found; only user statements and residual artifacts remain. This gap cannot be reconstructed after the fact — start a new explicit Gate 2 capture |
| C06/C08/C09 generated test fixtures under `replays/` / project demo files | Some are tracked/committed; others were runtime outputs regenerated by scenarios. Not a source of product logic |

## 17. Updated dependency graph

```
Completed / runtime-proven foundations (issue-scoped):
  C01 kernel ──┬── C04 properties/keyframes/time/timelines ──┬── C06 replay-world/cameras/presentation
  C02 registry │                                              ├── C08 audio/DAW first slice
  C03 Lua app  └── C05 schema-v2 recording ───────────────────┴── C09 real-3D compositor/export
                                                                       │
                                                                       ▼
                                                               C07 video editor (integrated slice, partial full scope)

Next-wave dependencies (do not short-circuit):
  C07 human UX polish ── depends on C04 shared inspector/gizmo + C06/C09 fidelity/perf
  C09 full fidelity/perf ── depends on C06 PresentationFrame channels + provider teardown fix + C09 compositor split
  C06 inspector/gizmo breadth ── depends on C04 shared controls; consumed by C07
  C10 asset service (offline/private/public asset registry/transfer) ── independent of C07 UI; prerequisite for C11 asset sync
  C11 collaboration ── depends on C01 operation/authority kernel + C10 asset/network layer + C12 permission model
  C12 governance ── can begin in parallel with C10 on C01 principal/request hooks, but approval UX depends on C11/C10 shapes
  C13 durability/host migration ── depends on C01 persistence + C10 authority/transport + C11 canon; needs C14 fault harness
  C14 verification foundation ── cross-cutting; extend existing scenarios/harnesses, no second event/test framework
  C15 licensing gates ── block any new codec/library integration (MP3, imported video decode, FFmpeg redistribution)
```

Dependency corrections from the historical ledger:

- C07's original "minimal slice" wait on C06/C08/C09 is satisfied for the first slice, but **full C07 acceptance still
  depends on C06/C08/C09 broader scope and C14 verification**, not on a new independent video stack.
- C09's "done" does not satisfy C07 full effects/import scope; C11 cannot start from C07 alone.
- C10 is not blocked by C06/C09 technical work; it is blocked only by ownership/time and needs an owner. Its missing files
  are not a dependency artifact.
- Capability status counts in the old ledger are stale; use workstream graph and current proofs, not the old totals, for
  planning.

## 18. Highest-leverage next implementation tasks (ranked)

Ranking by user value, dependency ordering and implementation leverage — not by what is easiest to parallelize:

1. **P0 — Stabilize the current-generation editor pipeline (C09 `issue-54de55cb8e5e` + C07 `issue-56cb9a62608a`).**
   Fix the provider/export child access violation and the `preview-busy` request storm observed on gen 1352, then
   rerun the unchanged `video_editor_slice_v1` (67/67) on a new generation. This is the blocker to a clean Gate 1
   current-generation proof and prevents hidden crashes/preview flakes in human use. Do not weaken either absence
   assertion or accept "eventually works after retry" as complete.
2. **P0/P1 — Convert the working editor into a human-accepted editor (C07, `issue-56cb9a62608a`).** Run a structured
   human Gate 2 session on the stabilized current generation with a checklist, capture friction verbatim in the issue,
   and fix the highest-frequency UX blockers (preview progress/responsiveness feedback, control discoverability,
   undo/redo visibility, save/reopen confidence, error/missing-media handling). This is the only way to know whether
   the existing feature set is actually usable and what to build next.
3. **P1 — Make real-3D preview/export fast (C09 `issue-54de55cb8e5e`, with C06 `issue-55a96d192b8b`).**
   Profile/split the 28.6 s compositing bottleneck; cache/reuse reconstructed/provider frames; coalesce preview
   requests and define preview-latency/export-throughput budgets. The 4 s/1080p60 ~53 s export and 3–9 s preview are
   the main friction multipliers for every later editor feature.
4. **P1 — Complete shared visual editing affordances (C04 `issue-bb26b5394484`, C06 `issue-55a96d192b8b`, C07
   `issue-56cb9a62608a`).** Reuse existing map/GUI/keyframe/gizmo primitives for real interactive 3D transform gizmos, a
   generalized property inspector, and timeline track controls. This unlocks user editing breadth without inventing
   new editor-specific stacks.
5. **P1 — Complete rendering fidelity and effect/media breadth only after the trust/perf step (C06
   `issue-55a96d192b8b`, C09 `issue-54de55cb8e5e`, C15 `issue-9e9f2c635018`).** Consume full `PresentationFrame`
   entities/HUD/weapons/projectiles in the provider; then bounded effect/import additions with owner-approved licensing
   (no unapproved codec/library). Do not spend the next wave on a large effect roster while the current preview/export
   and human workflow are still slow/unaccepted.
6. **P1 (independent lane) — Reimplement the lost C10 first slice from the existing contract (`issue-e60d14559ef0`).**
   Content-addressed manifest/hash registry, local asset import/verify/missing-detect, transfer queue/inspectable
   dashboard contract, offline/local-first authority policy; no collaboration protocol yet. This is the prerequisite for
   any real asset sync and can proceed without blocking C07 polish, but needs a clear owner and review boundary.
7. **P2 — C08 full DAW / C11 / C12 / C13.** Defer until the single-user video editor is accepted and C10 has established
   asset foundations. C11 collaboration is not the next user-visible win; it multiplies complexity and testing cost.
   C11/C12/C13 should follow after C10 and a clean C01 authority model.
8. **Continuous — C14 and C15 hygiene.** Update the capability ledger to current proofs, attach gen-1352/C07 evidence,
   keep Gate-1 scenarios pinned to current generation, and close licensing owner gates before any new dependency. This is
   bookkeeping/quality work, not the primary feature wave, but prevents a repeat of the current stale-state confusion.

## 19. Exact issue IDs for next-wave work

Use existing issues; do not create duplicate workstream issues unless a concrete untracked defect is found and filed
with full evidence. The ownership map is:

| Work | Existing issue ID | Owner suggestion |
|---|---|---|
| Fix gen-1352 provider crash + `preview-busy` request storm, then rerun unchanged C07 67 assertions | `issue-54de55cb8e5e` (provider/preview) + `issue-56cb9a62608a` (editor request policy) | Agent 3 lead, Agent 1 co-owner |
| Human-driven C07 editor UX / Gate 2 feedback loop | `issue-56cb9a62608a` | Agent 1 (editor integration) |
| C09 real-3D preview/export performance + provider teardown root cause | `issue-54de55cb8e5e` | Agent 3 |
| C09 full presentation-channel rendering (entities/HUD/weapons/projectiles) | `issue-54de55cb8e5e` with C06 contract in `issue-55a96d192b8b` | Agent 3 + Agent 4 |
| C04 shared inspector/keyframes/timeline/tooling reuse | `issue-bb26b5394484` | Agent 2 |
| C06 gizmo/override/camera/presentation API breadth | `issue-55a96d192b8b` | Agent 4 |
| C08 DAW / audio effects / MP3 / listening | `issue-5bff685c4248` | Agent 2 (later lane) |
| C10 asset service reimplementation | `issue-e60d14559ef0` | unowned until deliberately claimed; Agent 4 after C06 handoff or a fifth owner |
| C11 collaboration | `issue-85aa7124fd13` | blocked; later |
| C12 governance | `issue-caa9d07795b2` | later |
| C13 durability/host migration | `issue-af4e159c96e5` | later |
| C14 verification / current proof reconciliation | `issue-f672e2f8db63` | cross-cutting / Agent 1 with independent reviewer |
| C15 licensing owner gates | `issue-9e9f2c635018` | owner decision required |
| C05 unsupported capture categories and any new recording gaps | `issue-09ac398deea2` | only when demanded; not a next-wave priority |
| Build infrastructure: stale-PID false failures / consumed notes | `issue-aa030847fd26` | existing build owner |
| Build performance/stage attribution | `issue-136d4553ff92` (`in_review`) | existing build owner |
| Disk pressure | `issue-916633ab3313` | existing build owner |

**Important:** do not attach the next wave to issue closure. Attach each action to new evidence under the existing issue
and re-run the relevant proof on a new published generation. Keep the old gen-1334 placeholder proof historical, and link
the gen-1352 real-3D proof alongside it.

## 20. Recommended assignments for four agents

The next wave should not be four unrelated feature silos. Use the same agents for the work that is already close to
their context, with explicit file/ownership boundaries and one integration owner.

- **Agent 1 — integration coordinator and C07 editor UX owner.** Own `scripts/apps/video-editor.luau`, C07 native
  bindings, C07 scenario/evidence and Gate-2 capture. First pair with Agent 3 to eliminate the gen-1352
  `preview-busy` request storm and re-establish a clean 67/67 canonical run; then drive the first human feedback cycle
  on the current generation. Own `issue-56cb9a62608a`; keep C14 proof bookkeeping/ledger reconciliation in sync. Do
  not edit C09/C06 internals without a paired handoff; send one bounded cross-agent request instead.
- **Agent 2 — shared C04/C08 foundations owner.** Own C04 shared inspector/keyframe/timeline model and C08 audio
  controls/backend. Deliver reusable inspector/gizmo inputs that C06/C07 consume, then C08 DAW work only after C07’s
  human pass identifies real audio friction. Own `issue-bb26b5394484` and `issue-5bff685c4248`.
- **Agent 3 — C09 compositor/provider stability and performance owner.** Own `src/creative/creative-video.*`,
  `src/replay/replay-frame-provider.*`, C09 scenarios/verifiers, and performance measurements. **First fix the
  gen-1352 access-violation child crash and preview-request backpressure with Agent 1**, then split/optimize
  compositing + preview path, and only then accept full C06 presentation channels in the provider with
  numerical/visual diffs. Own `issue-54de55cb8e5e`.
- **Agent 4 — C06 presentation/camera/override API owner and independent verifier.** Own `src/replay/replay-world.*`,
  `video-project-store.cpp`, C06 contract/evidence, and adversarial checks of C07/C09 integration. Deliver the
  presentation/override/gizmo-facing state contracts Agent 3 and Agent 2 need; do not silently edit Agent 3’s renderer
  or Agent 1’s Lua editor. Own `issue-55a96d192b8b`; verify that C09 frames really reflect C06 state changes
  (hide/move/camera/remap) independently of Agent 3’s assertions.

If a C10 lane is desired immediately, it should be an explicit fifth/unowned claim on `issue-e60d14559ef0`, not quietly
added on top of one of these four. Do not assign C11/C12/C13 merely to occupy agents; they are dependency-blocked and
not the highest user-value next step.

## 21. Exact prompts for restarting the four agents

Each prompt is self-contained and points to durable files. Replace `<AGENT>` with the actual coordination identity and
follow `AGENTS.md`/coordination workflow. Agents must not redo the proofs listed in this report.

### Agent 1 — C07 integration and human acceptance loop

```text
You are Agent 1, creative platform integration coordinator and C07 video-editor owner in C:\mimita-v9 on branch
codex/creative-studio. Read AGENTS.md, docs/investigations/2026-12-16-creative-platform-session-recovery.md,
docs/specs/creator-tools/video-editor.md, docs/evidence/creative-c07/c07-interface-contract.md, and changelogs
20261216_1930-c07-* and 20261216_1927-c09-*. Current canonical HEAD is 8ccb85b00; creative native source is in
published generation 1352 (DLL sha256 d9540af5...1262a), and scripts/apps/video-editor.luau has sha256 2f4f37dc...f7f7.
Recovery ran the canonical scenario on gen 1352 as run 20261217_004646 and got FAIL 65/67: all functional assertions
passed, but a replay/export child process crash (ACCESS_VIOLATION PID 26524) and 14 preview-busy failures remain. Do
not restart C01-C09 foundations or redo the gen 1351/1352 historical proofs. Your job is issue-56cb9a62608a: first
coordinate with Agent 3 to eliminate preview request backpressure and the provider crash, obtain a clean 67/67 run,
then run a structured human Gate 2/feedback session on the current generation, capture verbatim friction and missing
controls, and implement the highest-leverage C07 UX fixes with evidence. Work only in your C07 files (Lua editor, C07 native bindings, C07
scenario/evidence/docs) and coordinate via agent-coord with Agent 2 (C04/C08), Agent 3 (C09), Agent 4 (C06). Never
revert peer changes, never claim Gate 2 acceptance from an automated scenario, and keep missing features listed in the
recovery report out of the "done" claim. Request builds through the root dev-loop approval protocol; verify on the new
published generation with a visible/isolated scenario and record the exact run, generation, script hash and proof ID.
At the end write a durable handoff/changelog containing objective, files, interfaces, generation, proof, blockers and
exact next action.
```

### Agent 2 — C04 shared editing controls and C08 audio follow-up

```text
You are Agent 2, shared C04/C08 owner in C:\mimita-v9 on branch codex/creative-studio. Read AGENTS.md,
docs/investigations/2026-12-16-creative-platform-session-recovery.md, docs/specs/creator-tools/video-editor.md,
docs/specs/creator-tools/creative-platform-architecture.md, docs/evidence/creative-c08/c08-contract.md and the C04
changelog 20261216_0448-*. Current canonical HEAD is 8ccb85b00; generation 1352 contains the canonical creative
native sources. Do not redo the C01/C04/C08 first-slice proofs. Own issue-bb26b5394484 and issue-5bff685c4248.
First deliver shared, reusable inspector/gizmo/keyframe/time/timeline affordances that C06/C07 can consume without a
new editor stack; then take only C08 follow-ups justified by the C07 human feedback wave (advanced DAW, effects,
MP3 only after C15 approval, listening acceptance). Keep one owner per concept, preserve C03 Lua/C02 registry exposure,
and do not silently edit C07 or C09 files. Use the root dev-loop build protocol and prove changes on a new generation
with existing scenarios/assertions (no weakened assertions). Record exact issue evidence, generation, run, proof ID,
remaining blockers and a handoff for the next agent.
```

### Agent 3 — C09 preview/export performance and real-3D fidelity

```text
You are Agent 3, C09 compositor/provider/export owner in C:\mimita-v9 on branch codex/creative-studio. Read AGENTS.md,
docs/investigations/2026-12-16-creative-platform-session-recovery.md,
docs/specs/creator-tools/creative-video-compositor-export.md, docs/measurements/2026-12-16-c09-real3d-export.json,
docs/measurements/2026-12-16-c09-real3d-perf.json and changelogs 20261216_1927-c09-* and 20261216_1930-c07-*.
Current canonical HEAD is 8ccb85b00; generation 1352 has canonical creative source (DLL sha256 d9540af5...1262a).
Do not redo the already-proven main/perf scenarios or reintroduce placeholder rendering. Own issue-54de55cb8e5e.
Recovery run 20261217_004646 on gen 1352 failed 65/67: provider/export child ACCESS_VIOLATION at mimita.exe+0x14cc04 and
14 `preview-busy: too many outstanding replay preview requests` events, while the exported 4 s 1080p60 MP4 itself
validated and decoded. Priorities: (1) with Agent 1, eliminate the child crash and coalesce/bound preview requests so
the unchanged C07 scenario passes 67/67 on a new generation; (2) root-cause the provider child teardown defect and
replace the parent kill mitigation with a clean contract if possible; (3) split/profile and reduce the 28.6 s
compositing bottleneck and preview latency while preserving exact camera/remap/override semantics and numerical image
diffs; (4) consume full C06 PresentationFrame entities/HUD/weapons/projectiles only with an explicit C06 contract and
per-channel visual/diff assertions; define falsifiable preview/export budgets. Coordinate with Agent 4 for C06 contracts, Agent 1 for C07 UI, Agent 2 for shared
properties. No unapproved new codecs/libraries (C15). Use the root dev-loop approval/build/test path; record run,
generation, DLL hash, verifier output, mutation tests, regression review and handoff. Never weaken validation or call
Gate 2 done from automated tests.
```

### Agent 4 — C06 presentation/camera/override breadth and independent verification

```text
You are Agent 4, C06 replay-world/presentation owner and independent integration verifier in C:\mimita-v9 on branch
codex/creative-studio. Read AGENTS.md, docs/investigations/2026-12-16-creative-platform-session-recovery.md,
docs/specs/replay/replay.md, docs/specs/creator-tools/video-editor.md, docs/changelogs/2026-12-16/20261216_1854-*.md,
and docs/evidence/creative-c07/c07-interface-contract.md. Current canonical HEAD is 8ccb85b00; generation 1352 has
canonical creative native sources. Do not redo the C06 generalized PresentationFrame/direct-import proofs on gen 1346
or the C05 capture work. Own issue-55a96d192b8b. Deliver the stable C06 contracts and implementation needed for shared
C04/C07 transform-gizmo/override/camera breadth and for full C09 consumption of entities/HUD/weapons/projectiles, with
source recording immutability and explicit unsupported-category reporting preserved. Independently verify Agent 3's
real-3D frames against hide/move/camera/remap state changes and Agent 1's C07 edits; do not silently edit their files.
Coordinate via agent-coord and root dev-loop builds; prove on a new generation with existing scenarios plus focused
assertions, record exact evidence/run/proof IDs, regressions, remaining gaps and a handoff. C10 remains blocked for you
unless explicitly claimed after C06 handoff; do not restart C10 WIP files that no longer exist.
```

## 22. Current Gate 1 and Gate 2 status

| Gate | Status | Basis |
|---|---|---|
| **Gate 1 — automated and visible runtime verification** | **PARTIAL / NOT PROGRAM-COMPLETE; current canonical C07 run is FAIL 65/67.** Issue-scoped proofs exist for C01–C09 first slices, including C09 main 67/67 and perf 11/11 on gen 1352 and historical C07 67/67 on gen 1351. The recovery rerun of the canonical C07 scenario on current gen 1352 completed and exported valid real-3D video, but failed the strict absence assertions for one child access violation and 14 preview-busy events. The full capability ledger is stale relative to later proofs; C10–C13 have no runtime; C09 issue proof links are old; and the C14 Gate-1 pack does not by itself constitute current, complete Gate 1. | Specs/changelogs/evidence, measurements, run journals, capability ledger, recovery run `20261217_004646` |
| **Gate 2 — human acceptance through actual creative usage** | **NOT PASSED / UNMARKED.** The owner used/saw the editor on 2026-12-16 and provided positive feedback, but there is no structured per-requirement human test record, generation attribution, or accepted checklist. Residual export artifact is not proof of human authorship or acceptance. Start a fresh explicit Gate-2 session on the current generation; record verbatim feedback and observed failures; do not mark broad requirements accepted from one statement. | Owner statement, missing human logs, residual artifacts, C07 contract's own non-claim |

**Do not say "Gate 1 passed" or "Gate 2 passed."** The correct statement is: the real-3D editor milestone is
implemented and pushed, historical gen 1351 passed 67/67, but the current gen 1352 strict rerun failed 65/67 on
provider crash and preview-busy assertions; program-wide Gate 1 is incomplete/stale and Gate 2 is not recorded. Next
action is to fix those two current-generation failures with Agent 3/Agent 1, rerun the unchanged 67 assertions on a new
generation, then run the structured human Gate 2 session and the ranked performance/fidelity tasks in §18–§21.

---

### Recovery addendum — executed current-generation verification

**Command:** `python devscripts/dev-loop.py --scenario-file devscripts/scenarios/video_editor_slice_v1.json --json`
**Run:** `20261217_004646` (isolated, visible, RPG Grasslands mode 82, generation 1352)
**Verdict:** FAIL 65/67; 320 steps completed; failed assertions only
`A-V07-ABSENT-PROCESS-CRASH` (1 event) and `A-V07-ABSENT-VIDEO_EDITOR-PREVIEW-FRAME_FAILED` (14 events).
**Export:** valid H.264 1920x1080@60, 240 frames, 4.000 s, AAC 48 kHz stereo; independently decoded OK; non-uniform real
frame metrics. Durable result:
`docs/evidence/creative-c07/video_editor_slice_v1-recovery-20261217_004646-result.json`. Journals:
`logs/2026-12-17/20261217_004646/`. Crash report:
`logs/2026-12-17/20261217_004646/crashes/crash-2026-12-16_19-48-52-26524.txt`.
**Consequence:** current generation is functionally working but not clean under its unchanged proof contract. Fix both
events, publish, rerun. Do not count this as Gate 1 pass or edit the assertions away.

---

### Stability recovery follow-up — 2026-12-17 (supersedes the gen-1352 FAIL above as current state)

Under `issue-54de55cb8e5e` and `issue-56cb9a62608a` (owner
`creative-stability-coordinator`), both gen-1352 failures were root-caused and
fixed.

**Access violation root cause.** `addr2line` against the provider executable
DWARF maps `0x14cc04`/`0xc88a`/`0xe3e2`/`0x4d53` (PID 26524) to
`logQuotaMutex` / `StructuredLogger::writeJsonLine` called from the
`log-capture` thread's `ThreadNameGuard::~ThreadNameGuard`; the second
unfinalized report PID 1016 maps to the same class in `eventsFileMutex`. The
provider/export child returned from `main` without stopping `LogManager`; CRT
static destruction destroyed the function-static logging handle maps before
`LogManager` joined the capture thread, so the capture thread inserted/found in
destroyed `unordered_map` sentinels (`0xffffffffffffffff`). Fixed by explicit
`ProcessLogTeardown` in `main` (stop/join capture thread then close
`StructuredLogger`), idempotent `LogManager::shutdown`, and process-lifetime
logging mutex/map storage in `structured-log.cpp`.

**Preview-busy root cause.** The old async map pruned completed requests only at
32 but rejected new ones at 12, making saturation permanent after 12 preview
completions; it also polled an old in-flight request after timeline changed, and
preview shared the serial export host-job queue. Replaced with the dedicated
bounded latest-request-wins `PreviewScheduler` (one running + one latest
pending, 60 ms coalescing, provider cancellation, superseded/stale results
never publish, timeline+edit-epoch identity in host, Lua playback gating, bounded
preview snapshots, metrics/status); export remains the sole all-frames
`runDetached` job. Contract: `R-C09-PREVIEW-STABILITY-01`.

**Fix build.** Generation **1355**, request `build-request-567f95c24b2c`,
attempt `game-dll-20261217T012223281788Z-681ec1`, DLL
`build/game/generation-1355/game-g1355.dll`, sha256
`bd2bdeda17fde899e88b31854f372aee962b76f83617666b9ccc2de41e1e48ec`;
build snapshot matches current `creative-video.*`, `luau-script-host.cpp`,
`main.cpp`, and logging sources.

**Current-generation re-verification.**

- Unchanged `video_editor_slice_v1`, run `20261217_012433`, generation 1355:
  **PASS 67/67**, zero `process.crash`, zero `video_editor.preview.frame_failed`,
  zero `creative.preview.queue_failed`. Result:
  `docs/evidence/creative-c07/video_editor_slice_v1-gen1355-result.json`.
  Metrics: 17 requested/completed, 0 failed, 0 discarded, max queue depth 1,
  max outstanding 1, max latency 2984 ms, queue wait ~75 ms, render ~2910 ms,
  main-thread request max 0.046 ms, poll max 0.583 ms, working set 674 MB /
  peak 679 MB.
- Stability stress scenario `video_editor_preview_stability_v1` (rapid
  scrubbing, playback, rapid camera edits, five preview requests during active
  real-3D export) — see addendum below / evidence
  `docs/evidence/creative-c09/c09-preview-stability-20261217.md`.
- Static + mutation regression test:
  `devscripts/quality/test_creative_stability.py` — 15 mutations detected.

**Updated Gate status.** Gate 1 for the C07/C09 stability scope is current-gen
1355 clean (67/67 unchanged scenario plus stability stress scenario); broader
creative-platform Gate 1 and Gate 2 remain partial/unmarked as in §22.
Machine-readable recovery state is extended in the existing capability ledger's
`session_recovery.stability_followup` block (historical gen-1352 FAIL retained).

---

### Stability stress addendum

`video_editor_preview_stability_v1` stress run **`20261217_101501`** on generation 1355:
**PASS 81/81** (rapid scrub, playback, rapid camera edits, five preview
requests during active 4 s/1080p60 real-3D export). Zero process crashes, zero
preview failures, zero queue failures. Preview scheduler metrics: 28 requested,
24 completed, 4 discarded superseded, 0 failed; max queue depth 1, max
outstanding 2, max latency 2777.8 ms (queue wait max 208.9 ms, render max
2568.8 ms), main-thread request max 0.242 ms / poll max 0.171 ms, working set
259 MB / peak 301 MB, preview cache max 8. The concurrent export validated
240 frames, full decode, audio present and preview/export aligned (MP4 sha256
`b4f104c6…529b1a`).

A first stress attempt (`20261217_095619`) failed 79/81 because Lua clamped
preview time to the audio/timeline span instead of the video composition
duration; `previewCompositionMaxUs()` (max non-audio clip end minus one frame)
fixed it and `test_creative_stability.py` now detects the regression. Final
canonical Lua script hash: `b1ca9712346981d1e021a1b8f97526aac8b9c879c0c122a36bf86a2ffdf4644d`.
Evidence: `docs/evidence/creative-c09/c09-preview-stability-20261217.md`,
`docs/evidence/creative-c07/video_editor_preview_stability_v1-gen1355-result.json`.
The final unchanged `video_editor_slice_v1` rerun with this exact script hash is
run **`20261217_101821`** on generation 1355: **PASS 67/67**, zero crash, zero
preview failures, 17 previews completed, max queue depth 1, max outstanding 1,
max latency 2682 ms, main-thread request max 0.043 ms / poll max 0.257 ms,
working set 254 MB / peak 264 MB. Result:
`docs/evidence/creative-c07/video_editor_slice_v1-gen1355-final-result.json`.

**Human Gate 2 launch (in progress).** Visible isolated run **`20261217_102410`**
(gen 1355, script hash `b1ca9712…644d`) was launched after the clean proofs and
navigated Main Menu → Create → Video into a fresh `video-video` editor project;
it is left online for the owner's structured human testing. This launch is not
acceptance; record verbatim feedback and failures before claiming Gate 2.

## Addendum — 2026-12-17 human playtesting regression

The owner's real video-editor session exposed reliability, readability, discovery and settings-isolation failures that the prior green scenarios did not detect. Human run `20261217_202652_01` contains a generation 1366 client crash dump (PID 21704), 5.7s and 3.6s hot-reload stalls inside synchronous `std::filesystem::copy_file` rollback copying, a 587.9ms Create→Video frame hitch, Lua ticks of 96ms/138ms, and a second client writing the same journal. Full evidence and the dependency-linked issue map are in `docs/investigations/2026-12-17-human-playtesting-regression.md`; live progress is in `docs/investigations/2026-12-17-human-usability-implementation-progress.md`.

**Gate 2 remains NOT PASSED / unmarked.** No advanced video/DAW/collaboration work should proceed until the P0/P1 human usability issues are verified in visible runtime scenarios and the owner personally confirms the normal workflow.
