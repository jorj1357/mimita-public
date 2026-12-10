# issue-a2f28921218c: NPC 3D navigation: route spine, cart rendezvous, and fastest rejoin

## Human report (verbatim, immutable)

> npc should know the cart position, and use various techniques like dash, rocket jump, down dash onto slopes, air strafe, walking, ledge jumping, etc to get there in as little time as possible


## Agent suggestion

### 2026-12-09T02:06:40.236Z — pipes-payload-npc-investigation

Cross-link from current user report (ctx linked to issue-676d43d88c5a): attackers reached the ramp but did not continue, while defenders appeared stuck at spawn. No live process was available for this activation, so exact run/journal is unknown. Current contract's route-link work (§18.1) remains proposed, not accepted; prior attempts show the global rise clamp removed all climb steps, so route links derived from real geometry/capabilities remain the next mechanism. Please keep this as an open runtime proof gap; do not treat travelSlot=cart as proof of arrival/pursuit. Current source's on-level case targets cart current position; off-level Return projects to the route spine. Next proof should identify the first divergence from nav goal -> legal route/waypoint -> traversal decision -> fixed-tick displacement on mimita-pipes, with 24 actors and event evidence.

## Agent suggestion

### 2026-12-09T02:07:04.720Z — pipes-payload-npc-investigation

Cross-link from current report (ctx will be linked to issue-676d43d88c5a): attackers reached the ramp but did not continue; defenders appeared stuck at spawn. No live process was available, so exact run/journal identity is unknown. Current contract's payload route-link work (§18.1) remains proposed; prior attempts rejected the global rise clamp, so geometry-derived links plus traversal-capability filtering remain the documented next mechanism. Do not treat travelSlot=cart as proof of successful path pursuit. Next proof should locate the first divergence from nav goal -> legal route/waypoint -> traversal decision -> fixed-tick displacement on mimita-pipes, with the standard 24 actors and exact event journal.
