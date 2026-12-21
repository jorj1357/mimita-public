# Crash evidence runtime proof and exact-report GUI

Issue: `issue-7508a39c4d54` (R-CRASH-EVIDENCE-01, R-DASHBOARD-CRASH-01).
Agent: `crash-evidence-exec`. Context: `ctx-b8897aa79f21`, `ctx-61373a9683a2`.

## Decision record

### Problem and observed evidence

Run `20261220_055709` client-01 generation 1416 recorded 19,572 consecutive
`std::bad_alloc` render failures and exited `0xCFFFFFFF` with no dump.
Source-side crash evidence existed from prior work, but no rebuilt resident EXE
had been verified in a pinned runtime run, caught render failures had no
controlled injection, and the crash journal was never checked at maximum
breadcrumb/stack bounds. The dashboard Crash details Toplevel also closed
immediately because its Python wrapper was not retained.

### Options considered

- **Game-DLL-only capture**: rejected because a game DLL can be unloaded on hot
  reload while the handler must survive it.
- **Rely on minidumps alone**: rejected because caught exceptions and external
  termination are not represented by an in-process minidump.
- **Exhaust memory to provoke `std::bad_alloc`**: rejected as unsafe and
  non-deterministic.
- **Show a reconstructed summary in the dashboard**: rejected because the GUI
  must show the exact saved report fields, including unavailable values and
  copyable evidence paths.
- **Keep the tooling-only proof path**: rejected because the issue requires
  pinned runtime evidence against independently verified EXE SHA-256 and game
  DLL generation, including a hot-reload crash.

### Chosen decision

- Keep the resident crash handler as the single crash-evidence owner
  (`src/debug/crash-handler.cpp/.h`) and extend the host render catch path to
  capture `catch_site_stack` with `stack_kind=catch_site`, strictly separate
  from faulting stacks.
- Add debug-only (`#ifndef NDEBUG`) one-shot deterministic injection:
  `render_fail_test CONFIRM` arms the next render throw; `crash_test CONFIRM MAX`
  fills the breadcrumb ring and recurses deeply for maximum-bound JSON proof.
  Never exhaust system memory.
- Add a compile-time worst-case escaped-size `static_assert` for the 131072-byte
  crash journal line buffer.
- Make `crash_display.py` render exact saved report fields, label faulting vs
  catch-site stacks and recovered failures accurately, and provide copyable
  evidence paths / full report. Retain the Toplevel reference in `gui.py`.
- Record `catch_site_stack`/`stack_kind` and crash-text memory/allocation fields
  in `incident_evidence.py`; preserve `preceding_failure_recovered`.
- Regenerate stale `config/hot-reload/packet-ledger.json` via
  `packet_registry_codegen.py` (unblocked codegen precheck).

Specifications updated: `docs/specs/debug-logging/debug-logging.md`
(R-CRASH-EVIDENCE-01 decision log/good-bad events) and
`docs/specs/dev-loop/dashboard.md` (R-DASHBOARD-CRASH-01 exact report, copyable
paths, recovered-failure attribution).

### Falsifiable check

A pinned run on the rebuilt resident EXE produces `process.crash` with faulting
stack, memory, bounded recent operations, allocation location `unavailable`, and
written report/minidump artifacts; caught render failure produces a separately
labeled `catch_site_stack` and recovers; maximum breadcrumb/stack probe leaves
valid JSON; missing-dump records `minidump_written=false` with report intact;
external termination and normal stop claim no cause when unknown; a recovered
failure is labeled "not the exit cause"; and the visible dashboard Crash details
window shows the exact saved report with copyable evidence paths.

## Implementation summary

- `src/debug/crash-handler.cpp/.h`: `captureCurrentThreadStackTrace`;
  journal buffer capacity `static_assert`; residency only.
- `src/host/host-runtime.cpp`: catch-site stack capture on first caught render
  failure (try-guarded, bounded), `catch_site_stack`/`stack_kind` journal fields.
- `src/debug/debug-diag-commands.cpp`: `render_fail_test CONFIRM` one-shot arming
  and `crash_test CONFIRM MAX` bounds probe, both `#ifndef NDEBUG`.
- `src/game/game-module.cpp`: consumes one-shot render injection and throws
  inside `gameRender`, caught by host render wrapper.
- `devscripts/dev_loop/crash_display.py`: exact saved report formatter,
  faulting vs catch-site stack labels, recovered-failure attribution,
  `crash_evidence_paths`, copyable report/path buttons.
- `devscripts/dev_loop/incident_evidence.py`: added `catch_site_stack`,
  `stack_kind`; crash-text fallback parses memory/allocation and preserves
  `preceding_failure_recovered`.
- `devscripts/dev_loop/gui.py`: retain Crash details Toplevel and bind it to the
  newest persisted exit report even if the queue panel does not re-render.
- `devscripts/quality/test_crash_display.py`,
  `devscripts/quality/test_incident_evidence.py`: 13 focused tests (28 including
  `test_dev_loop_watch`) pass.
- `config/hot-reload/packet-ledger.json`: regenerated; `--check` passes.

## Build and identity evidence

- Resident EXE attempt `exe-build-20261220T134933-8f37658a` succeeded (115.172 s).
  Artifact `.dev/builds/2026-12-20T18-51-28.110605Z/mimita.exe` SHA-256
  `8A0293611889BC1E34E0A5418C0CCF9B00A3B4C402EFDB6E255D2278E8C58F9D`
  (matches `build-identity.json` and run `run.started` `executable_sha256`).
  Binary contains `catch_site_stack`; `render_fail_test` is absent from EXE and
  present in the game DLL as intended.
