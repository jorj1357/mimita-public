# Live evidence discovery fallback

## Decision record

Problem and evidence: Native discovery returned no checkout processes while
the dev-loop state and client/server journals continued updating.

Options considered: Treating empty discovery as no game running loses evidence.
Using saved state without a freshness check risks reporting a stopped run.
An authenticated daemon status request with a recent-state fallback was chosen
to preserve access across process visibility boundaries.

Decision: Follow the discovery contract in
`docs/specs/dev-loop/live-evidence-observer.md`. Label recent saved state as
unverified for process liveness and report discovery failures.

Falsifiable check: With native discovery unavailable, a fresh state identifies
the journal and a stale state is rejected. A failed endpoint must be reported.

## Evidence

`python devscripts/evidence-watch.py list --json` returned client PID 20380
and server PID 5920 from recent state with fresh journal events. The endpoint
could not be verified from this shell. A stale-state rejection check passed.
Journal suffix reads are bounded. No game processes were controlled.
