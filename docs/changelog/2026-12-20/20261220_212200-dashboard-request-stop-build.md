# Dashboard build stop request

Issue `issue-e816216c8627`, context `ctx-c7ff2f78dcce`, rule
`R-BUILD-STOP-01`.

## Decision record

The dashboard lacked a scoped stop request while a long DLL build was running.
Stopping the daemon would affect unrelated sessions. A bare stop signal could
also hit a newer build after the dashboard refreshed.

The dashboard now sends the displayed attempt token. The daemon records the
human requester, `human_request_stop`, and an ISO 8601 UTC timestamp, then
signals the owned build subprocess tree. Stale tokens are rejected and
duplicate requests retain the original timestamp. Published artifacts remain
available. The decision is recorded in `docs/specs/dev-loop/dev-loop.md`.

The check is falsifiable by requesting a stale token, repeating a request, or
stopping an owned worker while verifying the test runner remains alive.

## Verification

- Three focused stop tests passed, including a real subprocess stop.
- Python compilation and request-delivery and stdout recovery tests passed.
- Four existing dashboard build-state tests still fail on the `x` versus
  `·` separator expectation.
- A live dashboard click has not been verified. Restart the GUI to load its
  updated button. The active shared build was left untouched.
