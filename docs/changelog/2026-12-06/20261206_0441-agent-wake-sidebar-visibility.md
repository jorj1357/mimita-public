# Agent-wake sessions visible in the OpenCode GUI

- Task ID: agent-wake-sidebar
- Session ID: session-0f54d7bf5973
- Owner: agent-wake-sidebar
- Focus: dev-loop agent-wake adapter and OpenCode GUI session visibility
- Summary: The opencode wake adapter launched the npm CLI with no attach, which starts a private random-port server; the desktop GUI uses a separate background service, so wake sessions were invisible in the sidebar. The adapter now prefers the desktop `opencode-cli.exe` default background service, with an npm `--attach` fallback and an explicit `wake.adapter` event. Also fixed `--dry-run` so it no longer claims queued requests.
- Status: source and tests changed; unit tests pass; a live test wake created a session visible in the desktop service session list. Full GUI visual acceptance remains a human check.
- Date, time, timezone: 2026-12-06T04:41:00Z
- Branch: codex/creative-studio
- Base commit: a8c06f537021f34d0bb5af0a99d67b5b8013906c
- Final commit: uncommitted working tree

# Pre-existing changes

- Exact status output: the checkout already contained many modified source/config/spec files and untracked changelogs/issues from other agents. This session changed only `devscripts/agent-wake.py`, `devscripts/quality/test_agent_wake.py`, `docs/specs/dev-loop/agent-wake.md`, and this changelog.
- Files not created or modified by this session: all other modified/untracked files in the checkout.

# Requested behavior

- User: "where is the next agent how come i cant see it in the sidebar in oepncode"
- User: "how to make it show int eh sidebar of opencode"
- User: "can u make itshow up in teh opencode gui"
- Issue: `issue-2e93921ac6dd` — OpenCode agent-wake should open a visible GUI tab the user can see.

# Decision record (required for every source or config change)

## Change: Run opencode wakes on the desktop GUI background service

- Problem and observed evidence: wake `wake-6a364f88c454` was running under `C:\Users\guita\AppData\Roaming\npm\node_modules\opencode-ai\bin\opencode.exe run --dir C:\mimita-v9 --format json --auto --title "wake wake-6a364f88c454"` with no `--attach`, so it started a private random-port server. `opencode session list` showed the wake session, but the desktop CLI `opencode-cli.exe session list` did not; the GUI sidebar is served by the desktop background service (`opencode-cli.exe serve --service`, `127.0.0.1:28894`). A direct desktop-CLI run created a session that appeared in the desktop service list (`ses_db65904cfffe2GhPoMYErns68p`, title `wake sidebar test 2`).
- Options considered:
  1. Keep the private npm CLI server and ask the user to use `opencode export` or the CLI session list - rejected because private-server sessions do not satisfy the user's visible-GUI requirement and stay outside the sidebar.
  2. Pass `--server http://127.0.0.1:28894` to the desktop CLI - rejected because the service requires basic auth for explicit URLs and returned `Server at http://127.0.0.1:28894 requires a password; set OPENCODE_PASSWORD`.
  3. Use the desktop CLI with its default background service (no `--server`, no `--standalone`), with an npm `--attach` fallback and an explicit `wake.adapter` event - chosen.
- Why this option: the desktop CLI default is the same service the GUI uses and already owns the local auth, so the wake session appears in the GUI sidebar. It avoids copying a password, avoids a second server, and keeps a fallback for machines without the desktop CLI.
- Falsifiable check: a wake dispatched through `devscripts/agent-wake.py --adapter opencode` appears in `opencode-cli.exe session list` with the `wake <id>` title and in the desktop sidebar. The test wake `wake-2226db7b502a` produced session `ses_db657fae3ffeIJ8HdkTyEG2VUr`, title `wake wake-2226db7b502a`.
- Rollback: `git checkout -- devscripts/agent-wake.py devscripts/quality/test_agent_wake.py docs/specs/dev-loop/agent-wake.md`; no runtime state.

# Specification alignment

