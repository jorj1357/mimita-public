# Networking cooldown and hit rejection specification update

## Scope

Updated the networking, contact authority, visible hit volumes, and Juggernaut
Horde specifications. No gameplay source, packet implementation, build, or
runtime was changed or started in this pass.

## Contract recorded

- Distinguish persistent 60 Hz client action time from the rendered server-world
  tick used for rewind and from packet receive/process time.
- A weapon whose validated action cooldown elapsed remains pending in a bounded,
  idempotent queue until an authoritative simulation opportunity. For the
  0.75-second example, 45 client action ticks versus 15 server ticks means the
  shot is ready; it does not mean the server has simulated 45 world ticks.
- Preserve request identity and order, emit pending and one terminal outcome,
  and never turn server backlog alone into a cooldown rejection. Queue limits,
  history age, per-tick budget, retry wire behavior, and protocol compatibility
  are explicit review gates before implementation.
- Correlate predicted hits, server validation, and rollback by request, weapon,
  target generation, action/view ticks, pose, and first failed gate. A cooldown
  result cannot be reported as geometric `HIT MISS`.
- Added the live Juggernaut Horde LMG case to the mode regression contract.
  Juggernaut aim/FOV live editing and shooting rockets out of the air remain
  separate follow-up scope after networking spec alignment.

## Evidence and limits

Read-only live run `20261201_021044`, build
`2026-11-30T06:53:14.724296Z:dfe2f9549de1944683a1678755899943c012012ce69eab3044cd96492a01a1e6`.
Client request 586 claimed NPC 200074; server explicitly logged a cooldown
reject and the client presented `HIT REJECTED`. The recorded client tick is
per-update, not the fixed 60 Hz action tick, so this run does not establish
whether that particular request was already cooldown-legal. A separate `HIT
MISS` for NPC 200010 has no correlated request/result in the inspected evidence
and remains unclassified. The specs require adding the missing correlation
before attributing either event to a specific defect.

No runtime proof or performance result is claimed. The 60 Hz server remains a
separate throughput goal; preserving legal input during overload does not make
an overloaded server simulate faster.
