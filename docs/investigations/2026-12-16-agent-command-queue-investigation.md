# Isolated agent command-queue delivery investigation (2026-12-16)

**Scope:** Priority 1 scientific root-cause isolation for intermittent isolated
scenario command delivery failures. Independent of creative-platform
functionality. No product feature assertions were weakened.

## Observed failure evidence

| Run | Scenario | Pinned gen | Requested → delivered | Outcome |
|---|---|---|---|---|
| `20261216_011331` | capability_registry_v1 | 1304 | `pin_project` queued; never delivered in 18s timeout | INCONCLUSIVE |
| `20261216_013200` | capability_registry_v1 | 1305→hot swap 1306 | `luau_demo` queued 01:32:11.560, delivered 01:32:27.596 (**16.0s late**) | INCONCLUSIVE |
| `20261216_013708` | creative_kernel_lua_v1 | 1306 | commands 1-3 delivered; command 4 queued 01:37:19.480, no delivered/received event; client ticked until 01:37:35.8 | INCONCLUSIVE |
| `20261216_014840` | creative_kernel_console_v1 | 1309 | commands 1-2 delivered (6.54s/6.99s); command 3 appended 01:48:49.361 (queue file contained 3 complete LF lines), no `dev-loop.command.delivered`/`terminal.command.received`; client frames/tick continued to 01:49:08.274 | INCONCLUSIVE |
| `20261216_015034` | creative_kernel_console_v1 | 1309 | commands 1-4 delivered promptly; command 5 requested 01:50:44.677, delivered 01:50:57.297 (**12.6s late**); all 30 commands then delivered; selftest reached and threw JSON null fields type_error | INCONCLUSIVE (assertions) |

Exact divergent causal stages observed from journals:
- **Command generated / written / flushed**: confirmed by dev-loop
  `dev-loop.command.request` and by queue file containing complete LF-terminated
  JSON records at the expected offsets (e.g. run 014840 lines 229/224/229 bytes;
  line 3 present in `.dev/agent-command-20261216_014840-client-01.jsonl`).
- **Reader observes new bytes / queues line**: no corresponding
  `dev-loop.command.delivered` or `terminal.command.received` event before the
  timeout; journal stop point is between *flushed* and *terminal received*.
  Existing production logs did not instrument reader-observed vs host-drained
  separately, so the fine-grained split is now instrumented:
  `dev-loop.command.reader-observed` (reader queued complete lines with unique
  `request_ids`, byte offsets/count) plus rate-limited
  `reader-stat-failed`/`reader-open-failed` and existing
  `dev-loop.command.delivered` / `terminal.command.*`.
- **Not generated/written**: rejected — queue file and request event existed.
- **Not scenario polling alone**: rejected — client journal itself contains no
  delivered/received/completed event for the missing request; and for late
  commands the client event wall_time proves execution itself occurred late.

## Independent minimal reproduction

Added standalone C++ harness target
`agent_command_queue_reader` (`devscripts/quality/agent_command_queue_reader_test.cpp`,
registered in `config/module-targets.json`), compiled/run by
`devscripts/module_verify.py` with no full game rebuild.

It exercises the exact causal-chain contract with unique correlation IDs per
command and records all stages:
`generated → written → flushed → reader_observed → parsed → dispatched →
terminal_received → executed → acknowledged`.

Cases (each run twice as repeated runs):
- sequential 1, 10, 100, 1000 commands appended while reader is running;
- partial writes (split line flush + delayed remainder);
- delayed writes;
- concurrent partial/delayed 100-command stream;
- reader restart + file replacement with new unique IDs (5 old + 7 new);
- mutation regression: deliberate faulty reader drops command #3; the detector
  must fail at the missing `reader_observed/terminal_received` stage.

Both reader implementations were tested:
- `prod` = continuous 25ms poll + `getline`/`tellg` offset logic (gen1309);
- `robust` = continuous 25ms poll + byte read from offset + consume only complete
  LF-terminated records, leaving a partial trailing record unconsumed.

Result (`python devscripts/module_verify.py agent_command_queue_reader --no-cache`):
all robust/prod cases PASS including 1/100/1000, partial, delayed, concurrent,
restart+replacement, repeated; mutation case PASS with
`fault_detected_at=reader_observed/terminal_received` (got 9/10).

Interpretation: the standalone reader algorithm itself survives all scripted
file-write patterns; the production failure is therefore specific to the
in-game reader thread/host-drain execution under real runtime activity (or
another process/hot-swap interaction), not to basic append/partial-line file
semantics. Previous speculative patch (continuous poll without stat cache) was
not sufficient: gen1309 still failed 014840/015034. The current correction uses
the robust byte reader and adds the missing stage instrumentation so a future
occurrence proves reader-thread observation vs host drain directly.

