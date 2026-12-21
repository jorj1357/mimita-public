# Build completion age

## Decision record

Problem and evidence: Generation 1417's heartbeat advanced while its last
recorded compile completion stayed at 17:00:19Z. The phase clock alone could
give the impression that compilation was advancing.

Options considered: Freezing the phase clock would hide real wall time.
Declaring the worker hung from missing completions would overstate the evidence.
Show completion age alongside the existing clocks instead.

Decision: The dashboard warns after 120 seconds without a recorded compile
completion. The specification and decision log are in
docs/specs/dev-loop/build-time-observability.md. See issue-7d3dcfd7433b.

Falsifiable check: A fresh heartbeat with an old compile completion shows the
warning, and a recent completion clears it.

## Evidence

The focused dashboard regression passed. The full dashboard test file has four
existing separator expectation failures involving `x` and `·`. The running
dashboard has not been restarted during the active build. The cause of the
missing completion records remains unverified.
