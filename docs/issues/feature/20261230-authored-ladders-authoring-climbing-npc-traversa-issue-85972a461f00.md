# issue-85972a461f00: Authored ladders: authoring, climbing, NPC traversal and replication

## Human report (verbatim, immutable)

> A part can be any shape, block, wedge, corner wedge, ladder, cone, sphere, etc


## Assignment

### 2026-12-31T03:34:00.476Z — game-constraints

Owner: game-constraints

## Attempt

### 2026-12-31T03:35:00.153Z — game-constraints

Source: build (build-request-282e8e0afed9:requested)
Hypothesis: ladder authoring slice
Result: unknown
Files: src/mapeditor/map-editor.cpp, src/editor/creative-authoring.cpp
Build: build-request-282e8e0afed9 generation=0
Run: 
Next: wait for build approval and publish

## Attempt

### 2026-12-31T03:38:47.485Z — game-constraints

Source: build (build-request-25fdffae4f56:requested)
Hypothesis: ladder authoring fix after run 20261231_033714
Result: unknown
Files: src/mapeditor/map-editor.cpp
Build: build-request-25fdffae4f56 generation=0
Run: 
Next: wait for build approval and publish

## Research finding (implementation)

### 2026-12-31T03:42:12.128Z — game-constraints

Finding: `finding-28a4cd4d93bf` (verified)

Ladder authoring first slice: ladder shape accepted by MapEditor createAuthoredBlock/world.create/shape cycle; Add Object Create Ladder creates deterministic ladder1 anchored true collision false; save/reopen preserve shape and non-solid volume. Scenario authored_ladder_authoring_v1 run 20261231_034032 gen1736 PASS 9/9; screenshots 517-authored_ladder_editor.png/1071-authored_ladder_reopen.png; evidence docs/evidence/authored-ladders/20261231_034032-authoring-slice.md. Runtime climb/NPC/network remain open.

Data: {
  "assertions": "9/9",
  "generation": 1736,
  "path": "docs/evidence/authored-ladders/20261231_034032-authoring-slice.md",
  "run_id": "20261231_034032"
}

## Attempt

### 2026-12-31T03:42:12.139Z — game-constraints

Source: proof
Hypothesis: Ladder authored block shape with anchored non-solid volume persists and appears through real Add Object and editor.request
Result: pass
Files: src/mapeditor/map-editor.cpp, src/editor/creative-authoring.cpp, docs/specs/movement/ladders.md, devscripts/scenarios/authored_ladder_authoring_v1.json, docs/evidence/authored-ladders/20261231_034032-authoring-slice.md
Build: build-request-25fdffae4f56 generation=1736
Run: 20261231_034032
Evidence: docs/evidence/authored-ladders/20261231_034032-authoring-slice.md
Next: Implement shared player ladder attach/climb/detach in movement kernel, then replication and NPC capability
Lesson: MapEditor uniqueId is random for blocks; deterministic ladder id loop and effective anchored flag were needed for stable editing/proof.

## User context

### 2026-12-31T03:43:16.279Z — opencode

<!-- user-context:ctx-41d29fd14434 -->
Context: `ctx-41d29fd14434`
Source reference: `ses_d363eccdeffebBw5jxUQ0TaUWl:msg_2ca31df8a001TwP4IfEj91lSPh`

```text
Continue issue-85972a461f00. Implement actual ladder climbing using the shared movement system. Play-test climbing, top/bottom exits, jumping off and removing the ladder mid-climb. Verify two-client replication and NPC ladder navigation. Capture screenshots and tick events. Fix failures and rerun, then continue the existing roadmap.
```

## Assignment

### 2026-12-31T03:44:13.138Z — game-constraints

Owner: game-constraints v2

## Attempt

### 2026-12-31T03:52:23.597Z — game-constraints

Source: build (build-request-d65b71e278db:requested)
Hypothesis: ladder shared movement runtime
Result: unknown
Files: src/physics/movement/movement-types.h, src/physics/movement/player-movement-state.h, src/physics/movement/movement-conversion.cpp, src/physics/movement/movement-step.cpp, src/physics/physics-mini.cpp, src/network/server-players.cpp
Build: build-request-d65b71e278db generation=0
Run: 
Next: wait for build approval and publish

## Attempt

### 2026-12-31T04:07:03.545Z — game-constraints