## Production fix applied

`src/engine/whole-game-entry.cpp`:
- reader loop now reads bytes from stored offset, consumes only complete
  LF-terminated records (strips optional CR), advances offset only by consumed
  bytes, and leaves partial trailing records for the next poll;
- emits bounded `dev-loop.command.reader-observed` event with count, up to 8
  unique `request_ids`, bytes read, offset before/after;
- emits rate-limited (≤1/s) `dev-loop.command.reader-stat-failed` /
  `dev-loop.command.reader-open-failed` diagnostics instead of silently
  continuing on errors;
- existing `dev-loop.command.delivered` + `terminal.command.received/resolved/
  completed` remain the terminal stages with the same correlation ID.

Build note: `3fe096219557` (queued for next build; included in active shared
build `9fdabc81db16` / attempt `3d2fce`, generation 1311 target). Post-build
pinned reruns of C01/C02/C05 will verify all commands deliver and validate the
reader-observed → delivered timing.

## Regression/mutation tests

- `devscripts/quality/agent_command_queue_reader_test.cpp` (module target
  `agent_command_queue_reader`), executed via `devscripts/module_verify.py`:
  1/10/100/1000 sequential, partial writes, delayed writes, concurrent stream,
  repeated runs, restart+replacement, and mutation-drop-third detection.
- Existing scenario/queue contracts remain unchanged; no assertions weakened.

## Update 2026-12-16 03:05Z — gen1312 recurrence isolates blocking-open stage

The byte-reader correction landed in generation 1312 and C01/C02/C05 evidence
runs were started. C02 run `20261216_023435` and C05 completeness run
`20261216_023744` delivered every command promptly (11/11 and 30/30), but the
very next C05 vehicle run `20261216_024309` recurred at the first command:

| Event | Run 024309 time (UTC) |
|---|---|
| last `dev-loop.command.reader-stat-failed` (queue missing) | 02:43:21.080 |
| queue file created, complete 211-byte line | 02:43:22.081 |
| `dev-loop.command.request` for `record_start gameplay` | 02:43:22.089 |
| client journal continued healthy gameplay events | through 02:43:38.828 |
| next `reader-stat-failed` / `reader-observed` / delivered / terminal | **none** |

Successful runs observed the first command 14–46ms after request
(`023303` 14ms, `023435` 46ms, `023508` 46ms, `023744` 26ms). In run `024309`
the client frame/gameplay thread kept ticking and logging for 16.7s while the
reader thread emitted no further progress at all. By elimination the reader
thread was inside `file_size`/stat, `std::ifstream::open`, or `read`, or hit a
silent `continue` (`!file.good()`/`data.empty()`), before queueing any line.

The repository already contains a measured stack for the same queue file:
gen1158 runs `20261210_010036/010056/010115` each blocked the main thread in
`NtCreateFile -> CreateFileA -> _sopen_s -> fsopen -> basic_filebuf::open ->
basic_ifstream` at `whole-game-entry.cpp executeAgentCommandFile`, for 3.7–4.7s
(see `docs/changelog/2026-12-10/20261210_0300-rocket-league-stall-ball-seam-visual.md`
and `docs/specs/vehicles/rl-freeplay-1to1.md`). Those runs motivated moving
I/O to a worker thread, but the worker still reopened the queue file every
25ms, so a blocking CreateFile still stalled command observation; shorter
observed stalls (12.6s/16s) and outright misses now fit that mechanism.

**Corrected conclusion:** `getline`/`tellg` was not the divergent stage. The
failing stage is the reader's repeated file open (`CreateFile`/`ifstream::open`)
on the agent command queue file under OS/AV open latency; moving the call to a
worker prevented frame freezes but not command-delivery latency/loss.

### Persistent-handle fix and isolated proof

- `src/engine/whole-game-entry.cpp`: open the queue file **once** and keep a
  persistent `std::ifstream` handle; each 25ms poll clears EOF and seeks to the
  logical offset to read newly appended bytes (complete LF lines only). Emit
  `dev-loop.command.reader-opened` with measured `open_ms`/`slow_open`; frame
  thread emits rate-limited `dev-loop.command.reader-stalled` with
  `phase`/`stalled_ms` if the worker blocks >1s in `stat`/`open`/`read`.
  `shutdownAgentCommandReader` resets started/stop so same-module restart works
  while preserving offset.
