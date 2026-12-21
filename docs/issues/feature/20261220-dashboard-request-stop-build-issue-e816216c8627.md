# issue-e816216c8627: Dashboard request stop build

## Human report (verbatim, immutable)

> can u add a button in the gui that sas request stop build  so that if i press it  it will request a stop  and that was the reason like huamn request stop at iso 8601 time


## Agent suggestion

### 2026-12-20T21:21:33.645Z — gui-request-stop-build

Implemented attempt-scoped stop request and dashboard button. Controller tests cover stale tokens, duplicate requests, UTC timestamp and a real owned subprocess stop. Live dashboard click remains unverified; restart GUI to load changes. Existing dashboard build-state suite has four pre-existing separator expectation failures.
