# Wakes queue on host pressure, open visible tabs, and yield to builds

# Task

- Task ID: ses_d8f5720f3ffeFiwqP3KTIQVqsf
- Session ID: ses_d8f5720f3ffeFiwqP3KTIQVqsf
- Owner: wake-admission
- Focus: agent wake dispatch under host resource pressure
- Summary: Admission gate, build-first blocking, session tabs, priority, dedupe, cleanup
- Status: implemented and validated on the live queue; one human-observed tab pending the build finishing
- Date, time, timezone: 2026-12-13T19:21:23+00:00
- Issue: issue-2af0dca8021c
- Branch: codex/creative-studio
- Base commit: 3ebf8a1745a7c9bdfd9872d571c3329c98fe92d8
- Final commit: 3ebf8a1745a7c9bdfd9872d571c3329c98fe92d8 (uncommitted work; no commit requested)

# Pre-existing changes

- The shared checkout carries other agents' uncommitted work (titlebar close,
  animation, Luau disaster registry, mode packs, `src/main.cpp`,
  `src/network/server.cpp`, `devscripts/game_build_worker.py`, and their issue
  and changelog files). This session did not touch those paths and did not
  revert them.
- `devscripts/agent-wake.py` was not leased when this session started.
  `devscripts/dev-loop.py` is leased by `survive-luau-loop` until
  2026-12-13T20:19Z, so the planned `[WAKES]` status line and a dev-loop drain
  hook were dropped; the drain lives in `agent-wake.py`'s own daemon instead.

# Requested behavior

Verbatim user context `ctx-972670188299` (issue-2af0dca8021c): wake agents
should be queued by host PC resource pressure; wakes should show up in the UI
automatically instead of only in the session list; the PC and builds should be
protected because build speed depends on available CPU and RAM.

# Decision record (required for every source or config change)

## Change: host-pressure and build-first wake admission

- Problem and observed evidence: `agent-wake.py run_once` launched every
  eligible request. `.dev/agent-wake/events.jsonl` shows 4 launches within 0.2 s
  at 2026-12-13T18:32:59Z, 3 at 18:22:02Z, and 3 at 18:26:55Z. At 18:40Z the
  host had 12 logical CPUs, 16,025 MB RAM, 2,579 MB available, CPU 88.6%, and
  `build/game/progress.json` showed `status=running phase=compile jobs=1`.
  `memory_aware_compile_job_capacity` = `(available_ram_mb - 1536) // 768`, so a
  second compile job needed 3,072 MB; 4 live wake sessions plus their tool
  children kept the host below it.
- Options considered:
  1. Leave dispatch unthrottled and only lower adapter priority - rejected
     because RAM, not CPU, set the job count.
  2. Gate on CPU only - rejected because the live sample showed CPU already at
     88-100% from the build while the binding limit was available RAM.
  3. Admit on quota plus RAM floor plus build state, with FIFO and an aged
     override - chosen.
- Why this option: it protects the exact quantity that sets compile jobs
  (available RAM at the two-job floor) and blocks wakes for the whole build,
  while FIFO plus `max_defer_seconds` keeps reviewer work from starving.
- Falsifiable check: with a build active, `run --once` returns only `deferred`
  rows with `wait_reason=build_in_progress:*` and emits no `wake.launched`;
  after the build clears, at most 2 launch oldest-first. Live check passed at
  19:15:37Z (two deferred, zero launched, `cpu_percent=100`,
  `available_ram_mb=2468.3`).
- Rollback: `git checkout -- devscripts/agent-wake.py` and remove
  `config/dev-loop/agent-wake-policy.json`.

## Change: visible session tab per wake

- Problem and observed evidence: headless wakes create sessions only visible in
  the desktop session list; the `tab` surface prefills a prompt and waits for a
  human send, and three such wakes had sat in `awaiting-send` since Dec 6/9/10.
- Options considered:
  1. Make `--surface tab` the default - rejected because it trades autonomy for
     visibility and needs a human send.
  2. Desktop notification only - rejected because the user asked to see the
     wake, not just hear about it.
  3. Launch headless, then open `opencode://session/<id>` - chosen.
- Why this option: the desktop app documents `session/<id>` as opening the
  session from its own server with no confirmation dialog, so autonomy and
  visibility are both preserved.
- Falsifiable check: a launched wake writes `wake.session.opened` with the
  session id and URL, and a visible tab appears. Unit coverage:
  `test_follow_opens_session_tab_without_a_prefilled_prompt`.
- Rollback: revert `devscripts/agent-wake.py`; set policy `surface` to
  `headless`.

## Change: below-normal adapter priority, duplicate merge, cleanup

- Problem and observed evidence: adapter children inherited normal priority
  while the compiler ran at `below_normal`, and a second wake for the same
  issue/agent/condition was accepted (the queue held 1,538 request files, 986
  failed and 431 cancelled).