- `devscripts/dev_loop/parallel_test_runs.py`: precreate the empty isolated
  queue file before launching server/client, and wait for
  `dev-loop.command.reader-opened` before accepting scenario commands, so any
  initial open latency is outside per-command deadlines. Opt-out
  `MIMITA_SKIP_QUEUE_READER_READY=1` only for old-generation debugging.
- Standalone `module_verify.py agent_command_queue_reader --no-cache` now also
  runs a persistent-handle reader over the same 1/10/100/1000, partial,
  delayed, concurrent cases (all PASS while a separate `ofstream` appends under
  the held handle), plus fault-injection `slow_open` experiment:
  `slow_open_reopen_misses_deadline open_block_ms=1200 deadline_ms=400
  delivered_within=false divergence_stage=reader_open` PASS and
  `persistent_preopened_delivers_within_deadline ... delivered_within=true`
  PASS. Mutation drop-third still detected at
  `reader_observed/terminal_received` (got 9/10).

Build note `0e56c8530dde` queues this change. Active build c8c1d3
(`build-request-6c347d345220`) started before this edit and does not contain
it; after c8c1d3 terminates Agent1 files the combined build carrying it, then
reruns C01/C02/C05 serialized on the published pinned generation.

## Generation 1314 runtime confirmation and remaining file-open exposure (03:35-03:54Z)

The persistent reader fix was compiled into generation 1314 (snapshot of
`build-request-b10a38710ca5` / attempt `game-dll-20261216T031631606575Z-32fbf5`,
published 03:32Z after Agent1 recovered a false hotswap-failure marker caused by
post-build verification probing stale dead client PID 29652; that client had
exited normally at 02:59:45.600Z in run `20261216_014726`). Fresh isolated runs
on gen1314 confirmed the command queue fix: `dev-loop.command.reader-opened`
open_ms 0.16-0.17ms, every command observed/delivered promptly, including
C01 console PASS 25/25 (`20261216_034041`), persist_write PASS 2/2
(`20261216_034439`), persist_reopen PASS 5/5 (`20261216_034512`), C02
capability_registry_v1 PASS 33/33 (`20261216_034542`), and C05 completeness
PASS 40/40 (`20261216_034614`, verify 5.417s / 4761 ticks / 9 checkpoints).

However the same OS file-open latency class appeared in C05 replay
verification because `replay.verify_latest`/`replay.verify` opened the
recording file synchronously on the frame thread (measured during active build
81ef36, so build I/O pressure contributed): C05 vehicle run `20261216_034821`
blocked main thread >17.5s in `NtCreateFile -> CreateFileA -> sopen/fsopen`
after receiving the verify command; C05 mutation run `20261216_035025`
hash_flip verify took 10,702.8ms and actor_id mutation passed with
`checkpoints_checked=0` because `loadCheckpoints()` only scanned the current
run's journal. C05 owner is moving verify/inspect I/O to worker jobs with
scenario wait events (pending note `33336e2853e3`) and fixing persistent
checkpoint loading for arbitrary replay files. C03 also introduced a sandbox
regression: `wrapCreativeBindings` gated unprefixed keys (`submit`,
`create_project`) against `creative.*`, breaking C01 lua run `20261216_034150`
(19/24 assertions; C03 owner fixed with note `7c33a45659c4`). C14 evaluator
`_field_path` preferred colliding top-level journal metadata `reason` over
`fields.reason`, hiding replay.verify.failed reason counts; Agent1 fixed it to
prefer payload fields and added regression test (18 tests PASS,
creative-verify all PASS).


## Final pinned runtime confirmation — generation 1316 (2026-12-16 04:04-04:15Z)

Build request `build-request-78a6916f33e2` / attempt
`game-dll-20261216T040047920310Z-4df7ca` published generation 1316
(code_hash `d8a61a9c...`). Across all eight final serialized gen1316 runs
(C01 console `040701`, C01 lua `040738`, persist_write `040812`,
persist_reopen `040830`, C02 `040849`, C05 completeness `040913`, vehicle
`041108`, mutations `041313`): `dev-loop.command.reader-opened` open_ms
0.0875-0.3689ms, zero `dev-loop.command.reader-stalled`, and
observed==delivered counts (36/31/8/9/11/30/8/4); every scenario assertion
passed. The same OS file-open stall class was independently confirmed in
synchronous C05 verify on gen1314 and removed by off-main verify jobs plus
checkpoint sidecar on gen1316. Priority 1 command-queue delivery is fixed and
runtime-proven on the pinned generation.
