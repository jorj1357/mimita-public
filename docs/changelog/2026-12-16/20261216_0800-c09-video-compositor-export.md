// 2026-12-16 08:00 UTC

# C09 compositor, extensible effects and validated video export

# Task

- Task ID: issue-54de55cb8e5e (parent issue-7fa82d2dcce5)
- Session ID: ses_d83ea38a9ffeNa84NKRYYFpfmK
- Owner: creative-c02-agent3
- Focus: C09 first usable composed video from the C07 editor, validated MP4/MOV export, Lua effects, adjustment layers, media probe, portable packages, and unblocking network receive of protocol 56 DuelState
- Summary: Implemented the deterministic C09 offscreen compositor/effect export pipeline, proved it end to end with the harness scenario and independent FFmpeg verifier on generation 1334, and fixed the protocol 56 client receive-buffer truncation that blocked all RPG/vehicle startups on generation 1330
- Status: Gate 1 implementation and runtime proof complete; explicit integration follow-ups documented in the C09 spec; no Gate 2/human visual acceptance claimed
- Date, time, timezone: 2026-12-16T08:00Z
- Branch: codex/creative-studio
- Base commit: 2d5f312287f747a438e2321d222763d8c181206e
- Final commit: working tree in shared checkout (uncommitted; concurrent agents edited other files)

# Pre-existing changes

- The shared checkout contained many unrelated modified/untracked files from concurrent C01/C03/C04/C05/C06/C07/C08 and vehicle-match work. They were preserved and not claimed as this session's work.
- Files created or changed by this session: `src/creative/creative-video.h`, `src/creative/creative-video.cpp`, `src/network/udp-transport.h`, `devscripts/scenarios/creative_c09_video_export_v1.json`, `devscripts/quality/verify_creative_c09.py`, `devscripts/quality/test_creative_c09.py`, `devscripts/quality/test_udp_transport_buffer.py`, `docs/specs/creator-tools/creative-video-compositor-export.md`, decision-log appends in `docs/specs/creator-tools/creative-platform-architecture.md` and `docs/specs/creator-tools/video-editor.md`, issue records `issue-6647edf90f72`/`issue-54de55cb8e5e`, `docs/measurements/20261216_0757-c09-video-export.json`, and this changelog.

| File | Change |
|---|---|
| `src/creative/creative-video.h` | C09 public API |
| `src/creative/creative-video.cpp` | C09 compositor/effects/export/media/package implementation |
| `src/network/udp-transport.h` | protocol 56 receive buffer fix |
| `devscripts/scenarios/creative_c09_video_export_v1.json` | C09 runtime scenario |
| `devscripts/quality/verify_creative_c09.py` | independent output verifier |
| `devscripts/quality/test_creative_c09.py` | C09 static/mutation checks |
| `devscripts/quality/test_udp_transport_buffer.py` | receive-buffer regression guard |
- Pre-existing untracked JSON files caused repository-wide `check-json-contracts.py --changed` failures (`c06_scenario_result*.json`, `creative-projects/video-video/...`, `config/models/whiskers_fault_test.json`); they were not touched. Spec lint for changed specs passed 0 errors / 0 warnings.

# Requested behavior

User request on `issue-54de55cb8e5e`: "Claim and implement issue-54de55cb8e5e (C09 Compositor/Effects/Import/Export). Prioritize rendering the first usable video from the C07 editor. Implement and verify: compositing timeline content, offscreen rendering, configurable output resolution/frame rate, C04 rational frame evaluation, background encoding, audio-video export, export progress/completion notification, opening the exported file/folder, standard playable video output, extensible Lua-authored effects, effect parameters/keyframes, adjustment layers, monochrome/inversion, brightness/contrast/saturation, image/text overlays, motion blur and advanced effects according to audited requirements; reuse existing PostFX/C03/C04/C05/C06/C08/FFmpeg; verify output independently."

# Decision record

## Change: C09 deterministic offscreen composition, validated export, and fixes found by runtime proof

