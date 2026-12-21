# Payload NPC navigation in Luau

## R-PAYLOAD-LUAU-NAV-01 — Authored navigation and role policy

Status: draft/gate-1 navigation-role slice proved on generation 1444 (see
`docs/measurements/20261221-payload-luau-nav-summary.md`); broader Payload
combat ownership and human review remain open. It follows R-PAYLOAD-NPC-01,
R-PAYLOAD-NPC-03 and R-NPC-GOAL-01. Native combat mechanics, movement execution,
collision and cart simulation remain authoritative.

The server script observes the current objective and chooses each living NPC's
role and goal. For Payload `objective.get_state()` returns `kind`, `position`,
`attacker_team`, `defender_team`, `distance`, `total_distance`, and a `route`
array of positions and cumulative distances. The route is limited to 256
points; an oversized or invalid route returns nil. Coordinates and distances
use the engine's world units and metres respectively. This is a read-only
snapshot of the authoritative cart state, not a second simulation.

The example Payload policy computes attacker/defender roles in Luau from the
objective and actor team. Attackers choose a deterministic push point inside
the interaction volume; defenders contest the cart from a bounded spacing ring
(no native guard split, no path-guard role). Off-level actors choose the nearest
same-level route entry and a route lookahead toward the cart instead of aiming
at a point below or above them. Goals renew at most once per second with a
two-second lifetime. Native navigation computes the bounded route and shared
movement executes it; collision, actor-actor contact and the cart simulation
remain native.

Script loading is generic: a server process with no `--luau-project` override,
no `MIMITA_LUAU_PROJECT` environment value and no active editor project uses a
WorldProjectStore project whose ID equals the loaded map ID (here
`mimita-pipes`). That project's `working/scripts/*.luau` are the editable
policy source. In-game editing and external edits use the existing live
reload/rollback path. A wrong or missing project never invents a mode-specific
C++ policy.

Script-owned arbitration: while an actor has an accepted script goal (or
movement input), the native Payload role assignment, guard plan, Return latch,
travel-slot override and Payload home-press may not choose or alter that
actor's navigation target. Native payload role/return events are omitted for
the owned actor and one `npc.policy-owned` edge record proves the arbitration.
When the script goal expires or is cleared, native policy may resume only after
emitting `npc.policy-released`; there is no silent fallback. Non-Payload modes
and unowned actors retain their existing behavior.

Good events are `luau.world.npc_goal` with per-actor `decision_id`,
`source_hash` and optional script-authored `label`, `npc.goal-changed` with
matching decision/hash/position, and `npc.goal.outcome` (reached, expired,
superseded, cleared, preempted). `npc.policy-owned` records the first tick the
native Payload policy is suppressed for that actor. A live edit must change the
next eligible role/destination for the same living NPC and the same actor ID.
A syntax error must leave the previous revision active. Bad evidence includes a
native role/travel-slot/return decision for a script-owned actor, a native
home-press changing its script target, repeated rejected requests, a decision
using a rejected hash, or an off-level NPC remaining under the cart without
route progress.

Acceptance for this slice: a pinned `mimita-pipes` Payload run with the
standard roster records (1) attacker and defender goals with distinct
script-authored labels/destinations and script hashes; (2) the same actor ID
keeps its policy after a valid external or in-game edit, the next decision uses
the new hash, and invalid syntax preserves the last valid hash; (3) no
`npc.payload-role` or `payload.npc-return` or `npc.policy-owned`-suppressed
native decision acts for an owned actor after ownership starts; (4) the journal
joins script hash, actor ID, decision ID, native acceptance and actual
position/progress; (5) a deliberately wrong role policy (for example every
attacker sent away from the cart) fails the relevant assertion and the
restored policy passes. Compare position and goal traces across multiple
levels on `mimita-pipes`. This slice does not establish full Payload combat or
objective ownership.

## Decision log

2026-12-20 — Use a read-only objective snapshot and existing bounded goal
requests so authors can change navigation without rebuilding. Keep shared
physics and navigation native. This avoids duplicating the cart simulation or
requiring behavior presets. User request and issue `issue-676d43d88c5a`.

2026-12-21 — Make Payload load a world-project script bound by map ID rather
than a hardcoded mode branch; suppress native Payload role/return/home-press
policy for actors with an active script goal and prove live edit on the same
living actor before migrating combat and the remaining parent domains. User
request and issue `issue-676d43d88c5a`.
