# Build request recovery, orphan adoption, and truthful dashboard

- Session `build-request-recovery`
- Issue `issue-2791810bc8df`
- Status source, focused tests, and real root build verified; issue evidence appended

# Decision record

- Problem and evidence. Generation 1417 (`game-dll-20261220T165644009961Z-795185`) stopped recording translation-unit completions at 17:00:19Z while 193 later started rows continued to 17:30:32Z; daemon PID 3936 exited 17:00:21Z with code 1 (cause unknown) and wrote no attempt summary. Request `build-request-4c01c58e456a` stayed `building` with empty attempt ID/generation 0 until stale-reaped as `superseded/stale_no_update`, and all 1006 existing `build_requests` rows had empty `build_attempt_id`. The worker printed stdout synchronously from `Progress.record`, the daemon consumed stdout through a possibly-blocking callback, and daemon `save_state` could exit on unhandled `PermissionError`. Leaving these paths unchanged was rejected because a lost reader/daemon stalls completion recording and strands requests. Bypassing the single-worker/approval/resource gates or letting the coordinator silently supersede active builds was rejected because it risks duplicate or concurrent workers. Stopping unverified processes was rejected because PID reuse/identity mismatch is unsafe.
- Rejected alternatives were rejected because leaving synchronous stdout/state IO could still stall recording or kill the daemon; bypassing single-worker/approval/resource gates could duplicate/concurrent builds; stopping unverified PIDs risks killing reused/unrelated processes; silently stale-reaping building requests loses the actual attempt result.
- Chosen option: decouple worker output from recording with a non-blocking writer and independently drained driver pipe; make durable state writes bounded/non-fatal and block new admission after persistent failure; bind the real build attempt ID at launch and propagate terminal results to every attached request; reconcile orphaned `building` requests only after PID + creation time + executable + checkout command + attempt ID + matching progress verification; preserve unverified/live processes and report them; show separate truthful build values in the dashboard; and bound resource-wait starvation with an explicit single-job degraded admission after the budget.
- Why this option: it preserves the root dev-loop as the only build authority, the one-worker admission gate, approval policy, revision coalescing, and unrelated processes while making lost notifications/daemon death and stale UI state observable and recoverable.
- Falsifiable check: blocked stdout consumers do not stop `Progress.record`; controlled test daemon kill adopts only a verified live worker and finalizes dead/terminal workers with the actual attempt ID without duplicates; lost notification recovers once; two agent identities requesting one revision coalesce to one request/attempt; persistent state-write failure blocks admission and reports without stopping an active build; dashboard shows separate attempt/phase/completion/heartbeat/request/attempt/generation values with explicit unknown/stale states.
- Specification `docs/specs/dev-loop/agent-build-queue.md` (`R-BUILD-DISPATCH-01`), `docs/specs/dev-loop/delivery-reliability.md` (`R-DEVLOOP-STATUS-01` plus state/output/orphan contract), `docs/specs/dev-loop/build-time-observability.md`, `docs/specs/dev-loop/dashboard.md`.

# Changes

| Path | Change |
| --- | --- |
| `devscripts/game_build_worker.py` | Added non-blocking bounded output writer, worker identity/heartbeat/last-completion progress fields, and safe printing. |
| `devscripts/dev_loop/game_build.py` | Added independent stdout reader/drain with critical result preservation and optional attempt ID/request IDs in progress/context. |
| `devscripts/agent_coord.py` | Persist/report `build_attempt_id`; stopped stale reaper from silently superseding `building` requests owned by root dev-loop. |
| `devscripts/dev-loop.py` | Non-fatal bounded state writes with storage-failure admission block; attempt IDs linked at launch and terminal propagation for all requests; verified orphan adoption/recovery; request details in state/status; degraded resource admission after bounded wait; safer requester identity/idempotent submission; durable terminal wait output. |
| `devscripts/dev_loop/gui.py` | Separate truthful attempt/phase/last-completion/heartbeat ages, request/attempt IDs, published generation, in-flight capacity warning, and explicit unknown/stale states. |
| `devscripts/quality/test_game_build_stdout_recovery.py` | New blocked-output/progress-continuity tests. |
| `devscripts/quality/test_build_request_recovery.py` | New orphan identity/adoption/terminal, controlled test-daemon kill, lost-notification, two-agent coalescing, storage failure, attempt linking, and degraded admission tests. |
| `devscripts/quality/test_dashboard_build_state.py` | New truthful separate-value and explicit-unknown tests. |
| `docs/specs/dev-loop/*` | Contract and decision log updates. |

# Verification

- Focused tests: `test_game_build_stdout_recovery` (3), `test_build_request_recovery` (14), `test_build_coordinator` + `test_dev_loop_request_delivery` (18), `test_dev_loop_reliability` (33), plus relevant watch/dashboard/resource tests passed. `test_dashboard_build_state` retains 4 pre-existing separator expectation failures (source uses `x` where old tests expect `·`).
- Controlled test-daemon kill: live worker with verified PID/creation/executable/attempt was adopted once, then finalized after termination; identity mismatch stayed unverified and was not stopped/adopted; terminal/dead orphan cases linked/finalized requests with attempt ID.
- Real root dev-loop build: agents `build-request-recovery` and `build-request-recovery-peer` requested the same snapshot (`recovery-verification-20261220-1`); peer returned `duplicate/coalesced` to `build-request-e8ace935a39a`. Peer queued the request through root dev-loop; request waited on resource pressure then admitted; attempt `game-dll-20261220T200246762842Z-4779ab` published generation 1435 at `2026-12-20T20:04:20Z` (93.703 s total, 78.656 s worker, changed `src/gamemode/map-config.cpp`, compiled 2/skipped 787, postmortem `.dev/build-timings/game-dll-20261220T200246762842Z-4779ab.json`). Request DB/lifecycle and `current.json` link attempt ID 4779ab and generation 1435. No duplicate attempt/timing file or worker occurred. Postmortem suggestion: peak CPU 99.4%, minimum free memory 566 MB; schedule away from critical host load.
- Dashboard process PID 34836 was reloaded and its log shows fresh active/idle refresh cycles without render errors; live model output during/after build showed request/attempt IDs, separate clocks, last completion, heartbeat age, in-flight/capacity, published generation, and stale snapshot indicator.
- Evidence appended to `issue-2791810bc8df`. Duplicate stale watcher processes 19412/25020 (lock owner 27416 preserved) were stopped after verified command lines because they raced daemon replacement during verification.