- Problem and observed evidence (run/issue link): C09 needed a shared renderer for preview and export, validated playable MP4/MOV output, and independent verification. Generation 1330 startup runs `20261216_061937`, `061959`, `062138`, and `062148` all failed readiness because client `UdpTransport::poll` had a 2048-byte receive buffer while protocol 56 `DuelStatePacket` is 2166 packed bytes (2022 before protocol 56); the client lost all packet 55, never ACKed it, and the server logged `network.server.reliable-event.delivery-degraded` with 43 pending events (`issue-6647edf90f72`). On generation 1332 run `20261216_070518`, C09 reached preview but failed `composition-load-failed` because the demo `title_text` effect initializer emitted an array instead of an object. Probe run `20261216_071701` on generation 1332 passed preview/effects/keyframes and failed validation with `Failed to open progress URL "pipe:1": Protocol not found`; the bundled `tools/ffmpeg.exe` enables only the `file` protocol, libx264/aac/pcm_s16le encoders, and mov/mp4/wav/null muxers. Probe run `20261216_073320` passed all 26 media/missing-media/fx-matrix/package assertions.
- Options considered:
  1. Use GL/PostFX shader offscreen rendering for C09 export - rejected because it would couple background export to the live GL thread/render owner and C06's full reconstructed 3D provider was not available; the software compositor is deterministic and independently decodable now, while GL/PostFX remains the native preview owner.
  2. Add MKV/AVI muxers or pipe-protocol FFmpeg support - rejected because adding dependencies/build variants is unapproved and the existing local FFmpeg binary explicitly lacks those muxers/protocols; MP4/MOV are supported and MKV/AVI return `container-unsupported`.
  3. Embed editable project data inside MP4 instead of a sidecar - rejected because the existing output requirement is standard playable video and the audited deliverable permits a portable project package; the explicit single-file package preserves assets/composition/effects with hashes.
  4. Chosen: deterministic CPU offscreen compositor in `creative-video.{h,cpp}` shared by preview/export, C04 `Rational` frame/keyframe evaluation, C01 operation state, C03 Lua operation path for effect definitions, C08 WAV audio mix/state fallback, external bundled FFmpeg encoded/decoded via file-only commands, strict full-decode validation that fails closed on missing parsed frame count, and explicit portable package JSON.
- Why this option: it produces a playable, independently verified first video from the C07/C01 project without claiming redistribution compliance or adding dependencies, keeps one sampled source/owner for frames and effects, reuses existing C03/C04/C05/C06/C08/C01 owners, and the runtime failure evidence isolated two minimal fixes (receive buffer size for protocol 56 and bundled-FFmpeg-compatible validation) that unblock all isolated runs.
- Falsifiable check: on generation 1334 (`7ba6b3da...3826e2`), isolated scenario run `20261216_075537` must pass 53/53 assertions with `network.mode.active`, `packet.route` 55, zero `network.server.reliable-event.delivery-degraded` events, validated MP4 (320x180@30, 60 frames, 48 kHz stereo audio, full decode) and MOV (160x90@24, 48 frames, full decode), Lua/adjustment effects and keyframe evaluations present, package verify pixel-equal, and independent verifier report `ok=true`; if any is absent the decision is falsified. Result: PASS, verifier `docs/measurements/20261216_0757-c09-video-export.json` `ok=true`.
- Rollback: revert the files listed above to base commit (or remove untracked C09 files and restore `src/network/udp-transport.h`); the shared checkout includes other agents' changes that must be preserved.

# Specification alignment

