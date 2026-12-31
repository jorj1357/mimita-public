# Investigate creator Play Test spawn displacement

- Session work-982877b62598
- Owner spawn-diagnosis
- Status investigated

## Findings

Run 20261231_191530 selected spawn_player in the tdm-luau Play Test.
The deleted inherited points were absent from the selected candidate list.
The authored position [0, 0, 96.801] was ground-snapped to [0, 0, -17.053].
The client received velocity [40, 0, 0] from the enabled spawn velocity configuration.

## Evidence

Client journal logs/2026-12-31/20261231_191530/client-01/events.jsonl
Events spawn.server-selected and client.actor.spawn_packet_applied.
Findings recorded on issue-515f95e451e1, context ctx-1d4a40088b6c.

## Scope

No source, configuration or live project changes. A targeted policy decision
and isolated runtime verification remain necessary before changing spawn impulse
behavior for creator TDM.
