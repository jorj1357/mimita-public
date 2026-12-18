# issue-73157c0343c2: Codegen ledger drift fails the DLL build with no actionable error and no auto-regeneration

## Human report (verbatim, immutable)

> codegen check failed: packet_registry_codegen.py (stage.failed stage=codegen:packet_registry_codegen.py exit_code=1; no stderr, no file:line)


## Agent suggestion

### 2026-12-06T19:10:17.645Z — payload-pose-fix

Second occurrence (2026-12-06T19:07:37Z): attempt game-dll-20261206T190737007249Z-9b18ba failed in 14.6 s at the same packet codegen check with no file:line. Cause: another agent edited src/network/server-gamemode.cpp (build note db67e235b081, npc-arrival) after the ledger was regenerated, shifting dispatch lines again. `python devscripts/packet_registry_codegen.py --check` passes (packets=82) and rewrites the ledger; retry queued. This is the third build slot lost to the same stale generated file today; the fix should be auto-regeneration or an actionable event.

## Agent suggestion

### 2026-12-17T02:11:05.307Z — forensics-analysis

Forensic implementation-ready update (2026-12-16): dataset shows codegen_check_failed = 62/258 (24.0%) true failed builds, 15,910.1 s lifecycle (4.42 h), all at packet_registry_codegen.py pre-worker gate with no compile/TU and generic reason. 17/62 requests touched no packet-referencing path/ledger/header (secondary effect of shared tree drift); repeats up to 4x same issue+paths (issue-f671d8d149fd/server-gamemode.cpp). Preserved generator logs: check_ms 0.9-3.3ms, total 0.15-0.68s. Implementation: in devscripts/dev_loop/game_build.py:2002-2042, run deterministic generator against the frozen attempt snapshot into attempt-local outputs (extend packet_registry_codegen.py with source-root/header/ledger/manifest args; run write mode to .dev/generated or copy-on-write into snapshot without mutating live tree), use verified generated outputs for build identity/metadata, fail only on generator error/input-change; persist generator stderr/stale path/generation timing in attempt summary/event; extend validation fingerprint/cache. Source refs: game_build.py:2002-2042, devscripts/packet_registry_codegen.py:419-482, snapshot root game_build.py:2148. Acceptance: stale packet-ledger fixture in temp repo builds/publishes without codegen_check_failed using generated output and records old/new hashes; real packet source error still fails with file:line/stderr; live tree unmodified by check; zero codegen_check_failed in next N builds; regression tests in devscripts/quality/test_packet_registry_codegen.py + new test_game_build_codegen_autoregen.py or test_game_build_snapshot.py. See docs/investigations/2026-12-16-build-request-failure-forensics-analysis.md §2, §4, §6.2, §11 rank 1.
