# issue-73157c0343c2: Codegen ledger drift fails the DLL build with no actionable error and no auto-regeneration

## Human report (verbatim, immutable)

> codegen check failed: packet_registry_codegen.py (stage.failed stage=codegen:packet_registry_codegen.py exit_code=1; no stderr, no file:line)


## Agent suggestion

### 2026-12-06T19:10:17.645Z — payload-pose-fix

Second occurrence (2026-12-06T19:07:37Z): attempt game-dll-20261206T190737007249Z-9b18ba failed in 14.6 s at the same packet codegen check with no file:line. Cause: another agent edited src/network/server-gamemode.cpp (build note db67e235b081, npc-arrival) after the ledger was regenerated, shifting dispatch lines again. `python devscripts/packet_registry_codegen.py --check` passes (packets=82) and rewrites the ledger; retry queued. This is the third build slot lost to the same stale generated file today; the fix should be auto-regeneration or an actionable event.