- Current specification paths: `docs/specs/dev-loop/agent-wake.md`.
- Exact requirements: the opencode adapter uses the desktop GUI background service when available; no `--server`/`--standalone` for the desktop CLI; npm `--attach` fallback; `--opencode-server` override; explicit `wake.adapter` service field; dry-run is side-effect-free.
- Why the change follows the specification: the spec now states the GUI-visibility requirement and the adapter behavior.
- Conflicts or decisions: the previous adapter behavior (private CLI server) is replaced; no password is stored or printed.

# Exact implementation changes

## File: `devscripts/agent-wake.py`

- Lines/functions/headings: added `_desktop_opencode_root`, `_desktop_opencode_cli`, `_desktop_opencode_server_from_log`, `_desktop_opencode_server`, `_opencode_server_for`; changed `_adapter_command` to prefer the desktop CLI default service; added `--opencode-server`; added `wake.adapter` event with `service`/`standalone`; moved the `dry_run` return before request mutation.
- Old content or behavior: npm `opencode run --dir ...` always started a private server; dry-run claimed the request and incremented attempts.
- New content or behavior: desktop CLI `run --format json --auto --title ...` uses the shared background service; npm fallback uses `--attach <server>`; dry-run prints the command and prompt path without claiming; an explicit server URL is available for fallback.
- Reason: make wake sessions visible in the OpenCode GUI and remove the dry-run side effect.
- Why unrelated behavior is preserved: codex/generic adapters, the queue, pause/resume, conditions, dedupe, logging, and child process launch are unchanged.

## File: `devscripts/quality/test_agent_wake.py`

- Lines/functions/headings: added desktop main-log URL parsing, desktop-CLI command selection, npm attach fallback, and dry-run non-mutation tests.
- Old content or behavior: only prompt delivery/pause tests.
- New content or behavior: 11 unit tests cover the GUI-visibility adapter contract and the dry-run invariant.
- Reason: prevent a regression back to the private-server path or a side-effectful dry-run.
- Why unrelated behavior is preserved: existing tests remain.

## File: `docs/specs/dev-loop/agent-wake.md`

- Lines/functions/headings: new "OpenCode GUI visibility" subsection under Adapter.
- Old content or behavior: adapter list and safety only.
- New content or behavior: desktop CLI default service, npm attach fallback, `--opencode-server`, explicit `wake.adapter` service field, dry-run invariant, acceptance.
- Reason: record the durable contract for visible wake sessions.
- Why unrelated behavior is preserved: pause/resume, safety, and `next` sections are unchanged.

# Changed files and reverse steps

| File | Before | After | Why | Reverse |
|---|---|---|---|---|
| `devscripts/agent-wake.py` | npm private-server wake | desktop CLI shared service + npm attach fallback | GUI-visible sessions | `git checkout -- devscripts/agent-wake.py` |
| `devscripts/quality/test_agent_wake.py` | prompt/pause tests | adapter visibility + dry-run tests | lock the contract | `git checkout -- devscripts/quality/test_agent_wake.py` |
| `docs/specs/dev-loop/agent-wake.md` | adapter list only | GUI visibility contract | durable requirement | `git checkout -- docs/specs/dev-loop/agent-wake.md` |
| `docs/changelog/2026-12-06/20261206_0441-agent-wake-sidebar-visibility.md` | no record | this changelog | decision/evidence | delete this file |

# Contract / ABI changes

- Contract: dev-loop agent-wake adapter behavior; no game ABI.
- Version bump: none.
- Compatibility: desktop CLI path is Windows-specific; `shutil.which("opencode-cli")` is the cross-platform fallback. npm `--attach` remains the fallback when the desktop CLI is unavailable.
- Reverse: revert the files.

# State / schema changes

- Domain: wake request JSON gains optional `opencode_server`; no required field.
- Old schema: request without `opencode_server`.
- New schema: optional string, empty means auto-discover/fallback.
- Migration: none; `getattr` keeps old requests working.
- Reverse: revert the adapter; extra field is ignored by old code.

# Deleted paths

- Path: none.
- Before: not applicable.
- Why: no deletion.
- Reverse: not applicable.

# Diagnostics

