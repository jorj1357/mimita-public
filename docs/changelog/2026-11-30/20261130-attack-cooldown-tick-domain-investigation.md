# Attack cooldown tick-domain investigation

Date: 2026-11-30 (America/New_York)

## Finding

Live run `20261201_021044`, build
`2026-11-30T06:53:14.724296Z:dfe2f9549de1944683a1678755899943c012012ce69eab3044cd96492a01a1e6`:

- Client request 351 fired the rocket launcher at `02:27:01.402Z`; server accepted it at tick 8498 and set `next_allowed_fire_tick=8543`.
- Client request 356 fired at `02:27:04.973Z`; server rejected it at tick 8521 at `02:27:05.023Z`, with 22 cooldown ticks remaining.
- The configured `fire_delay` is 0.75 seconds (45 simulation ticks). About 3.57 seconds of wall time passed while the server advanced 23 ticks, approximately 6.4 ticks/s. At that throughput a 45-tick cooldown takes about 7 seconds of wall time.

This confirms that tick-based cooldowns stretch in wall time when the server falls behind. The event does not prove the request was legal in simulation time. `AttackRequestPacket.clientSimulationTick` is stamped from the rendered server-world tick, so an event queue alone cannot determine whether wall time should expire the cooldown.

The client `pendingAttackRequests` map tracks acknowledgements and retries; the server executes received attack packets immediately and caches results for idempotency. The server loop also caps catch-up and drops tick debt. Queueing can preserve action ordering but cannot restore 60 Hz throughput by itself.

## Changes and evidence

- Added a decision-log entry and open time-domain question to `docs/specs/networking/networking.md`.
- Filed issue `issue-058f36d86d25` with the user's exact report, code-path evidence, live request correlation, and acceptance criteria.
- No C++ code, packet schema, build, or runtime process was changed.

## Open decision

Choose whether weapon cooldown duration remains simulation-time based (the current contract) or should remain fixed in wall-clock time under server overload. This changes multiplayer gameplay fairness and requires a trusted mapping from client action time to server authority before implementation.

Runtime evidence: `logs/2026-12-01/20261201_021044/client-01/events-0001.jsonl` and `logs/2026-12-01/20261201_021044/server-01/events.jsonl`.
