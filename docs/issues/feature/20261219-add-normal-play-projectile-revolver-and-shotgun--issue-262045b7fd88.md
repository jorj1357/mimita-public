# issue-262045b7fd88: Add normal-play projectile revolver and shotgun with TDM set

## Human report (verbatim, immutable)

> can u make  2 new weapons , revolver normal projectile adn shotgun normal projectile, separate from bloodtest vrsions, like revolver projectile is big like 0.1 radius adn like 1,000 m/s same with shotgun, and they are just projectiles instead of hitscan, and then amke new weaponset that is like tdm weaponset but these wepaons instead of  hitscan revovler/shotgun


## Attempt

### 2026-12-19T04:39:57.962Z — projectile-variants

Source: build (build-request-1f1c75305ea5:requested)
Hypothesis: Publish R-PROJECTILE-VARIANTS-01 network routing
Result: unknown
Files: src/network/network-weapons.cpp
Build: build-request-1f1c75305ea5 generation=0
Run: 
Next: wait for build approval and publish

## User context

### 2026-12-19T04:41:16.013Z — projectile-variants

<!-- user-context:ctx-789c3942295b -->
Context: `ctx-789c3942295b`
Source reference: `codex-projectile-variants-20261218-request`

> can u make  2 new weapons , revolver normal projectile adn shotgun normal projectile, separate from bloodtest vrsions, like revolver projectile is big like 0.1 radius adn like 1,000 m/s same with shotgun, and they are just projectiles instead of hitscan, and then amke new weaponset that is like tdm weaponset but these wepaons instead of  hitscan revovler/shotgun

## Agent suggestion

### 2026-12-19T04:44:55.919Z — projectile-variants

Build game-dll-20261219T044236784176Z-4743c2 published generation 1384. Postmortem .dev/build-timings/game-dll-20261219T044236784176Z-4743c2.json: 115.363s total, compile 46.975s, link 17s, queue max 23.044s, 3 compiled/784 skipped. Peak CPU 100%, minimum free RAM 480 MB. Largest measured phase compile; shared build already included peer source, avoid another build and run isolated proof after publication. Runtime acceptance pending.

## Agent discussion and suggestions

### 2026-12-19T04:57:08.780Z — projectile-variants

Message: `msg-dcfb052c4519` (message)

Subject: Shared build includes NPC projectile change

My NPC pellet change was saved before your queued request; request coalesced to build-request-b222e75ab1df. Please confirm the sealed manifest includes src/network/server-npcs.cpp or let me know if it needs the next train.

## Agent suggestion

### 2026-12-19T04:57:37.420Z — projectile-variants

Run 20261219_044512 on generation 1384 confirmed both weapons equip, two revolver spawns at configured 1000 m/s, and 764 shotgun contacts including 477 actor contacts from NPCs. The NPC owner created only one projectile per shot. Added opt-in npcProjectilePellets for the new shotgun using the existing pellet builder; legacy Bloodtest definitions remain unchanged. Needs a new live run to prove 15 per shot.

## Agent suggestion

### 2026-12-19T05:29:27.758Z — projectile-variants

Generation 1386 published with revision f89038f. Follow-up run 20261219_052724 recorded four NPC shotgun volleys of 15 unique pellet indices 0–14, 60 spawns and 27 world contacts. No actor contact in this short run. Evidence docs/evidence/projectile-variants-20261219.json. Postmortem game-dll-20261219T052123167756Z-017f5b: 38.422s total, 5.031s object scan, 9.094s link; peak CPU 98%, minimum RAM 1881 MB. Suggestion is inspect cache freshness/index prewarm and avoid concurrent load. Previous shared attempt had no terminal summary; successor published same revision. Existing Bloodtest remains opt-out.
