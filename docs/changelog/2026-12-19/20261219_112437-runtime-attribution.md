# Runtime performance attribution

## Decision record

The reported stalls have measured phase costs but no verified CPU stack. A bounded WPR capture was refused by the installed disk guard. Changing gameplay from elapsed times alone risks altering behavior without removing the cause. We recorded the narrower owner evidence and left the performance issue open. A matched CPU capture and repeat scenario can falsify the suspected attribution.

## Changes

The evidence report received a source clarification and owner-level timing notes. The issue received matching discussion entries. No gameplay source changed.

### docs/evidence/tdm-runtime-performance-20261219.md

No prior text at the insertion points. Added sections `## Source clarification` and `## Additional owner-level capture`. The exact added text follows.

~~~text
## Source clarification

`src/npc/npc.cpp:3386` records `decision_nav_ms` as an elapsed prefix of the decision block before the dash/cover divide. It includes surrounding decision work and cannot be attributed exclusively to navigation. `src/npc/npc.cpp:4396–4404` obtains collision timing from the shared physics stage and measures the entire physics update, so collision is nested in physics. The reported values cannot be summed as independent costs. `src/network/server-npcs.cpp:4712` emits the reconciled phase window. Exact function-level attribution requires more evidence.

## Additional owner-level capture

Control run 20261219_162155 emitted `npc.nav.plan-cost` for actor 200008 at 16:22:24.842 UTC with recast_ms=14.334, local_plan_ms=1.3171 and total_ms=15.6511. A startup event for actor 1004 at 16:22:00.806 UTC reported recast_ms=1567.0646. This startup outlier precedes active play. The event is rate limited and only emits when the plan exceeds 5 ms. The timings use elapsed wall time and may include scheduling delays.

The installed WPR capture refused because C: had 4.87 GiB free against its 8 GiB minimum. No stack trace was produced. Inspect query/build substage timings and matched CPU samples before attributing a specific function. The control completed with failed timing and pose assertions.

~~~

## Validation

Control run 20261219_162155 completed with failed timing and pose assertions. WPR refused at 4.87 GiB free against an 8 GiB threshold. The run stopped through the scenario runner. No build or gameplay fix was attempted.
