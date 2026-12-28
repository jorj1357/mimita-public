# Dashboard coordination CPU profiling

## Changes

- `devscripts/agent_coord.py` now aggregates dashboard unread counts in four
  SQL queries. Per-agent inbox counting remains unchanged.
- `devscripts/quality/test_agent_coord.py` checks mixed receipts and broadcasts
  against the original per-agent counts.
- `docs/specs/dev-loop/agent-coordination.md` records the behavior and decision.

## Evidence

Dashboard PID 28528 used 7.59% of the 12-logical-CPU host over 5.06 seconds.
An 8-second py-spy profile placed 793 of 830 active samples in
`CoordStore._unread_count`. The profile is in
`.dev/profilers/dashboard-28528-20261228-1800.txt`.

The live database contained 1,175 agents, 8,272 messages and about 2.28 million
receipts. The aggregate took 2.23 seconds of thread CPU in a read-only probe.
Five-agent comparison returned 8,744 for both methods. The full original
comparison was stopped to avoid prolonged resource pressure. Two focused tests
passed. The running GUI still needs a restart and a fresh CPU sample.

## Decision record

Problem and evidence: The dashboard counted unread messages once per registered
agent, repeatedly scanning a large message table. The live profile identified
this as the dominant active stack.

Alternatives considered

- Remove unread counts. This loses useful dashboard information.
- Slow polling alone. Each snapshot would still perform thousands of queries.

Chosen option: Aggregate the same counts with a bounded number of SQL queries.

Why this option: It preserves the displayed count and receipt semantics while
eliminating the per-agent query loop.

Falsifiable check: Mixed direct messages, broadcasts and receipts must produce
the same total as the sum of individual counts. A new live profile should no
longer show the per-agent loop.

Behavior contract: [R-COORD-SNAPSHOT-UNREAD-01](../../specs/dev-loop/agent-coordination.md#r-coord-snapshot-unread-01--aggregate-dashboard-unread-counts).
