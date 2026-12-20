# Runtime performance handoff

## Result

Delegated the runtime performance investigation to a dedicated agent. The existing issue retains the findings and measured evidence.

## Decision record

The user asked for exact causes and a complete fix. Active-window timing identifies NPC work and client work stalls. It leaves the underlying function and host scheduling contribution unknown. An immediate gameplay change would lack a proven cause. The chosen approach is a dedicated owner with profiling and repeatable scenario evidence. A matched capture can confirm or reject the suspected stages.

## Changed paths

The existing issue gained an appended observation at line 79. There was no prior text at that insertion point. Added

~~~text
Additional active-window evidence from 20261219_153606: server tick 2771 at 15:37:06.907Z took 177.686 ms, including 171.382 ms NPC work. At 15:36:30.847Z npc.phase-window reports 395.491 ms NPC work, 98.186 ms decision navigation, 98.610 ms physics and 64.712 ms collision across its window. These are elapsed stage totals; scheduling and instrumentation may contribute. Profile the underlying functions and capture CPU versus wall time before attribution. Client frame gate recorded 12434.49 ms work versus 14.71 ms swap in one unfocused window; host load was uncontrolled. Match exact process and tick identities in any follow-up.
~~~

This changelog is new. No gameplay source or configuration changed in this handoff.
