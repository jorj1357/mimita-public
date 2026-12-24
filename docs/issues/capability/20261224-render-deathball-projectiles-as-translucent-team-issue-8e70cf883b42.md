# issue-8e70cf883b42: Render Deathball projectiles as translucent team-colored textured spheres

## Human report (verbatim, immutable)

> freindly deathball is one color, enemy deathball is a different color, and should be 3d objects with textuers like a 3d ball with texure inside + outside so liekan actual sphere but 0.5 alpha so u can see thru it but  enemy is red texture adn friednl is blue texture


## Attempt

### 2026-12-24T02:09:00.447Z — deathball-team-visuals

Source: build (build-request-f57f8aecaff6:requested)
Hypothesis: Implement team-colored translucent textured Deathball spheres
Result: unknown
Files: src/combat/projectile-render.cpp, src/network/multiplayer-projectiles.cpp, config/weapons/deathball/config.json, docs/specs/weapons/projectile/deathball.md
Build: build-request-f57f8aecaff6 generation=0
Run: 
Next: wait for build approval and publish

## Agent suggestion

### 2026-12-24T02:13:08.166Z — deathball-team-visuals

Implementation trace: the existing projectile visual sphere bypassed textures with DebugVis::drawFilledSphere. The renderer now builds a UV sphere mesh, disables face culling for inside/outside visibility, binds colorful2.png, and applies configured 0.5 opacity. Network rendering resolves player owner team through CommunityMatchClient and emits deathball.presentation.resolve once per projectile. Existing NPC projectile packets use ownerPlayerId=0, so NPC team classification remains unresolved and is recorded as a limitation. Runtime visual proof is still pending.

## Attempt

### 2026-12-24T02:13:50.220Z — deathball-team-visuals

Source: build (build-request-f57f8aecaff6:superseded)
Hypothesis: build build-request-f57f8aecaff6 reached superseded
Result: blocked
Build: build-request-f57f8aecaff6 generation=0
Run: 
Next: read the build postmortem and fix the first cause