Source: build (build-request-be2eee6f36e5:requested)
Hypothesis: ladder face offset fix after run 20261231_040355
Result: unknown
Files: src/physics/movement/movement-step.cpp
Build: build-request-be2eee6f36e5 generation=0
Run: 
Next: wait for build approval and publish

## Attempt

### 2026-12-31T04:11:36.313Z — game-constraints

Source: build (build-request-4708c1b9bbd6:requested)
Hypothesis: ladder feet-height fix after run 20261231_040840
Result: unknown
Files: src/physics/movement/movement-step.cpp
Build: build-request-4708c1b9bbd6 generation=0
Run: 
Next: wait for build approval and publish

## Attempt

### 2026-12-31T04:21:29.505Z — game-constraints

Source: build (build-request-c7b167326334:requested)
Hypothesis: ladder attachment reconciliation stability fix after run 20261231_041905
Result: unknown
Files: src/physics/movement/movement-step.cpp
Build: build-request-c7b167326334 generation=0
Run: 
Next: wait for build approval and publish

## Attempt

### 2026-12-31T04:44:59.807Z — game-constraints

Source: build (build-request-30668eb27431:requested)
Hypothesis: two-client ladder replication evidence
Result: unknown
Files: src/main-systems.cpp
Build: build-request-30668eb27431 generation=0
Run: 
Next: wait for build approval and publish

## Attempt

### 2026-12-31T04:46:54.274Z — game-constraints

Source: build (build-request-20a946ddf055:requested)
Hypothesis: two-client ladder replication evidence
Result: unknown
Files: src/main-systems.cpp
Build: build-request-20a946ddf055 generation=0
Run: 
Next: wait for build approval and publish

## Attempt

### 2026-12-31T04:59:23.841Z — game-constraints

Source: build (build-request-590acdf13e48:requested)
Hypothesis: ladder relative input axes fix for two-client proof
Result: unknown
Files: src/physics/movement/movement-step.cpp
Build: build-request-590acdf13e48 generation=0
Run: 
Next: wait for build approval and publish

## Agent suggestion

### 2026-12-31T05:17:16.958Z — game-constraints

Ladder shared player runtime + two-client proof complete on generation 1743 (DLL ad7f20d62df5fde31faee4c2e9331712a1dc9ef1c8d827d45c19cd51a11ca42a). Play Test run 20261231_051347 authored_ladder_climb_v1 PASS 12/12 (attach/climb/top/bottom/removal reason removed, screenshot 3763-authored_ladder_climb_mid.png); run 20261231_051421 authored_ladder_jump_v1 PASS 6/6 (jump_off, screenshot 1777-authored_ladder_jump_mid.png). Two-client isolated run 20261231_051107 on map fixture authored_ladder_mp_proof: server ladder.climb 4.0 m/s detach top tick 1894; client-01 matched server climb 16 ticks max diff 0.0m; client-02 remote-player samples rose z 2.356 to 10.028m over 11 climb samples, median 3.998 m/s, max horizontal deviation 0.0701m, residual vs server interpolation <=0.266m. Evidence docs/evidence/authored-ladders/20261231_051107-runtime-and-two-client.md and measure json. Spec docs/specs/movement/ladders.md updated. Open: NPC ladder capability/routing + unsupported route rejection, mid-climb join/explicit ladder wire state, teleport stale attach, top re-grab cooldown, human visual acceptance.

## Attempt

### 2026-12-31T05:32:37.492Z — game-constraints

Source: build (build-request-3c3288f77eb4:requested)
Hypothesis: NPC ladder capability/routing and top-exit landing
Result: unknown
Files: src/npc/npc-surface.h,src/npc/npc-surface.cpp,src/npc/npc-navigation-settings.h,src/npc/npc-navigation-settings.cpp,src/npc/npc-traversal.h,src/npc/npc-traversal.cpp,src/npc/npc-navigator.cpp,src/npc/npc.cpp,src/physics/movement/movement-step.cpp,src/terminal/player-commands.cpp,config/actor-presets/counter_strike.json
Build: build-request-3c3288f77eb4 generation=0
Run: 
Next: wait for build approval and publish

## Attempt

### 2026-12-31T05:35:40.757Z — game-constraints

