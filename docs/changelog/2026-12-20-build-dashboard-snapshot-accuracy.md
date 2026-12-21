# Build dashboard snapshot accuracy

## Decision record

Generation 1417's elapsed clock advanced while recorded compile completions
stopped. The dashboard also extrapolated from wall-clock start timestamps.
Issue-2791810bc8df contains the investigation evidence.

Continuing the clock indefinitely would imply fresh worker reporting. Calling
the worker hung would exceed the evidence. Use worker monotonic durations,
freeze stale snapshots after five seconds and show completion age separately.
The decision is recorded in docs/specs/dev-loop/build-time-observability.md.

The falsifiable check is that a stale snapshot keeps its reported duration,
shows its age, and a fresh snapshot advances the duration. Focused tests pass.

## Evidence

The full dashboard test file retains four pre-existing separator expectation
failures. Generation 1431 was published at the later check. GUI-only reload
could not be verified because the Windows automation runtime was unavailable.
The investigation prompt is in
docs/handoffs/2026-12-20-build-request-investigation-prompt.md.
