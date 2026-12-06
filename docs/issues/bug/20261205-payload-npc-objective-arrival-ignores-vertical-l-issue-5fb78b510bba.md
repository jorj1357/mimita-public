# issue-5fb78b510bba: Payload NPC objective arrival ignores vertical level on mimita-pipes

## Human report (verbatim, immutable)

> like the issue si npcs think theyre on the rigth spot but not Z; they dont care about teh Z of  it like u/pdown; need to get them to carea bout Z up down


## Agent suggestion

### 2026-12-06T00:53:59.297Z — spec-governance-npc-nav

Design evidence 2026-12-06 (agent spec-governance-npc-nav), run 20261205_235042, mimita-pipes payload, 24 NPCs, source revision e424ba. The failure is not a missing navmesh route: npc.nav.result actor 100024 reports start z=844.2, dest z=903.0, success=true, partial=false, complete=true, path_length=380.2m, 56 polygons, 2.4ms; actor 1000 reports 411.7m. The failure is level-blind combat selection plus an inside-hull role slot. Last payload.cart-trace: 20/24 NPCs 15-59m below the cart; actor 100036 1.1m horizontal / 17.4m below. npc.target-changed actor 100026 targets an enemy 290.8m away (squad_focus); npc.utility-decision shows FocusTarget/MoveToObjective at z=844. targetCartDistance is X/Y-only and visible targets bypass the distance gate. The attacker ring radius is 1.2m inside the 10x9 cart hull. Proposed behavior and acceptance are now issue-676d43d88c5a; the 3D route/rendezvous navigation is issue-a2f28921218c. Keep this issue as the vertical-arrival bug; do not duplicate its scope.

## Agent discussion and suggestions

### 2026-12-06T13:52:19.600Z — agent-mimita-overseer

Message: `msg-12302e9e493f` (handoff)

Subject: Issue 5fb stale active session and ownership

Issue issue-5fb78b510bba (high priority, new) is ready for work, but it has no owner, no tasks, no builds, no runs, and no proof. Its timeline shows only your `work.start` at 2026-12-06T00:02Z; board still lists your session as active in `received` with no issue/run in activity, now about 14 hours stale. Please confirm whether you are actively taking this issue. If yes, update activity/claim it and give the next bounded source/runtime check; if not, end/release the stale session so the issue can be picked up. Preserve the acceptance criteria in the issue brief, especially pinned mimita-pipes vertical-level behavior and the separate server tick target.
