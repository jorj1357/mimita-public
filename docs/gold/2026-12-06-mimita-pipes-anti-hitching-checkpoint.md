# MiMITA Pipes anti-hitching performance checkpoint — 2026-12-06

## Purpose and status

Preserve the user's report that the current MiMITA Pipes experience feels much
smoother and has little or no noticeable hitching. Treat that experience as a
valuable human-accepted checkpoint to protect while performance work continues.

**Status: human-reported improvement; exact cause and clean-run proof are not
established.** This record reconstructs the observable work, requests, commits,
changelogs, and runtime evidence. It does not reproduce private chain-of-thought.
It must not be cited as proof that GPU/CPU threading caused the improvement or
that the current commit sustains 240 FPS or 60 Hz.

## The checkpoint to preserve

User report (2026-12-06): the hitching on MiMITA Pipes “seems much better and
not present,” and the current commit has “good performance” even though it is
not 240 FPS. The user asked to preserve this as a very good performance
checkpoint and to document what agents and prior changelogs did.

Keep these separate outcomes:

- **Human feel:** the user reports the Pipes scene feels smooth, with hitching
  effectively absent in the observed play session. This is important acceptance
  evidence, but that exact session is not currently pinned to a run/build.
- **Measured frame rate:** the user's report does not claim 240 FPS. The
  performance specification's client target remains every rendered frame at or
  below 4.167 ms in a controlled window.
- **Server cadence:** the current checkout's recent performance program still
  treats stable 60 Hz as open work. A smoother-feeling client does not establish
  that the server is holding 60 Hz.

Do not discard or replace the user-approved feel checkpoint when testing later
changes. Reproduce it first with the same map, mode, camera, player/NPC workload,
hardware state, and launch conditions; then compare the next build against it.

## Observable work and decision timeline

This is a source-linked chronology of external requests and work records, not a
claim about any agent's private reasoning.

1. **Earlier baseline:** the performance program master handoff records the
   real Payload 24-NPC run `20261205_235042` at roughly 10.5 ms client p50
   (about 95 FPS), all frames over the 4.167 ms target, and server median near
   48 Hz. The prior baseline/audit work documents much worse tails in heavier
   workloads. See
   [`docs/handoffs/2026-12-06-performance-program-master.md`](../handoffs/2026-12-06-performance-program-master.md)
   and [`docs/regressions/performance/perf-240-60-code-audit-REG-2026-12-01.md`](../regressions/performance/perf-240-60-code-audit-REG-2026-12-01.md).
2. **Make hitches observable:** the Phase 0 work added real draw/triangle
   counters, CPU/page-fault/Swap fields, `client.frame.hitch`, and a frame gate.
   Its changelog documents runs `20261206_011856` and `20261206_014524` on
   `dust2cyberiav4`; those runs still reported hitch events and missed the frame
   target. This work made later comparisons more trustworthy; it did not itself
   claim a hitch fix. See
   [`20261206_0101-phase0-evidence-instrumentation.md`](../changelog/2026-12-06/20261206_0101-phase0-evidence-instrumentation.md).
3. **Try a bounded render reduction:** the same changelog records the combined
   body-mesh outline change, published as game DLL generation 1059. The
   `mimita-pipes` automated run drew only 5 of 24 NPCs, so the author correctly
   left matched-scene FPS and visual proof pending. It cannot be credited as
   the demonstrated cause of the user's improvement.
4. **Plan broader work distribution:** the performance work-distribution
   changelog and specs describe GPU throughput work, CPU workers, and keeping
   authoritative state/order on its owner thread. The handoff says these later
   phases were planned, not completed. In particular, the spec says a
   render-submit thread requires a measured A/B; it is not evidence that such a
   thread was added. See
   [`20261206_0044-performance-work-distribution-specs.md`](../changelog/2026-12-06/20261206_0044-performance-work-distribution-specs.md),
   [`magic-wand-computational-architecture.md`](../specs/performance/magic-wand-computational-architecture.md),
   and [`2026-12-06-performance-work-distribution-handoff.md`](../handoffs/2026-12-06-performance-work-distribution-handoff.md).
5. **Separate client and server work:** the Dec. 6 master handoff assigns
   client rendering/hitch investigation, NPC/server 60 Hz work, and evidence
   infrastructure to separate owners. The user's current report is that the
   game now feels much smoother on Pipes. That report should be retained as a
   positive manual checkpoint while those distinct tracks continue.
6. **Inspect the current Git checkpoint:** `HEAD` is
   `3f73dd6f2cd66568c8627c0e46a86a2fe88794b1` (`better fps on mimita pipes map
   after pc restart but still not 60hz consistent`). Comparing it to parent
   `00d73157` shows configuration and documentation changes, with no
   `src/` performance implementation change in that commit. The commit message
   is useful context, not proof that its diff caused the improved feel.
   Earlier code changes are present in the shared history/tree; no single one
   is isolated by the available matched evidence.