Source: build (build-request-8bd62e2dc686:requested)
Hypothesis: NPC ladder routing retry after include fix
Result: unknown
Files: src/terminal/player-commands.cpp,src/npc/npc-surface.h,src/npc/npc-surface.cpp,src/npc/npc-navigation-settings.h,src/npc/npc-navigation-settings.cpp,src/npc/npc-traversal.h,src/npc/npc-traversal.cpp,src/npc/npc-navigator.cpp,src/npc/npc.cpp,src/physics/movement/movement-step.cpp,config/actor-presets/counter_strike.json
Build: build-request-8bd62e2dc686 generation=0
Run: 
Next: wait for build approval and publish

## Attempt

### 2026-12-31T05:44:34.918Z — game-constraints

Source: build (build-request-c8884439b763:requested)
Hypothesis: fix unsupported ladder NPC diagnostic
Result: unknown
Files: src/npc/npc-navigator.cpp
Build: build-request-c8884439b763 generation=0
Run: 
Next: wait for build approval and publish

## Attempt

### 2026-12-31T05:59:25.248Z — game-constraints

Source: build (build-request-9bc140599919:requested)
Hypothesis: stabilize NPC ladder climb input
Result: unknown
Files: src/npc/npc.cpp
Build: build-request-9bc140599919 generation=0
Run: 
Next: wait for build approval and publish

## Agent suggestion

### 2026-12-31T06:16:16.132Z — game-constraints

Final ladder proof completed on generation 1747 (DLL 1dd40c6974c5fa40c5d4a3335132af3aa4d4d2cbd7c1e6010ae5c6bd97cfc37e, build-request-9bc140599919). Play Test: climb/exit/removal run 20261231_060200 PASS 12/12 (project game_authoring_ladder_climb_q); jump-off run 20261231_060254 PASS 6/6 (game_authoring_ladder_jump_d); NPC ladder run 20261231_060108 PASS 13/13 (game_authoring_ladder_npc_g) with counter_strike NPC ladder.npc.route -> attach -> climb 3.97 m/s -> detach top -> goal reached [11.98,-8.14,7.31], and bloodtest_npc unsupported role ladder.npc.unsupported capability_disabled with no attach/climb. Two-client isolated run 20261231_061029 gen1747: server attach tick1246, climb 4.0 m/s, detach top tick1365; client-01 18 matched ticks 0.0m diff; client-02 remote samples mean 3.978 / median 4.007 m/s, max horizontal dev 0.1131m, max residual 0.437m. Evidence docs/evidence/authored-ladders/20261231_060108-final-ladders-proof.md + 20261231_061029-two-client-measure.json; spec docs/specs/movement/ladders.md updated to IMPLEMENTED. Remaining limitations: explicit ladder wire state/mid-climb join, top re-grab on platform-less top, editor listen-server remote join, human visual acceptance. Harness late-join mode.active gate filed as issue-705b38d434ac.

## Agent suggestion

### 2026-12-31T07:42:10.888Z — game-authoring

Generation 1750 evidence: authored_ladder_top_reattach_v1 Play Test run 20261231_071542 PASS 6/6 (attach count 1, no reattach while holding forward at top, ladder.detach(top), fresh wrong_side attach_rejected tick 774 at [6.2513,0.5708,2.31], returned, no crash; screenshot 1695-ladder_top_exit.png). Late-join two-client run 20261231_072103 errors=[]: server attach tick 176, detach top tick 1075; client-02 joined mid-climb tick 657 ladder.client.attach joined_mid_climb=true serial=1 hash=1903695930 z=18.6544 velocity_z=4.0; remote samples attached z22.559/z24.617 then detached z37.768; ladder.client.detach tick 1309 reason top; screenshot 225-ladder_late_join_client02.png. Evidence doc docs/evidence/authored-ladders/20261231_072103-top-reattach-and-late-join.md. Human visual acceptance not claimed.

## Agent suggestion

### 2026-12-31T08:04:59.083Z — game-authoring

Final generation 1752 (EXE 2026-12-31T07-40-12.041170Z, DLL SHA 34616635...): ladder top scenario run 20261231_080316 PASS 6/6; late-join two-client run 20261231_080347 errors=[] server attach tick172 detach top tick1071, client-02 ladder.client.attach joined_mid_climb=true tick654 serial1 hash1903695930 z19.037, remote samples attached z23.004/z25.106 then detached z29.669, ladder.client.detach tick1300 top, 0 reliable session mismatches both clients, screenshot 225-ladder_late_join_client02.png. Evidence doc docs/evidence/authored-ladders/20261231_072103-top-reattach-and-late-join.md. Human visual acceptance not claimed.
