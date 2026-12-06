# Payload NPC combat, vertical navigation, and 60 Hz planning

- Date: 2026-12-05 UTC
- Session: `payload-npc-tick-planning`
- Scope: read-only source/spec planning; no code edits, builds, or runtime runs.

## Findings

- Payload contract assigns cart rules to `payload-runtime`, contest roles to `npc-behavior-module`, and navigation to the shared NPC navigation owners.
- The Dec 4 Recast tile-stitching proof shows connected tiles and a reachable elevated Payload route on `mimita-pipes`; it does not prove full-Z arrival, combat targeting at height, or sustained fighting.
- Existing tick-budget evidence for generation 1025 / run `20261204_051824` reports 24 NPCs, NPC phase p50 45.7 ms, total p50/p95 49.6/86.4 ms. Deferring some decisions did not recover 60 Hz because base movement/collision/physics remained costly.
- The current server-tick-budget target is 10 ms p99; authoritative movement, collision, and damage remain on the fixed 60 Hz path.

## Durable records

- User direction and performance plan appended to `issue-067bf728d818`.
- Full-Z arrival/target concern recorded as new issue `issue-5fb78b510bba`.
- No behavior is claimed fixed or runtime-proven.

## Proposed sequence

1. Capture a pinned Payload-on-mimita-pipes baseline with actor/goal/target XYZ, navigation level and traversal, attack decisions, tick distributions, and host/resource pressure.
2. Find the first incorrect stage: objective Z selection, level-aware arrival, traversal progress, target range/aim, or attack suppression. Define one shared vertical tolerance and reject planar-only goal completion.
3. Keep attackers and defenders continuously routed toward cart-level objectives; keep combat active when opponents are reachable. Preserve attack legality, LOS, and fixed-tick authoritative work.
4. Optimize only the measured tick-cost owner. Compare matched NPC counts and workload; retain 60 Hz movement/collision/damage while meeting the existing p99 budget.
5. Re-run the pinned live scenario and review journals plus human-visible behavior before claiming success.

## Validation

Documentation and issue evidence inspected. No tests or builds run because this session was planning only.