- Current specification paths: `docs/specs/creator-tools/creative-video-compositor-export.md` (contract, R-C09 rules, event contract, decision log), `docs/specs/creator-tools/creative-platform-architecture.md` and `docs/specs/creator-tools/video-editor.md` (decision-log links), `docs/specs/dev-loop/dev-loop.md` (build/run/evidence rules).
- Exact requirements: shared preview/export rendering through C04 rational time/keyframes; bounded effects including monochrome/invert/brightness/contrast/saturation/gamma/hue/vignette/chromatic aberration/lens distortion/pixelate/posterize/motion blur/blur/grain; adjustment layers only affect accumulated layers below; Lua-authored effect definition via `creative.submit`; media probe inventory with actionable rejection codes; background host job export with progress/notification/open; MP4/MOV only justified by bundled FFmpeg muxers; strict full decode/frame/audio/sync/sha validation before success; portable package round trip.
- Why the change follows the specification: one shared `renderCompositionFrame` path feeds preview and export; events and validation gate match R-C09; no invalid output is emitted as validated; explicit gaps are recorded.
- Conflicts or decisions: GPU/GL offscreen PostFX path, imported video-file decoding, C06 full reconstructed 3D replay frame provider, true multi-frame temporal motion blur, MKV/AVI support, package embedded in MP4, redistribution compliance, and Gate 2/human visual acceptance remain explicit follow-ups; software motion blur is bounded directional spatial blur and the replay layer consumes C05/C06 scene-schema data.
- The protocol 56 receive-buffer fix is recorded in `issue-6647edf90f72` and validated by zero degraded events and `packet.route` 55 in the final run.

# Exact implementation changes

## File: `src/creative/creative-video.h`, `src/creative/creative-video.cpp`

- Lines/functions/headings: added C09 public API/registration, deterministic RGB frame buffer/compositing/effects, media probe, background `runDetached` export worker, `validateEncodedOutput`, preview snapshot cache, package create/import/verify, notifications/open helper, and console capability commands (`video_c09_demo_compose`, `video_export_preview`, `video_export`, `video_media_probe`, `video_project_package`, `video_project_import_package`, `video_project_package_verify`, `video_export_open`, effect define).
- Old content or behavior: no C09 compositor/export owner existed; existing replay/PostFX export paths did not provide composed timeline export with validated background encoding.
- New content or behavior: one software compositor renders layers/effects/keyframes; effect definitions come from `effect_definition` objects or registry JSON; export mixes WAV/audio state, invokes the bundled FFmpeg to MP4/MOV, validates container metadata, full video decode (libx264-to-null, file `-progress`), exact parsed frame count, audio sample/sync tolerance, SHA-256, preview/encoder alignment; removes invalid output and emits failure events otherwise; creates completion notifications and open requests; creates/imports/verifies hashed portable packages.
- Reason: fulfills C09 priorities and evidence contract with one owner per visible quantity.
- Why unrelated behavior is preserved: only C09 commands/events and the added renderer/validator are introduced; existing replay/PostFX and C08 owners are reused rather than duplicated.

## File: `src/network/udp-transport.h`

- Lines/functions: `UdpTransport::poll` includes `network/schema/packet-common.h` and sizes `buffer[MAX_RECEIVE_PACKET_BYTES]` instead of `buffer[2048]`.
- Old content or behavior: 2048-byte stack buffer truncated/dropped protocol 56 `DuelStatePacket` (2166 bytes), blocking client mode start across modes.
- New content or behavior: receive buffer covers the shared maximum packet size; only `src/network/multiplayer-packets.cpp` is affected per dependency graph.
- Reason: restores protocol 56 delivery with a minimal client-only fix; guarded by `devscripts/quality/test_udp_transport_buffer.py`.

## File: `devscripts/scenarios/creative_c09_video_export_v1.json`, `devscripts/quality/verify_creative_c09.py`, `devscripts/quality/test_creative_c09.py`

- Scenario defines the visible C09 runtime proof (50 steps / 53 assertions), creates valid six-layer composition, effects, audio, media fixtures, probes/rejections, missing-media failure, MP4/MOV/AVI cases, package roundtrip; fixed missing brace in `c09_fx_matrix_compose` Lua.
- Independent verifier uses only Python stdlib and `tools/ffmpeg.exe` with file-protocol progress + libx264 null decode to independently verify frames/duration/resolution/audio/sync/package/preview/absence.
- Static test checks C09 contract and six mutations; UdpTransport guard checks buffer sizing and catches the 2048-byte mutation.

# Validation