- Game DLL attempt `game-dll-20261220T185133305776Z-9d689a` succeeded (47.297 s),
  generation `1433`, `build/game/generation-1433/game-g1433.dll` SHA-256
  `F40831A761901B7D9637F24CDEFACF12589926069A3E9869EFB0C7877979458F`
  (matches `current.json`/`ready.json` `code_hash`).
  Note: `.dev/current/mimita.exe` hardlink was still the old Dec 19 artifact;
  all proof pinned the immutable `2026-12-20T18-51-28.110605Z` artifact.
- Game DLL attempt `game-dll-20261220T193021617703Z-cbebc4` succeeded (105.281 s),
  generation `1434`, changed sources `src/debug/debug-diag-commands.cpp`,
  `src/gamemode/map-config.cpp`; used for hot-reload proof.

## Runtime evidence (pinned isolated runs)

- `20261220_185811` client PID 6172, EXE SHA `8a0293...`, generation 1433:
  canary text posted to GLFW then `crash_test CONFIRM`. `process.crash`:
  exception_code `3221225477`, address `0x7fffec6b262d`, faulting stack length
  566 (game-g1433.dll frames), `allocation_location=unavailable`, memory
  working/private/available `998068224`/`791240704`/`1382625280`,
  `report_written=true`, `minidump_written=true`; report 2325 bytes, minidump
  272875 bytes (MDMP); `recent_operations` length 1260 contains input-key
  transitions only, no canary or key codes anywhere in journal/report; all 12643
  client lines valid JSON.
  Same run: `render_fail_test CONFIRM` produced `game.frame.render-failed` with
  `stack_kind=catch_site`, separate catch-site stack, then
  `game.frame.render-recovered` (failure_count 1, 9.5088 ms).
- `20261220_190054` client PID 31472 (`crash_test CONFIRM MAX`): journal parse
  valid across 3698 client + 10451 server lines; `recent_operations` 2040 chars
  (30 retained maxprobe entries), stack 1632 chars at 32-frame cap; report and
  dump written.
- `20261220_190250` client PID 33420 missing dump (pre-created `.dmp.tmp`
  collision): `report_written=true`, `minidump_written=false`, no `.dmp` file,
  text report 2186 bytes intact.
- `20261220_190445` client PID 27196 external `TerminateProcess(0xE0000001)`:
  no `process.crash` or crash artifacts (in-process capture impossible);
  watcher-published exit report classified `nonzero process exit; cause unknown`,
  cause_status `unknown`, incident failure `None`, stack `Unavailable`.
- `20261220_191024` client PID 29544 render failure recovered, then external
  termination `0xE0000002`; watcher-published report summary:
  `Recovered earlier failure (not the exit cause): ...`, cause unknown,
  faulting stack unavailable (caught exception).
- `20261220_190550` server 2744/client 18048 normal stop: no crash events or
  crash artifacts; journals valid.
- `20261220_191631` client PID 31368 hot reload: started generation 1433, then
  private ready manifest updated to published generation 1434; same PID journal
  shows `game.generation.swap_begin` -> `game.generation.swap_end` ->
  `game.generation.activated` generation 1434. Then `crash_test CONFIRM`:
  `process.crash` occurs after activation, stack frame `game-g1434.dll+0x50262d`,
  report 1664 bytes and minidump 310295 bytes (MDMP), allocation unavailable,
  report/dump written true; all 88773 client lines valid JSON.

## GUI visual verification

Dashboard PID 19280 restarted from current source; primary Chrome ChatGPT window
not used. Opened `Crash details` from the visible dashboard after publishing run
`20261220_185811` via the watcher publication function: window `MiMITA crash
details` persisted and showed exact report fields (exit/classification/cause
status, generation 1433, active DLL, executable path/time, exception code and
address, faulting stack, catch-site stack unavailable label, allocation
unavailable, exact memory bytes + MiB, recent operations, artifact paths).
`Copy evidence paths (7)` copied the exact crash txt, dmp, client journal,
`.dev/exit-reports/client-6172-20261220T191125425228Z.json`, dev-loop events,
console log and watch log. `Copy full report` copied the full exact formatter
text. Dashboard exit line shows `Recorded crash: ...`; screenshots exist in the
agent session artifacts (not repository files).

## Proof records verified

- `task-proof-26e9b8d54c3d` fault-stack-allocation
- `task-proof-eaa5f867e6af` memory
- `task-proof-cdf9fa68c9e9` recent-inputs-operations
- `task-proof-0fd9a522a989` minidump
- `task-proof-6bde93227720` gui-explanation
- `task-proof-6b490e6c36ca` json-bounds
- `task-proof-61316ca069cb` resident-identity
- `task-proof-a36c062fcf2e` hot-reload
- issue evidence `evidence-fdba70aebb02` integration `proven`

## Limits and follow-ups

- Allocation location remains `unavailable` by construction; caught exceptions
  cannot recover the unwound throw site. Faulting stacks and catch-site stacks
  are separate fields/labels.
- Isolated test runs are not automatically watched for exit reports; the actual
  watcher `_publish_client_exit` was invoked against the isolated run manifest
  to exercise the real exit-report/`last-game-client-exit.json` path for GUI
  proof. Primary agent launches were blocked by shared dirty cold inputs (not
  our change).
- `test_dashboard_build_state` has 4 pre-existing middle-dot-vs-`x` failures in
  the shared tree unrelated to this change.
- No commit or push to GitHub was performed; working tree changes remain local.
  `.dev/current/mimita.exe` still hardlinks the old Dec 19 artifact until a
  primary dashboard launch stages the new immutable build.
