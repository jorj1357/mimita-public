# issue-04bce0df0d33: Fun Counter Strike NPCs get stuck instead of reaching objectives

## Human report (verbatim, immutable)

> can u amke it so npcs in fun counter strike mode dont run into corners and instead chase the objective and kill each other no rnning into corners, just behave like how spec  sas


## Triage

### 2026-11-22T01:19:29.279Z — fun-cs-npc-objective

Summary: Trace FCS objective and corner-stuck failures, fix the first incorrect existing owner, then prove with the exact dev-loop runtime.
Owner: fun-cs-npc-objective
Priority: high

## Deferred

### 2026-11-22T01:26:57.606Z — fun-cs-npc-objective

Reason: Duplicate of canonical existing FCS CT corner/objective regression issue-be1adb51b6ac; new user context and exact quote were moved/appended there.
Until: (not set)

## Agent suggestion

### 2026-12-04T03:11:52.182Z — npc-nav-tile-stitch

Root-cause evidence 2026-12-04 (agent npc-nav-tile-stitch): run 20261204_023526, game DLL generation 1017, map dust2cyberiav4, mode funcounterstrike. Objective selection is correct: team.site-choice B, T goal MoveToObjective, objective_known=true. The tiled Recast bake never set borderSize, so its 32 m tiles do not stitch: all 4,108 successful npc.nav.result routes are 8.8 m median / 44.6 m max (one 32 m tile diagonal); T spawn to site A is a 10.6 m 'success' for a 292 m goal. T actors hold at x approx -705 for 120 s and replan 'finished' into the same stub. Fix in progress: tile border (walkableRadius+3), reject DT_PARTIAL_RESULT corridors as non-authoritative, and add a startup npc.navmesh.connectivity canary.
