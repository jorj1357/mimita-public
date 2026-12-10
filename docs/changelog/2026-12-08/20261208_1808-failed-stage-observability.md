# Failed-attempt build stage observability

## Scope

Passively inspected natural whole-game DLL attempts after G1124. No build, build setting, dev-loop, or game process was started, stopped, or changed to collect these measurements.

## Evidence

| Attempt | Request/attempt timing | Result and measured stages | Files/resources |
|---|---|---|---|
| `game-dll-20261208T173727485418Z-8e50d9` | Request created 17:37:09.645Z; attempt started 17:37:27.499Z (17.854 s request-to-attempt); failed event 17:37:55.946Z (46.301 s request-to-terminal); attempt total 27.763 s | Failed with `RuntimeError: source tree changed repeatedly while building the manifest`. `manifest_snapshot` started at attempt elapsed 1.098 s and had no matching `stage.completed` or `stage.failed`; exact stage duration is unavailable. Three inventory/digest passes were visible. No translation-unit event; cache/header fanout and later phases unavailable. | Resource capture: 26 samples over 27.721 s; 12 logical CPUs; mean host CPU 98.734%, peak 100%, minimum available RAM 1,846,792,192 B (1,761.2 MiB). Runtime alignment unavailable. |
| `game-dll-20261208T174223065390Z-899026` | Request created 17:42:08.283Z; attempt started 17:42:23.124Z (14.841 s request-to-attempt); failed event 17:43:01.857Z (53.574 s request-to-terminal); attempt total 37.606 s | Failed at `codegen check failed: packet_registry_codegen.py`. Timeline: manifest snapshot 20.858 s, manifest validation 18 ms, source snapshot 6.099 s, resident-state codegen 0 ms, packet-registry codegen 3.334 s. No translation units compiled; changed paths/header fanout unavailable. The saved summary omits stage durations, but the current postmortem reader reconstructs `manifest_snapshot: 20.858 s` from its typed completion row. | Resource capture: 34 samples over 37.593 s; 12 logical CPUs; mean CPU 98.878%, peak 100%, minimum available RAM 1,099,517,952 B (1,048.6 MiB). Runtime alignment unavailable. |
| `game-dll-20261208T175648406789Z-3057ff` | Request proposed 17:48:40.584Z, accepted 17:56:44.784Z; attempt started 17:56:48.406Z (3.622 s accepted-to-start); dev-loop failure event 17:57:19.945Z (35.161 s accepted-to-terminal); attempt total 29.827 s | Failed with `RuntimeError: source tree changed repeatedly while building the manifest`. `manifest_snapshot` started at attempt elapsed 613 ms; `build.failed` arrived at 29.666 s without a terminal stage event, so exact stage duration is unavailable. The slowest subphase was `owner_resolver` at 13.933 s. No translation units compiled; changed paths/header fanout and later phases unavailable. | Resource capture: 28 samples over 29.794 s; 12 logical CPUs; mean CPU 95.836%, peak 100%, minimum available RAM 1,614,192,640 B (1,539.4 MiB). Runtime alignment unavailable. |

All three attempts failed before a ready DLL. These failures do not satisfy the clean warm single-`.cpp` comparison. Earlier matched-type evidence remains:

- No-op `26481c`: 3.733 s attempt wall, 0 compiled / 730 reused / 0 pending; it misses the `<1 s` no-op target.
- Single-source `.cpp` `707c34`: `vehicle-system.cpp`, no changed headers, 2 compiled / 730 reused; 121.306 s request-to-ready, with 96.293 s in changed-source preflight and a 95.962 s TU compile. It misses the `<10 s` common-path target.
- Header change `afdacb`: `vehicle-types.h` fanout 23, 25 compiled / 706 reused; 76.622 s attempt wall and about 76.859 s request-to-ready.

None reaches the current sub-1-second stretch target. No cold/full build was observed.

## Decision record

**Problem and evidence:** Failed manifest attempts persist `build.failed` but can omit the manifest stage's terminal duration. In 8e50d9 and 3057ff, the timeline has `stage.started(manifest_snapshot)` followed by `build.failed` with no exact stage boundary. In 899026, a completed 20.858 s manifest stage exists in the timeline, but its saved postmortem omits the typed value and recent-history fallback skips failed attempts.

**Options considered:**

- Infer an exact stage duration by subtracting `stage.started.elapsed_ms` from `build.failed.elapsed_ms`. Rejected because the latter can include exception propagation and failure reporting.
- Change manifest retry/freshness behavior to avoid these failures. Rejected because the evidence identifies concurrent source-tree changes but does not justify weakening snapshot consistency or changing retry policy.
- Emit a typed `stage.failed` duration/error at the manifest stage boundary, reconstruct only from stage terminal events, and display available values for failed attempts. Chosen because it explains failures without changing build behavior or mislabeling a whole-attempt boundary as a stage time.

The spec decision is recorded in [build-why-and-postmortem.md](../../specs/dev-loop/build-why-and-postmortem.md). The postmortem reader now accepts `stage.failed` as a terminal manifest-stage measurement. Focused payload inspection reconstructs 899026 as 20.858 s and leaves 8e50d9 and 3057ff unknown because their timelines lack a terminal stage event; Python syntax validation and `git diff --check` pass. Owner patches for emitting the missing failure event and showing failed-attempt values in recent history were proposed to the active lease holders and remain pending. The dev-loop has no active build but has a pending batch; it was not restarted.

**Falsifiable next check:** A future naturally occurring manifest-stage exception must record a matching `stage.failed` row with `duration_ms` and bounded error, and the failed attempt's dashboard row must show that duration. A started stage lacking a terminal row must remain unavailable. Compare the next matching warm single-`.cpp` result to its accepted-request-to-ready target without triggering a build for measurement.
