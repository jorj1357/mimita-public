# Build request retries and dashboard history

- Session: codex-build-request-status
- Issues: issue-80dfb9ab9c5c, issue-0bff776475f1
- Context: codex-build-request-status-user-20261224
- Status: Local implementation and focused tests complete. Launcher build remains blocked by the unreachable daemon endpoint.

# Decision record

- Problem and evidence. The approved launcher request could not reach the daemon despite a fresh heartbeat.
- Alternatives. Unbounded retries can hang indefinitely. Retrying after an ambiguous send can duplicate a build. A separate builder would violate shared build authority.
- Chosen option. Retry only before sending, at most five attempts, and record each transition in a shared journal displayed by the existing dashboard.
- Why. The existing dev-loop retains build authority and the user can see connection failures and their timing.
- Falsifiable check. A refused connection followed by success sends once, a rejection stops immediately, an ambiguous send is never repeated, and unavailable endpoints stop after five attempts.
- Specification: docs/specs/dev-loop/dashboard.md, R-DASHBOARD-BUILD-REQUEST-01.

# Evidence

- Four focused retry tests passed and Python compilation passed.
- The existing dashboard build-state suite had four failures from pre-existing separator differences between its expectations and HEAD.
- The approved launcher request build-request-8ae0ba26814a was retried five times. Each attempt failed before dispatch. No launcher build started.
- Journal: .dev/build-control-attempts.jsonl. The running dashboard has not been visually verified with the new code because the daemon control endpoint was unreachable.