- Owner/category: `wake.adapter` in `.dev/agent-wake/events.jsonl`.
- Input: selected command executable, server URL, service (`desktop`/`attach`/`private`), standalone flag.
- Decision: desktop CLI default service when available.
- Output: one event per launch.
- Failure or rejection reason: explicit `service=private` when the GUI service is unavailable.
- Rate limiting: one event per wake launch.

# Validation

- Focused skill paths and results: OpenCode skill loaded; desktop service/CLI behavior inspected.
- Tests and exact commands: `python -m unittest devscripts.quality.test_agent_wake` → 11 tests OK; `python -m py_compile devscripts/agent-wake.py devscripts/quality/test_agent_wake.py` → ok; `python devscripts/changelog.py --validate <this file>`.
- Build status: no game DLL build; dev-loop tooling only.
- Runtime or hot-reload evidence: test wake `wake-2226db7b502a` launched through the adapter; desktop service session `ses_db657fae3ffeIJ8HdkTyEG2VUr` title `wake wake-2226db7b502a` appears in `opencode-cli.exe session list`. A direct test session `ses_db65904cfffe2GhPoMYErns68p` title `wake sidebar test 2` also appears.
- Output files: this changelog; `.dev/agent-wake/logs/2026-12-06T04-41-01.664Z-wake-sidebar-test-2.log`.

# Measured evidence

- Before: wake session `ses_db675d173ffe657lbaqt2Z749b` (title `wake wake-6a364f88c454`) existed in the npm CLI session list but not in `opencode-cli.exe session list`; the desktop sidebar did not show it.
- After: wake `wake-2226db7b502a` launched through the adapter produced desktop session `ses_db657fae3ffeIJ8HdkTyEG2VUr`; the title appears in `opencode-cli.exe session list`. The direct test session `ses_db65904cfffe2GhPoMYErns68p` also appears.
- Timestamps: 2026-12-06T04:41Z launch; session list 23:41 local.
- Tick/frame/network measurements: not applicable.

# Regression review

- Regression entry appended: no
- Why this is or is not a confirmed regression: the previous adapter behavior was a capability gap, not a confirmed regression.
- Related regression paths: none added.

# Human acceptance

- Visual review: not claimed. The desktop service session list contains the wake session; the human should confirm it appears in the sidebar after refresh.
- Gameplay review: not applicable.
- Multiplayer review: not applicable.
- Still unverified: sidebar auto-refresh behavior; desktop CLI absence fallback; non-Windows desktop path.

# Agent handoff context

- Owner: agent-wake-sidebar.
- Focus: agent-wake adapter GUI visibility.
- Files to check: `devscripts/agent-wake.py`, `devscripts/quality/test_agent_wake.py`, `docs/specs/dev-loop/agent-wake.md`.
- What another agent should not redo: do not revert to the npm private-server path; do not pass `--server` to the desktop CLI without auth; do not make dry-run mutate requests.
- Next exact step: have the user confirm the `wake wake-2226db7b502a` tab is visible in the desktop sidebar; if not, inspect desktop UI refresh/session filtering and add a GUI-side session refresh event.

# Automatic evidence

- Branch/base/final: codex/creative-studio; a8c06f537021f34d0bb5af0a99d67b5b8013906c; uncommitted.
- Git status: modified `devscripts/agent-wake.py`, `devscripts/quality/test_agent_wake.py`, `docs/specs/dev-loop/agent-wake.md`; new changelog.
- Diff stat: see `git diff --stat -- devscripts/agent-wake.py devscripts/quality/test_agent_wake.py docs/specs/dev-loop/agent-wake.md`.
- Build identity: no game build.
- Generation: current game generation 1059 (not built by this session).
- Artifact: not applicable.
- Journal path: `.dev/agent-wake/logs/2026-12-06T04-41-01.664Z-wake-sidebar-test-2.log`.
- Session ID: session-0f54d7bf5973.

# How to reverse

- Uncommitted source file: `git checkout -- <file>`
- Deleted file: `git restore --source=<base> -- <file>`
- Committed change: `git revert <commit>`
- Generated file: rerun its generator
- ABI/state/schema change: none.
- Reverse only files touched by this session. Preserve pre-existing changes.

# Related feature record

- Issue: `issue-2e93921ac6dd` — OpenCode agent-wake visible GUI tab.
