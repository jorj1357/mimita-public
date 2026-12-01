# Attack action tick-domain decision

Date: 2026-12-01 (UTC)

## Finding

The user confirmed that weapon cooldowns should expire in simulation time and
suggested a persistent 60 Hz client tick with server-side queuing. The live
failure in run `20261201_021044` showed the server accepted request 351 at tick
8498 and rejected request 356 at tick 8521, 3.57 seconds later in wall time,
with 22 cooldown ticks remaining. The server advanced 23 ticks during that
interval, so the 45-tick (`0.75 s`) cooldown stretched to several seconds.

## Changes

- Updated `docs/specs/networking/networking.md`: cooldowns remain simulation-time
  based; an attack queue preserves unique action ordering and does not restore
  server throughput. Recorded the user's candidate persistent client clock,
  kept it distinct from the server snapshot tick used for lag compensation, and
  documented the remaining choice: validate cooldown against client action
  ticks or authoritative world ticks when those clocks diverge.
- Added the clarification and the exact unresolved behavior choice to issue
  `issue-058f36d86d25`.
- No gameplay source or packet schema was changed. No build or runtime trial was
  started. Implementation is pending the tick-domain choice because it changes
  when a shot becomes legal.

## Evidence

- Run: `20261201_021044`; build:
  `2026-11-30T06:53:14.724296Z:dfe2f9549de1944683a1678755899943c012012ce69eab3044cd96492a01a1e6`.
- Client journal: `logs/2026-12-01/20261201_021044/client-01/events-0001.jsonl`.
- Server journal: `logs/2026-12-01/20261201_021044/server-01/events.jsonl`.
- Decision context: `ctx-68391de4cf18`.
