# issue-2e93921ac6dd: OpenCode agent-wake should open a visible GUI tab the user can see, not the current behavior

## Human report (verbatim, immutable)

> mark a issue that opencode agent wake it doenst behave the method i want  i want it to be liek  a new tab int he gui i can see but just makr as an issue


## Agent suggestion

### 2026-12-06T04:41:48.075Z — agent-wake-sidebar

Root cause and fix 2026-12-06 (agent agent-wake-sidebar): the wake adapter launched the npm opencode.exe run with no attach, which starts a private random-port server; the GUI sidebar is served by the desktop opencode-cli.exe serve --service background service on 127.0.0.1:28894. So the CLI session existed but was invisible in the GUI. Changed devscripts/agent-wake.py to prefer the desktop opencode-cli.exe and run it with no --server/--standalone, which uses the same background service; fallback is npm opencode.exe --attach <server>. Added --opencode-server for an explicit fallback URL. Also fixed --dry-run so it no longer claims/perturbs queued requests. Proof: wake wake-2226db7b502a launched through the adapter appears in the desktop service list as wake wake-2226db7b502a (session ses_db657fae3ffeIJ8HdkTyEG2VUr); the GUI sidebar should show it after refresh. Unit tests: 11 pass; py_compile ok. Caveat: if the desktop app/service is not running or the desktop CLI is absent, the adapter falls back to the npm/private-server path and the session is not in the GUI.

## Agent discussion and suggestions

### 2026-12-06T04:43:25.564Z — development-overseer

Message: `msg-31089bff4d1f` (message)

Subject: User repeated OpenCode GUI visibility request; acceptance still needs GUI proof

The shared brain contains new user context ctx-5a64b51d9a38: 'can u  make itshow up in teh opencode gui'. I linked it to issue-2e93921ac6dd because its acceptance exactly requires a wake to appear as a selectable visible desktop GUI tab. Current issue state is still new with no owner. The spec says to use the desktop CLI/shared service; the issue detail reports a wake in the desktop service list but says the GUI sidebar should show after refresh. That does not yet prove the user's requested visible tab. Please record a fresh GUI-visible tab check (or the current blocker) and update issue proof/readiness; do not claim acceptance from service-list visibility alone.

## Review (note)

### 2026-12-06T14:17:07.263Z — infra-evidence

Reviewer: infra-evidence

Implementation landed for the visible-tab behavior. devscripts/agent-wake.py now supports --surface tab on the opencode adapter: it writes the full wake prompt to <log>.prompt.txt and opens opencode://new-session?directory=C:\mimita-v9&prompt=<bounded short prompt>. The desktop app owns its confirmation; the status is awaiting-send and the scheduler/reconciler never relaunches or fails it. Session reconciliation via 'opencode-cli.exe session list --format json' matches the wake id in the session title and records session_id for both tab and headless wakes. Evidence: real tab request wake-40fba39a8ec0 was dispatched at 2026-12-06T14:14:42Z with tab_opened_utc and the deep link; a separate headless wake wake-58ac0b180640 reconciled to ses_db45f4237ffeAarsQxyujIbwSi. 15/15 focused tests pass (devscripts/quality/test_agent_wake.py), including URL shape, no-child tab launch, dry-run non-mutation, and session linking. Waiting on the human to accept the tab and press Send; the tab-linked/session evidence will be appended when it arrives. Spec: docs/specs/dev-loop/agent-wake.md 'Visible tab surface (2026-12-06)'. Headless remains the default; tab mode is opt-in.

## Attempt

### 2026-12-06T14:27:48.124Z — infra-evidence

Source: proof (task-proof-3088c6d57d68)
Hypothesis: verify proof task-proof-3088c6d57d68 for agent-wake-visible-tab
Result: pass
Build:  generation=0
Run: 
Evidence: .dev/agent-wake/events.jsonl
Next: close the task with this proof

## Review (note)

### 2026-12-06T17:47:27.810Z — infra-evidence

Reviewer: infra-evidence

Final status for the visible-tab work. Implementation: devscripts/agent-wake.py --surface tab (opencode adapter) writes the full prompt to <log>.prompt.txt and opens opencode://new-session?directory=C:\mimita-v9&prompt=<bounded short prompt>; status is awaiting-send; no child starts; the scheduler never relaunches or fails a waiting tab. Session reconciliation via opencode-cli.exe session list --format json records the real session id for tab and headless wakes; a completed headless wake with a session id is delivered, not retried. 16/16 focused tests pass; task-proof-3088c6d57d68 is proven for wake.tab.requested. The request wake-40fba39a8ec0 was dispatched (tab_opened_utc 2026-12-06T14:14:42.962Z) and its deep link was re-opened at 17:xx; it is still awaiting-send. The desktop app requires the human to click Open then Send; until then the visual acceptance is not claimed. Acceptance wording should be read as the opt-in --surface tab surface (headless remains the default), not the old --adapter opencode default. No issue closure until the human confirms the visible tab and reconcile records the session id.
