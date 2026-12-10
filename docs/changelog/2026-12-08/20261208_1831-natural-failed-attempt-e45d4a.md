# Natural failed build timing: e45d4a

## Scope

Passively inspected the next natural whole-game DLL attempt after adding failed-stage timing and failed-attempt history support. No build, runtime process, build setting, or compiler input was started or changed for measurement.

## Attempt evidence

- Request `build-request-6090d147fe5a` was created at 2026-12-08 18:27:14Z and accepted at 18:27:21.389Z. Attempt `game-dll-20261208T182721388074Z-e45d4a` started at 18:27:21.388Z in the summary; its `build.started` row is 18:27:21.471Z. Request creation to attempt start was about 7.388 seconds. The dev-loop failure event at 18:27:36.838Z is 15.449 seconds after acceptance; attempt wall time is 15.041 seconds.
- The build failed before C++ compilation with `codegen check failed: packet_registry_codegen.py`. It did not produce a DLL.
- Typed timeline durations: manifest snapshot 5.105 s, manifest validation 0.019 s, source snapshot 5.045 s, cached resident-state codegen row 0.000 s (0.172 s between stage event timestamps), and packet-registry codegen 1.464 s before exit code 1. The largest completed measured stages were manifest snapshot and source snapshot. No object-cache scan, TU compilation, link, DLL validation, or publish occurred.
- Translation-unit queue/compile rows are absent. `compiled`, `reused`, `pending`, and changed paths are unavailable; the postmortem changed-path list is empty. Attached notes carry a header-fanout estimate of 3, but actual changed headers and fanout were not measured before codegen failed.
- The dashboard recent-history data function returned this failed attempt with `manifest_snapshot: 5.105` and `stage_durations_source: postmortem`. This verifies the history data path; the live dashboard window was not visually inspected. The manifest-stage failure producer remains unexercised because manifest snapshot completed successfully.

## Resource evidence

The resource sidecar sampled 18:27:21.388Z through 18:27:36.421Z for 15.033 s at a nominal 1 s interval, on 12 logical CPUs. Host mean CPU was 96.234%, peak 99.0625%, and minimum available RAM 2,292,805,632 bytes (about 2.14 GiB). Process peak CPU values are not time-aligned: PID 29780 mimita.exe peaked at 115.268% of one logical CPU / 9.606% whole host; PID 6976 pythonw.exe at 77.470% / 6.456%; PID 19780 mimita.exe at 72.883% / 6.074%; PID 20760 pythonw.exe build orchestrator at 58.521% / 4.877%. High host CPU is observed; its cause is unknown. Runtime alignment, live mode/map, player/NPC workload, frame/tick data, prebuild baseline, and host commit charge/limit are unavailable. The dev-loop state reported run ID `20261208_175044`, but fresh client/server journal evidence was not matched.

Artifacts: `.dev/build-timings/game-dll-20261208T182721388074Z-e45d4a.json`, matching `.jsonl`, `.resource.json`, `.resource.jsonl`, and `logs/2026-12-08/20261208_175044/dev-loop/events.jsonl`.

## Comparison and decision

Attempt 899026 failed at the same packet-registry codegen gate after 3.334 s; e45d4a's codegen stage took 1.464 s. This is not a matched performance comparison because the source notes and build context differ. No codegen or build-policy change is justified by these timings alone. The repeat failure signature and missing generator detail were appended to issue `issue-91e3384b219b`; full resource evidence was appended to `issue-136d4553ff92`.

Known successful samples remain: no-op 3.733 s; warm single-`.cpp` 121.306 s request-to-ready; header edit about 76.859 s. No cold/full or sub-1-second C++ build has been observed.

## Validation and limits

`python -m py_compile devscripts/dev_loop/game_build.py devscripts/dev_loop/gui.py` passed. The dashboard history reader returned the failed row with its stage duration. `git diff --check` reported trailing whitespace in a separate Rocket League backlog issue; targeted checks for the build observability changes and this changelog were clean. No live dashboard visual check or C++ build was performed.
