# Build stop evidence and linker deadline

- Owner: build-stop-observer
- Session: session-2a801a14cce9
- Status: source and focused tests complete, live dashboard activation pending
- Issue: issue-a1ae485b0002

## Decision record

- Problem and evidence: game DLL attempt game-dll-20261223T201749908876Z-109854 reached its 3600-second deadline after 13 compiled and 779 reused translation units. The existing issue reports 1139 seconds of zero sampled linker CPU and I/O. The underlying wait cause is unknown.
- Options considered: restarting the entire daemon could disrupt unrelated work. A phase-duration warning alone would leave the hour-long wait intact. Killing on a warning could interrupt a slow valid link.
- Chosen option: reuse the scoped stop control, persist per-attempt progress and stop context, and independently bound the linker subprocess tree at 600 seconds by default. The relevant decisions are in R-BUILD-EVIDENCE-STOP-01 and R-BUILD-LINK-DEADLINE-01 in the dev-loop specifications.
- Falsifiable check: a stale token cannot stop a new attempt, a stop journal contains matching progress and request context, a sleeping linker substitute times out, and a successful substitute completes normally.
- Rollback: revert the build evidence and linker deadline changes together with their specification entries.

## Validation

Eight focused tests passed, and Python compilation and git diff whitespace checks passed. The running daemon and dashboard were not restarted because a shared build was active. The new dashboard action and journal have not been verified in a live daemon session. The original linker wait cause remains unknown.