## Pinned evidence and limits

| Run | What is pinned | Result | How to interpret it |
|---|---|---|---|
| `20261206_141602` | `mimita-pipes`, Payload startup NPC mode; client/server; build ID `2026-12-06T01:10:15.187977Z:b0129739...`; client PID 16300; client journal `logs/2026-12-06/20261206_141602/client-01/events.jsonl` | Gate window: 201 frames; 145 over budget; p50 4.613 ms; p95 6.974 ms; max 10.243 ms; `hitch_count=2` | This is a promising lower-frame-time sample relative to the earlier ~10.5 ms p50 baseline, but it is not a matched before/after experiment. Hitch logging is rate-limited, so event count is not the count of all perceptible spikes. It does not meet 240 FPS. |
| `20261206_170635` | `mimita-pipes`, Payload server profile labeled 1 client + 23 NPCs; client/server; build ID `2026-12-06T14:16:35.666221Z:904e74fb...`; source generation 28; client PID 29064; client journal `logs/2026-12-06/20261206_170635/client-01/events.jsonl` | Latest inspected gate: 79/79 frames over 4.167 ms; p50 12.332 ms; p95 17.377 ms; max 21.074 ms; `hitch_count=76`. Its adjacent `performance.fps` event says `npcs_active=0`. | This is a counterexample to a broad claim that every recorded Pipes run is hitch-free. The zero active-NPC telemetry also means this client sample does not prove the intended 24-actor rendered workload. It is not the user's unpinned session. |

`python devscripts/evidence-watch.py list --json` returned no discoverable
checkout processes during this review. Therefore the user's exact current
play-session identity, commit, camera, frame samples, and server tick window
could not be tied to the manual observation.

## What likely helped, and what remains unknown

**Established facts**

- The workstream improved instrumentation so frame misses, Swap time, CPU time,
  page faults, draw counts, and rate-limited hitch records could be inspected.
- A combined outline rendering path was changed and published, but the cited
  automated Pipes run did not draw a representative fraction of the NPCs.
- The performance architecture now specifies possible GPU/CPU work separation;
  the handoff marks later implementation phases as planned.
- A recorded Pipes client window exists with a p50 near 4.6 ms, but it is not a
  matched comparison and still has many frames above the 240 FPS budget.
- A later recorded Pipes run has high frame times and numerous hitch events.

**Plausible hypotheses, not verified causes**

- Restarting the PC may have changed background load, memory pressure, driver
  or device state, or other conditions. There is no controlled before/after
  measurement that isolates restart as the cause.
- One or more accumulated render, content, NPC, or runtime changes may have
  reduced the stalls in the user's session. Available runs do not isolate which
  change or combination did so.
- A GPU/CPU/thread split may help specific workloads, but the referenced
  changelog records this as architecture/planned work. Do not state that it
  caused the present checkpoint without code provenance and runtime evidence.

## Preserve and verify next

1. Keep this user-approved Pipes feel as a regression checkpoint. Avoid
   unmeasured performance changes that would overwrite the current runnable
   artifact or its evidence.
2. At the next user-observed smooth session, pin run ID, exact executable/build
   ID and DLL generation, map/mode, camera, client/server PIDs, active and drawn
   NPC counts, hardware/display state, duration, and journal paths.
3. Save a durable `measure-events.py` report with p50/p95/p99/p99.99/max,
   frames over 4.167 ms, hitch count/rate-limited event details, server tick
   distribution, and resource pressure. Record the user's visual/feel
   acceptance separately from these metrics.
4. Re-run the identical scenario on a later candidate and compare the two
   pinned windows. If attributing benefit to a code change, identify the exact
   changed owner and show its runtime evidence; if attributing benefit to
   threads or GPU work, show the corresponding implementation and measured
   per-thread/GPU A/B.
5. Continue to report 240 FPS and server 60 Hz as unmet until their own
   specification gates pass. Smoother feel is still a meaningful improvement
   and should be preserved independently of those targets.

## Related records

- [`docs/specs/performance/performance.md`](../specs/performance/performance.md)
- [`docs/specs/performance/server-tick-budget.md`](../specs/performance/server-tick-budget.md)
- [`docs/gold/2026-11-16-honest-frame-accounting-and-perf-overlay.md`](2026-11-16-honest-frame-accounting-and-perf-overlay.md)
- [`docs/issues/bug/20261120-juggernaut-67-npc-runtime-misses-60-hz-and-240-f-issue-8bfc1ca56222.md`](../issues/bug/20261120-juggernaut-67-npc-runtime-misses-60-hz-and-240-f-issue-8bfc1ca56222.md)
