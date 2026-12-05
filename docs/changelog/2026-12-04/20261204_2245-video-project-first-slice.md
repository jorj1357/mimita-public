# Creator Studio video project foundation

## Objective
Continue the user goal for one hot-reloadable MiMITA.exe containing video, audio, and Luau creation tools, while preserving 240 FPS rendering and 60 Hz simulation targets.

## Changed source and specification
- Added a non-destructive multi-replay video project schema and async file-job contract to `docs/specs/creator-tools/video-editor.md`.
- Registered `video_project` and project-job events in `docs/architecture/naming/canonical-names.md`.
- Added `VideoProjectStore` create, add-replay-ranges, open, hash validation, immutable revision persistence, and error/event behavior in `src/replay/video-project-store.h` and `.cpp`.
- Registered `video_project create`, `add-replays`, and `open` terminal commands in `src/replay/replay-editor-commands.cpp`.

## Build evidence
Build request `build-request-deaac8b54c69` published generation 1042 with no compile/link errors. Attempt `game-dll-20261204T223723042404Z-3c575a` took 44.016 seconds. It compiled 3 translation units with 55.247 seconds aggregate compile time; peak host CPU was 99.4% and minimum available memory was 2885.4 MB. Postmortem: `.dev/build-timings/game-dll-20261204T223723042404Z-3c575a.json`. It recommends moving concurrent builds/tests off the critical path or scheduling off-peak. The postmortem and launch evidence were appended to issue `issue-5534074d9309`.

## Runtime evidence and limitation
Pinned runs `20261204_224012` (generation 1042, mode 1), `20261204_224104` (generation 1042, vehicle-freeplay mode 60), and control `20261204_224556` (generation 1041, vehicle-freeplay mode 60) all failed after the 25-second wait for `logger.started`; each server journal is empty. In this code path the test runner terminates the child after the readiness timeout, so `run.json` exit code 1 is post-cleanup and does not prove the child exited itself. The expected startup-output evidence in each `dev-loop/events.jsonl` is missing, so the child exit status before cleanup and logger startup stages are unknown. The generation-1041 control shows the symptom is not specific to generation 1042. Historical run `20261204_215219` used the same EXE build identity and DLL generation 1041 but its journals are pruned; it does not provide current proof. The EXE artifact identifies source generation 12 from 2026-12-03. No runtime behavior is claimed for this source slice.

A stale-daemon diagnosis was also corrected: the canonical combined dev-loop source hash was `19bf749f4184e68fc6f48ba9bd4ff29406a3a959e9406953470cd32aa3674d24` both before and after daemon replacement. The replacement changed daemon PID 33076 to 21496 and preserved the active server PID 23584, but did not fix the test-run symptom. Logger quota reconciliation runs before `logger.started`, which makes slow startup one hypothesis; no startup stage timings were preserved to confirm it. The next step is to retain startup output, determine whether the server is slow or exits, then repeat project create/add-three-replays/open and invalid-range rollback on a pinned compatible EXE/DLL. The build-resource sampling gap was recorded once on issue `issue-136d4553ff92`.

## Scope still open
This slice does not implement the video timeline UI, renderer/exporter, 60-second composition acceptance, image/text/audio tracks, transitions/effects, DAW, TTS, gameplay Luau bindings, or sandwich-shop game loop. Full performance and human visual acceptance remain unproven.


## Generation 1043 event-routing and runtime proof
The first run created revision 1 in generation 1042, but the project events were invisible because `VideoProjectStore::writeEvent` used `StructuredCategory::Replay` while `config/debuglogger.json` has `replay.level=off`. The smallest fix moved only these project events to the enabled `General` category in `src/replay/video-project-store.cpp`.

Build request `build-request-89cdea9d7f06` published game-DLL generation 1043 through attempt `game-dll-20261204T231050355685Z-0650f9`, with no compile/link errors. Total was 29.313 seconds: compile 18.422s, link 4.203s, publish 0.344s, queue wait 0s. Two translation units compiled; `src/replay/video-project-store.cpp` was slowest at 17.431s. Mean/peak host CPU was 47.73%/76.3% and minimum available memory was 4819.2 MB. Postmortem: `.dev/build-timings/game-dll-20261204T231050355685Z-0650f9.json`; note `90f7d5842675`.

Pinned runtime run `20261204_230651` kept server PID 3124 alive while the module loaded generation 1043. Its server journal records `game.hotness.summary` for generation 1043 with `server_failures=0` and `violations=0`. The client command created three 30-tick clips from three different replays, saved revision 2 with content hash `ea5ea27774411792e0b9e3aae496560012110a4c7c4e9641bfde33c98d6c8442`, and reopened that revision with 3 clips, 1 track, and no missing sources. An out-of-range tick request produced `video_editor.edit.rejected` and `video_editor.project.job.failed` with `previous_revision_active=true`; revision 2 remained the only saved head. Client journal: `logs/2026-12-04/20261204_230651/client-01/events.jsonl`; server journal: `logs/2026-12-04/20261204_230651/server-01/events.jsonl`.

The same server journal reports 60 Hz tick production with zero dropped steps. The run had zero NPCs and the client frame gate was uncapped, with over-budget samples; it is not evidence of 240 FPS acceptance. This slice still does not prove same-client executable reload, visible editor UI or video export, audio editor/TTS, Luau runtime bindings, or the sandwich-shop game loop.