- Source/static: `python devscripts/quality/test_creative_c09.py` PASS (257318 bytes, 6 mutations); `python devscripts/quality/test_udp_transport_buffer.py` PASS (2048-byte mutation detected); `python devscripts/packet_registry_codegen.py --check` ok packets=89; `python devscripts/spec-lint.py --changed` 0 errors / 0 warnings (23 pending, 26 rules). Repository-wide `check-json-contracts.py --changed` fails only on pre-existing untracked files from other agents (see Pre-existing changes).
- Build: attempt `game-dll-20261216T074807768574Z-aae7cf` (request `build-request-1140a9e645e3`, note `3af56c9cec0f`) published generation 1334 at 2026-12-16T07:53:18Z; DLL `build/game/generation-1334/game-g1334.dll` sha256 `7ba6b3da0ca0b501f3a9634503383a50347e1a367c803c1a70bdf23f9c3826e2`; compile 251.0s, link 10.4s, total 311.0s vs 300s budget; postmortem names `src/creative/creative-video.cpp` 139.5s compile dominance and 195.9s queue wait. Build attempt `game-dll-20261216T065438694588Z-3b67e9` published generation 1332 with `src/network/udp-transport.h` fix. Earlier generation-1330 proof attempt failed at startup before C09 code due `issue-6647edf90f72`.
- Runtime (Gate 1): isolated visible scenario run `20261216_075537` pinned generation 1334 (`game_dll_identity.sha256 7ba6b3da...3826e2`) PASS 53/53 assertions, verdict PASS. Client journal `logs/2026-12-16/20261216_075537/client-01/events.jsonl` shows `network.mode.active`, `packet.route` 55, preview at 1000000us pixel sha256 `b8eaa0f7...a078d`, validated MP4 (320x180@30, 60 frames, 2000ms, 192000 audio samples, sync 0ms, sha256 `6a5e7c4f...f44e5f`), validated MOV (160x90@24, 48 frames, sha256 `bbd9a06c...2d0441a`), AVI rejected `container-unsupported`, 4 media inventories + 7 rejections, missing media fails without validated, fx matrix preview effects, package created/imported/verified with pixel_equal true. Server journal has zero `network.server.reliable-event.delivery-degraded` events.
- Independent verifier: `python devscripts/quality/verify_creative_c09.py --export-dir replays/exports/c09-demo --out docs/measurements/20261216_0757-c09-video-export.json` exit 0, `ok=true`: MP4 h264 320x180 30fps 60 decoded frames duration 2000ms aac 48000 stereo 96000 audio frames sync 0; MOV h264 160x90 24fps 48 decoded frames aac 48000 stereo 96000 frames; preview PNG 320x180; package 3 assets hashed and 1 effect; AVI and missing MP4 absent.
- Proof ledger: `issue-54de55cb8e5e` integration proofs `evidence-779e3c36fd7e` and `evidence-0cd1fa7d6c4b` result `proven`; fix issue `issue-6647edf90f72` has runtime proof on the final run.
- Input/interaction evidence: scenario commands generated through the in-game terminal `luau_eval`/creative commands, export launched as background host job (`main_thread_poll_max_ms 0.17`), completion notification shown and open-folder dry-run emitted `video_editor.export.open_requested`.
- Hot-reload/deployment/human review: generation 1334 published; post-build verification passed in same client PID 14284 per build watcher report; no deployment and no human visual acceptance claimed (Gate 2 remains human).

# Output files

- `replays/exports/c09-demo/c09_demo.mp4` (67840 bytes, sha256 `6a5e7c4f601d0dd55d31aa3935099e03c471549de2d41d8d738b84c384f44e5f`)
- `replays/exports/c09-demo/c09_demo.mov` (58927 bytes, sha256 `bbd9a06cb3a3041e4d85a61223d60a0f8a0b47c617aac58031a3408422d0441a`)
- `replays/exports/c09-demo/preview_1000ms.png`, `replays/exports/c09-demo/fx_matrix.png`, `replays/exports/c09-demo/c09_demo.mimita-video.json`
- `docs/measurements/20261216_0757-c09-video-export.json`
- `docs/specs/creator-tools/creative-video-compositor-export.md`
- Run evidence: `logs/2026-12-16/20261216_075537/` (`scenario-results/creative_c09_video_export_v1-scenario-creative_c09_video_export_v1-aa1d6efe.json`)