- Options considered:
  1. Keep normal priority and rely on the quota alone - rejected because agent
     tool subprocesses would still outrank the compiler.
  2. Enforce dedupe by issue+agent only - rejected because build-failed and
     build-published companion wakes must both queue.
  3. Dedupe by issue+agent+condition, below-normal/idle children, cancel stale
     confirm tabs, archive terminal requests - chosen.
- Falsifiable check: `wake.launched.priority` is recorded and the live daemon
  reports priority class `0x40`; a duplicate add returns the live request and
  emits `wake.deduplicated`; maintenance cancelled the three stale
  `awaiting-send` wakes and archived 854 terminal requests.
- Rollback: revert `devscripts/agent-wake.py`; archived request files remain in
  `.dev/agent-wake/archive/2026-12/`.

# Specification alignment

- Current specification paths: `docs/specs/dev-loop/agent-wake.md` (new
  `R-WAKE-ADMISSION-01`, "Host admission and build protection", "Session tab
  surface (2026-12-13)"), `docs/specs/dev-loop/agent-build-queue.md`,
  `docs/specs/dev-loop/agent-context-contract.md`.
- Exact requirements: no wake while a build is active or pending; at most
  `max_active_wakes` live; RAM floor at the two-compile-job budget; visible
  session tab; one wake per issue/agent/condition; one context wake, not three.
- Why the change follows the specification: the spec previously required
  "one active wake per issue/agent" without implementation and had no host
  admission; this implements both and records the human's numeric choices in
  the decision log.
- Conflicts or decisions: the dev-loop `[WAKES]` status line was dropped because
  `devscripts/dev-loop.py` is leased; wake counts remain available from
  `agent-wake.py status`, and the tab is the primary visibility surface.

# Exact implementation changes

## File: `devscripts/agent-wake.py`

- Lines/functions/headings: `policy`, `host_sample`, `build_state`,
  `active_wakes`, `admission`, `_record_deferral`, `launch`, `run_once`,
  `_start_follower`, `follow`, `ensure_daemon`, `maintenance`, `status`, CLI.
- Old content or behavior: every eligible request launched on one pass;
  `--surface` was `headless` or `tab`; the adapter child inherited normal
  priority; no dedupe outside `--dedupe-key`; no daemon was started by anything.
- New content or behavior: admission before each launch; FIFO ordering by
  `created_utc`; one `wake.deferred` per reason/window; `wake.deferred.override`
  after 1800 s for CPU/RAM only; `session` surface opens
  `opencode://session/<id>` via a bounded follower; children run at
  `below_normal`/`idle`; issue+agent+condition dedupe; stale confirm-tab
  cancellation and request archiving; single-daemon auto-start with a start
  lock; `follow` and `maintenance` commands.
- Reason: issue-2af0dca8021c.
- Why unrelated behavior is preserved: conditions, fallbacks, tab confirm mode,
  pause semantics, prompt text, and the session-matching path are unchanged.

## File: `devscripts/dev_loop/build_resource_sampler.py`

- Lines/functions/headings: new `sample_host_once()`.
- Old content or behavior: host sampling existed only inside the build
  admission and sampler classes.
- New content or behavior: one public one-shot sampler (psutil, then kernel32
  fallback) that wake admission reuses.
- Reason: one sampling owner instead of a third duplicate sampler.

## File: `config/dev-loop/agent-wake-policy.json`

- New file with the documented defaults (2 / 0 / 3072 MB / 75% / 1800 s /
  session / below_normal / idle / 12 h / 14 d / 5 s).

## File: `devscripts/agent_coord.py`

- `_queue_high_context_wake`: `agents[:3]` becomes `agents[:1]`, so a
  high-priority user context wakes one agent instead of three.

## File: `devscripts/quality/test_agent_wake.py`

- Adds `WakeAdmissionTests`: build blocking, quota, RAM floor, CPU ceiling,
  fail-closed sampling, aged override, oldest-first dispatch, duplicate add,
  different-condition coexistence, maintenance, and session-tab follow.

## File: `docs/specs/dev-loop/agent-wake.md`,
## `docs/specs/dev-loop/agent-build-queue.md`,
## `docs/specs/dev-loop/agent-context-contract.md`

- New rule and admission/session-tab contracts, the cross-link that wakes obey
  the same host budget as builds, and the one-agent context wake.

# Changed files and reverse steps

| File | Before | After | Why | Reverse |
|---|---|---|---|---|
| `devscripts/agent-wake.py` | unthrottled dispatch | admission + tabs + cleanup | issue-2af0dca8021c | `git checkout -- devscripts/agent-wake.py` |
| `devscripts/dev_loop/build_resource_sampler.py` | no public one-shot sampler | `sample_host_once` | one sampler owner | `git checkout -- devscripts/dev_loop/build_resource_sampler.py` |
| `devscripts/agent_coord.py` | 3-agent context wake fanout | one agent | protect host resources | `git checkout -- devscripts/agent_coord.py` |
| `devscripts/quality/test_agent_wake.py` | 17 tests | 28 tests | prove admission | `git checkout -- devscripts/quality/test_agent_wake.py` |
| `docs/specs/dev-loop/agent-wake.md` | no admission contract | `R-WAKE-ADMISSION-01`, tab surface, decision log | spec-first | `git checkout -- docs/specs/dev-loop/agent-wake.md` |
| `docs/specs/dev-loop/agent-build-queue.md` | build-only budget | wakes cross-linked | spec-first | `git checkout -- docs/specs/dev-loop/agent-build-queue.md` |
| `docs/specs/dev-loop/agent-context-contract.md` | wake all active agents | one wake | spec-first | `git checkout -- docs/specs/dev-loop/agent-context-contract.md` |
| `config/dev-loop/agent-wake-policy.json` | absent | policy defaults | new owner | `Remove-Item config/dev-loop/agent-wake-policy.json` |

# Contract / ABI changes

- None. Wake request JSON gains optional fields (`wait_reason`,
  `defer_seconds`, `deferred_utc`, `child_priority`, `tab_url`,
  `tab_opened_utc`, `follower_pid`); readers tolerate their absence.

# State / schema changes

- Domain: `.dev/agent-wake/`.
- New files: `daemon.pid`, `daemon.lock`, `maintenance.json`, `archive/<YYYY-MM>/`.
- Migration: none; old requests load unchanged.

# Diagnostics

- Owner/category: `AGENT_WAKE` in `.dev/agent-wake/events.jsonl`.
- Output events: `wake.deferred`, `wake.deferred.override`, `wake.session.opened`,
  `wake.tab.failed`, `wake.tab.skipped`, `wake.deduplicated`,
  `wake.cancelled(reason=stale_awaiting_send)`, `wake.daemon.spawned/started/stopped`.
- Rate limiting: `wake.deferred` emits at most once per reason per
  `defer_event_min_seconds` (600 s).

# Validation

- `python -m unittest devscripts.quality.test_agent_wake -q` -> 28 tests, OK.
- `python devscripts/spec-lint.py --changed` -> 0 errors, 0 warnings, 3 rules.
- `python devscripts/agent-wake.py status` -> policy loaded, `building=true`,
  `build_reason=game_dll_building`, two deferred requests with reasons.
- `python devscripts/agent-wake.py run --once` -> two rows, both `deferred`
  with `wait_reason=build_in_progress:game_dll_building`, zero launches.
- `python devscripts/agent-wake.py maintenance` -> cancelled the three stale
  `awaiting-send` wakes, archived 854 terminal requests.
- `python devscripts/agent-wake.py resume` -> daemon pid 18812; priority class
  read as `0x40` (idle); `wake.daemon.started` interval 5.0.
- Build status: not run; no compiler input changed.

# Measured evidence

- Before: 2 live wake sessions + queued work with no cap; 4 launched in 0.2 s;
  available RAM 2,579 MB; game-DLL compile jobs = 1.
- After (2026-12-13T19:15:37Z): 0 launches while building; two requests deferred
  with `cpu_percent=100` and `available_ram_mb=2468.3`; no repeated
  `wake.deferred` events in the following 6 minutes.
- Timestamps: 18:32:59Z (4-launch burst), 19:15:37Z (deferral), 19:19:19Z
  (cleanup), 19:19:35Z (daemon spawn).

# Regression review

- Regression entry appended: no.
- Why this is or is not a confirmed regression: this is a new admission
  behavior, not a regression of shipped behavior.

# Human acceptance

- Visual review: partial. The desktop app accepted
  `opencode://session/ses_d8f8722c8ffeN2ODy941JY8PeR` at 2026-12-13T19:44:31.849Z
  (`main.log`: "deep link received via second-instance"), with no confirmation
  dialog and no error, which proves the visibility mechanism. Human
  confirmation that the tab is visible is still pending.
- Gameplay review: not applicable.
- Multiplayer review: not applicable.
- Still unverified: tab focus behavior (may raise the app window); the
  post-build automatic launch of the two deferred wakes and their tabs.

# Agent handoff context

- Owner: wake-admission
- Files to check: `devscripts/agent-wake.py`,
  `config/dev-loop/agent-wake-policy.json`,
  `devscripts/dev_loop/build_resource_sampler.py`.
- What another agent should not redo: do not add a second sampler, a second
  drain daemon, or a dev-loop `run --once` call inside the wait handler.
- Next exact step: when the current build finishes, confirm the daemon launches
  at most two wakes, a visible tab appears, and `wake.session.opened` is
  recorded; if the tab steals focus, open only the first and notify the rest.

# Automatic evidence

- Branch/base/final: codex/creative-studio / 3ebf8a1745a7c9bdfd9872d571c3329c98fe92d8 / 3ebf8a1745a7c9bdfd9872d571c3329c98fe92d8
- Journal path: C:\mimita-v9\logs\2026-12-13\20261213_171649\dev-loop\events.jsonl
- Wake journal: C:\mimita-v9\.dev\agent-wake\events.jsonl
- Session ID: ses_d8f5720f3ffeFiwqP3KTIQVqsf

# Related feature record

- Feature path: `docs/specs/dev-loop/agent-wake.md`
