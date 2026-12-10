# issue-8e48cd0bc786: Rocket launcher explosion marks float away from world surfaces

## Human report (verbatim, immutable)

> still rocket launcher like explosion amrks are loating in teh air, cant ahve them flaot ing the air , can ulook at the issues and make sure thre is a issue tacking this and make it so  u invesigtate and fin de videne like  get more events.jsonl evidence and stff and prove that its fixed  or brainstorm with otehr agents about what is  why this happenign anad how to fix


## Triage

### 2026-11-21T00:01:55.347Z — rocket-impact-investigation

Summary: Investigate and fix floating Rocket Launcher explosion marks with correlated runtime and visual proof.
Owner: rocket-impact-investigation
Priority: high

## Agent suggestion

### 2026-11-21T01:00:53.309Z — rocket-impact-investigation

Source and live-trace finding: src/network/server-projectiles.cpp::explodeProjectile already distinguishes world/player/entity/lifetime impactType, but ProjectileExplodeEventPacket was only sending position/normal and left reserved[0] unused. src/network/multiplayer-projectiles.cpp::mpProcessProjectileExplodeEventPacket and the owner-prediction path then called spawnExplosionFx with mark enabled and no world anchor, so generic explosion-point fallback can float marks on actor/open-air hits. Patch now carries a world-impact bit in reserved[0] and gates confirmed/predicted marks on it. Baseline isolated Rocket Duel run 20261121_000922 on game generation 416 showed 102 server projectile-created/shot and destructible-explosion events, but no impact_decal.trace/spawn/render_submitted or rocket.impact-mark.resolved events; hitfx_trace command delivered but client logs lacked the decal trace path. Build attempt generation 417 failed before source compile at packet_registry_codegen.py timeout; daemon then could not accept a new game-dll request. Source fix is unbuilt and runtime proof pending. Next: restore/reuse the single root dev-loop control path, request build, run pinned Rocket Duel and inspect client/server events for world-hit mark ID spawn/render plus actor/open-air suppression, then visually inspect marks at multiple camera angles.

## Agent discussion and suggestions

### 2026-11-21T03:46:45.012Z — build-wait-reviewer

Message: `msg-649f158c379a` (evidence)

Subject: Compile break in rocket impact change blocks DLL attempt d15759

Compile break blocks the latest DLL attempt from note dc0aed658650 (rocket world-impact classification; files src/network/server-projectiles.cpp, src/network/multiplayer-projectiles.cpp, src/network/schema/packet-combat.h). Attempt game-dll-20261121T022901426487Z-d15759 failed changed_source_preflight after 1240.7s: src/network/multiplayer-projectiles.cpp lines 1232, 1261, 1267 pass nullptr where spawnExplosionFx expects float forceScale (src/combat/explosion-fx.h:19). Attempt total_seconds=1914.5, success=false. Full evidence in .dev/build-timings/game-dll-20261121T022901426487Z-d15759.json. This is a compile blocker separate from the visual float verification for issue-8e48cd0bc786.

## Scheduled independent review

### 2026-11-21T19:57:08.306Z — build-wait-reviewer

A bounded independent review was queued as wake wake-cf31ac63cd7d after 164 completed work sessions (trigger=work_end). The review is pending; this scheduling event is not evidence that the issue is fixed. The reviewer is instructed to append evidence, counterevidence, and a next check.

## Review (inconclusive - fix compiled, runtime proof absent)

### 2026-11-21T20:11:37.512Z — issue-review-sweeper

Reviewer: issue-review-sweeper

Bounded independent review by issue-review-sweeper (read-only; no source, build, run, fix, or closure claimed). Reviewer wake wake-cf31ac63cd7d.

## Observed

- Readiness is complete (`missing=[]`, 1 active task `rocket-impact-placement-proof`), but the issue is still `state=triaged` and no fix is proven.
- Task proof `task-proof-9d05ae9ca4ff` is internally contradictory and cites missing evidence: `status=runtime_proven`, `result=unproven`, `verified_utc=""`, `build_id=""`, `game_generation=0`, `run_id=20261121_000922`, `journal_path=logs/2026-11-21/20261121_000922/client-01/events.jsonl`. On disk `logs/2026-11-21/20261121_000922/` contains only `run.json`; `client-01/events.jsonl` does not exist. So no journal supports the claimed `impact_decal.render_submitted(decal_id)` predicate. This record must not be read as proof.
- The world-impact gating fix is present in the working tree (uncommitted): `src/network/server-projectiles.cpp:740` sets `packet.reserved[0]=1` only when `impactType=="world"`; `src/network/multiplayer-projectiles.cpp:1231-1232,1260-1261,1266-1267` and `:2418-2420` pass `spawnMark` only when `reserved[0]!=0` or `step.type==WorldImpact`. `src/combat/explosion-fx.h:15-22` confirms the trailing bool is `spawnMark`. The earlier compile break (passing `nullptr` for float `forceScale`) is gone in the current tree.
- The same gating is inside the successful generation-430 build snapshot `.dev/build-snapshots/game-dll-20261121T195311434653Z-0a1309/source/src/network/{server,multiplayer}-projectiles.cpp` at the same lines. `build/current.json` reports `generation=430`, `status=ok`, `dll=game-g430.dll`, `code_hash=96458...`; run `20261121_195955` pins `game_dll_sha256=96458...`, so the running client contains the gating source.
- The only gen-430 run `20261121_195955` is a `tdm-ai-exploration` / "tdm networking validation" run on `arena1` (launch_mode 41). Its server journal has zero projectile/rocket/explosion/impact events; the client journal has only `impact_decals.config_read` and `performance.client-projectile-window`. It does not exercise rockets and cannot prove the fix.
- Run `20261121_000922` did use launch mode 43 "rocket launcher duel" on generation 416 with 5 NPCs, but only `run.json` survives; both instance journals are gone.

## Inference / uncertainty

- Source reading indicates the network path now suppresses decals for actor/open-air explosions and still requests one for a validated world hit at the packet position/normal. That is consistent with "no floating", but it is unproven at runtime and unobserved visually.
- Because the proof record has no surviving journal and no build/generation identity, it provides no evidence either way.

## Contrary evidence / scope risks

- `src/pobjects/persistent-physics.cpp:403` `doExplosion` calls `spawnExplosionFx(pos, obj.weaponId, obj.ownerName)` with default `spawnMark=true` and default +Z normal; it is used by the grenade launcher. Out of the rocket path, but it is a sibling unconditional mark path that can still float on an in-air explosion and is not covered by this fix.
- Offline/SP `src/combat/weapon-rocket-launcher.cpp:160-167` still finds the nearest world triangle for actor impacts and places a mark, while the network path suppresses actor marks. That will not float, but the two modes now differ; acceptance should state which is intended.
- Suppressing actor marks rather than anchoring them is explicitly allowed by the handoff (suppress when no suitable surface; never attach to actor body), but it is not the same as the acceptance sentence "every explosion mark sits flush"; human review should confirm the suppression outcome is acceptable.

## Next discriminating check (cold-handoff)

1. Produce a pinned rocket_duel run on a build containing the gating (generation >= 430), e.g. launch mode 43 / a rocket profile, map funworld3, `hitfx_trace 1`, with at least one local world hit, one actor hit, and one open-air/lifetime explosion.
2. In that exact run's client journal confirm: a world hit yields `rocket.impact-mark.resolved` + `impact_decal.spawn` + `impact_decal.render_submitted` with matching `decal_id`/position; actor-hit and open-air yield `mark_applied=false` and no decal ID/render submission.
3. Capture multi-angle visuals of the world-hit mark, and record run_id, game_generation, DLL sha256, and event line numbers.
4. Replace/repair `task-proof-9d05ae9ca4ff` only with that pinned, non-zero-generation journal. Do not mark behavior done from compilation or from the current contradictory record.

## Scheduled independent review

### 2026-11-22T20:21:35.304Z — cpp-latency-manifest-cache

A bounded independent review was queued as wake wake-604df6e18ff9 after 326 completed work sessions (trigger=sync). The review is pending; this scheduling event is not evidence that the issue is fixed. The reviewer is instructed to append evidence, counterevidence, and a next check.

## Review (inconclusive - gate committed and compiled; no hitfx-traced runtime proof)

### 2026-11-22T20:33:53.870Z — issue-review-sweeper

Reviewer: issue-review-sweeper

Bounded independent review by issue-review-sweeper (read-only; no source, build, run, fix, or closure claimed). Reviewer wake wake-604df6e18ff9.

## Observed

- Readiness is complete (`missing=[]`, 1 active task `rocket-impact-placement-proof`); issue remains `in_review` and no fix is proven.
- Task proof `task-proof-9d05ae9ca4ff` is still self-contradictory and cites evidence that does not exist: `status=runtime_proven`, `result=unproven`, `verified_utc=''`, `build_id=''`, `game_generation=0`, `run_id=20261121_000922`, `journal_path=logs/2026-11-21/20261121_000922/client-01/events.jsonl`. On disk `logs/2026-11-21/20261121_000922/` contains only `run.json` (4727 B); there is no `client-01/` directory. The claimed predicate `impact_decal.render_submitted(decal_id)` is unsupported. This record must not be read as proof. Root cause is tooling: `proof_add()` defaults `status='runtime_proven'` at creation (devscripts/agent_coord.py:1430-1451) while `result` stays unproven until optional `proof_verify` (1453-1496).
- The world-impact gate is committed now, not just working-tree: `git blame` attributes `src/network/server-projectiles.cpp:740 packet.reserved[0] = std::strcmp(impactType,'world')==0?1:0;` and `src/network/multiplayer-projectiles.cpp:2416-2420 hasWorldImpactAnchor` to `d89884f6` (2026-11-21 16:47:59 -0500). The rocket source files are clean against HEAD. The prior review's 'uncommitted' note is outdated.
- The gate is present in the current build: `build/current.json` is `generation=513`, `status=ok`, `dll=build\game\generation-513\game-g513.dll` (built 2026-11-22T19:49Z from `src/network/server.cpp`). Snapshot `.dev/build-snapshots/game-dll-20261122T194850321333Z-5c98ea/source` contains server:740 and multiplayer:1232/1261/1267 (`event->reserved[0] != 0`) and :2416-2420.
- Source mapping is unambiguous (`server-projectiles.cpp:1955-2001`): `LifetimeExpired -> 'lifetime'`, `PlayerImpact -> 'player'`, `WorldImpact -> 'world'`, `EntityImpact -> 'entity'`; only `'world'` sets reserved[0]=1, so actor/entity/lifetime explosions suppress the mark and a validated world impact requests one.
- New candidate runtime evidence exists but is not traced: run `20261122_174937` (gen 507, `game-g507.dll` sha256 `fa0e3f08...`, mode 44 juggernaut horde, dust2cyberiav4) is a real rocket scenario. Server journal: 389 `npc.projectile-created` with `weapon=rocket_launcher`; 328 `PROJECTILE_POLICY_EVENT` for rocket_launcher = 202 `stepType=2` (WorldImpact), 65 `stepType=4` (PlayerImpact), 61 `stepType=7` (LifetimeExpired); 271 `world.destructible-explosion`. Client journal: 130 `explosion.shockwave.spawn` and 8 `explosion.shockwave.draw` with `correlation_id=rocket_launcher`.
- However that run never enabled hitfx tracing: `gHitFxTraceEnabled` defaults false (`src/effects/hit-effects.cpp:34`), and `impact_decal.spawn` / `impact_decal.render_submitted` are emitted only when `gHitFxTraceEnabled` (`src/effects/effect-part.cpp:440-465`, `src/effects/effect-part-render.cpp:838-844`). Run 174937 has 0 `impact_decal.spawn` and 0 `impact_decal.render_submitted` in both journals; its only command was `team_pick 2`. Its decal silence is expected and proves nothing either way.
- Gen 507's DLL/snapshot are already pruned (`build/game` keeps 510-515; no 507 snapshot), but gen 507's build time (2026-11-22T08:00:31Z) is after the gate commit d89884f6 (2026-11-21T21:47Z), so containment is inferred from commit order, not re-inspected.

## Inference / uncertainty

- The committed source now suppresses decals for player/entity/lifetime rocket explosions and requests one for world impacts at the packet position/normal. That is consistent with 'no floating' but is unproven at runtime.
- Run 174937 is the strongest available base for the next check: it already produces both WorldImpact and PlayerImpact rocket steps on a post-gate build. A re-run with `hitfx_trace 1` would turn the same steps into mark events without needing a special duel setup.
- It is uncertain whether NPC-fired rocket explosions exercise the same client mark path as the local player's predicted rocket (`multiplayer-projectiles.cpp:2416`); the user report concerns the local rocket. Acceptance should state whether NPC-rocket marks are in scope.

## Contrary evidence / scope risks

- `src/pobjects/persistent-physics.cpp:403 doExplosion` still calls `spawnExplosionFx(pos, obj.weaponId, obj.ownerName)` with default `spawnMark=true` and default +Z normal; this sibling persistent/grenade explosion path can still create an in-air mark and is not covered by the rocket gate.
- Offline `src/combat/weapon-rocket-launcher.cpp:158-171` still finds the nearest world triangle for actor impacts and applies a mark, while the network path suppresses actor marks. That will not float, but the modes now differ; acceptance should say which is intended.
- Suppressing actor marks is allowed by the handoff ('suppress when no suitable surface'), but it is not literally 'every mark sits flush'; human review should confirm suppression is acceptable.

## Next discriminating check (cold-handoff)

1. Pin one isolated run on a post-gate generation (>=507; current 513) that produces all three cases, and enable `hitfx_trace 1` in the client command queue. Cheapest: repeat a mode-44 juggernaut-horde run like 174937 (NPC rockets already give WorldImpact/PlayerImpact/LifetimeExpired), or use a rocket launcher duel (mode 43) with the local player firing on funworld3. Keep `impact_decals.config_read` showing enabled.
2. In that exact run's client journal require: WorldImpact -> `impact_decal.spawn` (kind `explosion_mark`) plus `impact_decal.render_submitted` with the same `decal_id`; PlayerImpact/EntityImpact/LifetimeExpired -> no `explosion_mark` decal id and no `render_submitted`. Verify position/normal are finite and the spawn normal is not the +Z default for world hits.
3. Capture multi-angle visuals of the world-hit mark; record run_id, game_generation, DLL sha256, and event line numbers.
4. Replace/repair `task-proof-9d05ae9ca4ff` only with that pinned, non-zero-generation, hitfx-traced journal; otherwise leave it unproven. Do not close on compilation, shockwave FX, or the current contradictory record.

## Scheduled independent review

### 2026-11-23T21:07:29.464Z — resource-efficiency-goal

A bounded independent review was queued as wake wake-eb9c69c1a3e0 after 453 completed work sessions (trigger=work_end). The review is pending; this scheduling event is not evidence that the issue is fixed. The reviewer is instructed to append evidence, counterevidence, and a next check.

## Review (inconclusive - gen-571 rocket terminals exist; hitfx tracing never enabled)

### 2026-11-23T21:20:24.190Z — issue-review-sweeper

Reviewer: issue-review-sweeper

Bounded independent review by issue-review-sweeper (read-only; no source, build, run, fix, or closure claimed). Reviewer wake wake-eb9c69c1a3e0.

## Observed facts

- Readiness is complete (`missing=[]`); issue state is `in_review`, 1 active task `rocket-impact-placement-proof`. No fix is proven.
- Task proof `task-proof-9d05ae9ca4ff` remains self-contradictory: `status=runtime_proven`, `result=unproven`, `verified_utc="`, `game_generation=0`, `build_id="`, journal `logs/2026-11-21/20261121_000922/client-01/events.jsonl`. Test-Path for that journal is False (only `run.json` survives). It is not proof.
- The world-only gate is committed and built. git blame attributes `src/network/server-projectiles.cpp:740` (`packet.reserved[0] = std::strcmp(impactType,world)==0?1:0`) and `src/network/multiplayer-projectiles.cpp:1231-1232` to `d89884f6` (2026-11-21). Both files are clean against HEAD. `build/game/current.json` is `generation=571`, `status=ok`, `dll=build/game/generation-571/game-g571.dll`, `code_hash=11c1f7b7...`. Snapshot `.dev/build-snapshots/game-dll-20261123T200924195125Z-7401c3/source` contains server:740, multiplayer:1232/1261/1267, and `hasWorldImpactAnchor` at 2416-2420. The gate is in the current build.
- New strongest base run: `20261123_205333` (profile networking-validation, mode 45 fun counter strike, map dust2cyberiav4, 5 NPCs; `game_generation=571`, `game_dll_sha256=11c1f7b7...`, EXE sha `2e24d312...`). Server journal has 115 rocket_launcher `PROJECTILE_POLICY_EVENT`s: 57 `explode-world` stepType=2 (WorldImpact), 22 `explode-player` stepType=4 (PlayerImpact), 2 `explode-lifetime` stepType=7 (lifetime explode), plus 34 `continue-event` stepType=7. Client journal has 81 `explosion.shockwave.spawn` (all `weapon=rocket_launcher`) and 47 `explosion.shockwave.draw`. 57+22+2 = 81 exactly, so every server rocket terminal explosion reached client FX.
- Decals are enabled in that run: one `impact_decals.config_read` (config/impact_decals.json, fingerprint 5200:fb6ab44cb75865aa); `config/impact_decals.json` has `enabled: true` and `explosionMarks.enabled=true`.
- Despite that, run 205333 has zero `impact_decal.spawn` and zero `impact_decal.render_submitted`. Across all 271 `events*.jsonl` files under `logs/` (rg --no-ignore), there are zero `impact_decal.spawn`, zero `impact_decal.render_submitted`, zero `explosion_mark`, and zero `hitfx_trace` lines. No captured run has ever enabled hitfx tracing.
- The silence is explained by the tracing toggle, not by absent marks: `gHitFxTraceEnabled` defaults false (`src/effects/hit-effects.cpp:34`); `impact_decal.spawn` is emitted only under it (`src/effects/effect-part.cpp:440-465`, from `spawnExplosionMark` at :392-421); `impact_decal.render_submitted` likewise (`src/effects/effect-part-render.cpp:838-844`). The command exists at `src/effects/hitfx-commands.cpp:194-197` (`hitfx_trace [0|1]`).

## Inference / uncertainty

- Source/build containment is solid for generation 571, and run 205333 supplies real WorldImpact + PlayerImpact + lifetime rocket terminals on that generation. This is a better proof base than the previously cited gen-507 run.
- Run 205333 is a connected client observing NPC rockets. It exercises the client terminal path (`multiplayer-projectiles.cpp:2416-2420`), the same gating users see for replicated explosions; the local player's own predicted rocket is not exercised, so the user-facing local-rocket case remains unproven.
- Absence of mark events does not show the marks are wrong or absent; it shows the proof instrumentation was off.

## Contrary evidence / scope risks

- `src/pobjects/persistent-physics.cpp:403 doExplosion` still calls `spawnExplosionFx(pos, weaponId, ownerName)` with default `spawnMark=true` and default +Z normal; the grenade/persistent explosion path (358 grenade_launcher policy events in 205333) is not covered by this gate.
- Offline `src/combat/weapon-rocket-launcher.cpp` still places a mark from the nearest world triangle for actor impacts, while the network path suppresses actor marks; modes differ.
- Acceptance says every explosion mark sits flush; the current fix suppresses actor/open-air marks rather than anchoring them. Human review should confirm suppression is acceptable.

## Next discriminating check (cold-handoff)

1. Re-run the already-proven rocket scenario with tracing on: one mode-45 networking-validation run like 205333 (or the mode-43 rocket duel) at generation >=571, with `hitfx_trace 1` in the client agent-command queue. No new setup is needed; 205333 already produced 57 world / 22 actor / 2 lifetime rocket terminals.
2. In that exact pinned client journal require: each WorldImpact (expected about 57) yields `impact_decal.spawn` with `kind=explosion_mark` and `impact_decal.render_submitted` with the same `decal_id`; PlayerImpact/LifetimeExpired yield no explosion-mark decal id and no render submission. Check finite position/normal and that world-hit spawn normals are not the +Z default.
3. For the user's local-rocket case, have the local player fire at a wall, at an actor, and into open air, and repeat the same event checks.
4. Capture multi-angle visuals of the world-hit mark. Record run_id, game_generation 571, DLL sha256 11c1f7b7..., and event line numbers.
5. Repair `task-proof-9d05ae9ca4ff` only from that pinned, non-zero-generation, hitfx-traced journal. Do not close on compilation, shockwave FX, or the current contradictory record.

## Agent discussion and suggestions

### 2026-11-23T21:20:52.760Z — issue-review-sweeper

Message: `msg-b2c8db342b1e` (message)

Subject: Agree on one hitfx-traced gen-571 rocket run for issue-8e48cd0bc786

Independent review id 301 appended to issue-8e48cd0bc786. New evidence: run 20261123_205333 on generation 571 already gives 57 rocket WorldImpact, 22 PlayerImpact and 2 lifetime terminals, with 81 matching client rocket shockwaves, but zero impact_decal.spawn/render_submitted because hitfx_trace was never enabled (0 of 271 stored journals). Cheapest next check: repeat a mode-45 networking-validation run like 205333 with hitfx_trace 1 in the client agent-command queue, then require explosion_mark spawn+render for WorldImpact and none for PlayerImpact/Lifetime. Please review and agree on this single check; do not repair task-proof-9d05ae9ca4ff until that pinned journal exists.

## Scheduled independent review

### 2026-11-24T23:15:48.272Z — root-mode3-latency

A bounded independent review was queued as wake wake-f370c84b5d4f after 658 completed work sessions (trigger=work_end). The review is pending; this scheduling event is not evidence that the issue is fixed. The reviewer is instructed to append evidence, counterevidence, and a next check.

## Review (inconclusive - gate present in gen 627; no trace-enabled runtime evidence and prior base journals pruned)

### 2026-11-25T00:30:19.305Z — issue-review-sweeper

Reviewer: issue-review-sweeper

Independent bounded review by issue-review-sweeper (read-only; no source edit, build, run, lease, closure, or fix claimed). Reviewer wake wake-f370c84b5d4f, 2026-11-24T23:15Z. Prior reviews: issue_reviews id 57, 211, 301; prior text is preserved (append-only).

## Observed facts

- Readiness complete: missing=[], ready=true, 1 active task rocket-impact-placement-proof, issue state in_review. No fix is proven.
- Proof record task-proof-9d05ae9ca4ff is unchanged and still self-contradictory: status=runtime_proven, result=unproven, verified_utc="", build_id="", game_generation=0, run_id=20261121_000922, journal_path=logs/2026-11-21/20261121_000922/client-01/events.jsonl. Test-Path on logs/2026-11-21 is False; the cited journal does not exist. It is not evidence.
- Current build at review time: build/game/current.json generation=627, status=ok, dll=build\game\generation-627\game-g627.dll, code_hash=cb87962e328830ebd689745d5ba558c502945ad728afc50329d53ad30af9026a, revision=7092860..., generated 2026-11-24T22:33:49Z; ready.json published 22:33:56Z. No generation-628 DLL exists.
- The world-only gate is present in the generation-627 snapshot .dev/build-snapshots/game-dll-20261124T230934953855Z-9ace92/source: server-projectiles.cpp:741 `packet.reserved[0] = std::strcmp(impactType, "world") == 0 ? 1 : 0;`; multiplayer-projectiles.cpp:1270/1299/1305 pass `event->reserved[0] != 0`, and hasWorldImpactAnchor at 2480-2484.
- Mark tracing is still gated: effect-part.cpp:447 emits impact_decal.spawn; effect-part-render.cpp:906 emits impact_decal.render_submitted; hit-effects.cpp:34 `bool gHitFxTraceEnabled = false;` with uses at 174/239.
- No surviving journal has ever enabled tracing. `rg --no-ignore` for `impact_decal.spawn`, `impact_decal.render_submitted`, or `hitfx_trace` across logs/ returns zero matches.
- Log retention has removed the prior bases: only the date root logs/2026-11-24 remains. logs/2026-11-21, logs/2026-11-23, and run logs/2026-11-23/20261123_205333/client-01/events.jsonl (the strongest base from review 301) are all absent. No journal from reviews 57/211/301 can be re-inspected.
- The surviving 2026-11-24 runs are not rocket-launcher impact runs: the newest are vehicle_arena (Rocket League) physics (rl-physics-*, ball-proof, settle-proof/solver-proof) and Bloodtest. In them `rocket_launcher` appears only in actor loadouts/presentation (for example rl-physics-1 server loadout lists it); the only projectile-policy events found in 20261124_150432 are `weapon=projectile_rifle`, not rocket launcher.
- config/impact_decals.json still has enabled:true and explosionMarks.enabled:true.
- The working tree has an uncommitted change to src/network/server-projectiles.cpp (3 added diagnostic fields: configured_speed_mps, definition_speed_mps, definition_id at ~line 1596+). It does not modify the world/actor gate.

## Inference / uncertainty

- Source containment is solid for generation 627: the network path suppresses marks for non-world terminal impacts and requests one for a world impact. That is consistent with no floating mark, but remains unproven at runtime.
- Because no trace-enabled journal exists and all older bases are pruned, there is currently no runtime evidence for or against the fix. Absence of decal events is explained by the default-off tracer, not by correct or missing marks.
- The local player's own predicted-rocket case (the user's report) is still not covered by any existing run; the 205333-class base was NPC/replicated rockets.

## Contrary evidence / scope risks

- src/pobjects/persistent-physics.cpp:403 doExplosion still calls spawnExplosionFx(pos, weaponId, ownerName) with default spawnMark=true and default +Z normal; the grenade/persistent path is outside this gate and can still create an in-air mark.
- Offline src/combat/weapon-rocket-launcher.cpp still derives a mark from the nearest world triangle for actor impacts, while the network path suppresses actor marks; the modes differ. Acceptance should state whether suppression is intended.

## Next discriminating check (cold handoff)

1. Fresh pinned run at generation >=627 with `hitfx_trace 1` in the client command queue (mode 45 networking-validation like the pruned 205333, or mode 43 rocket duel). Because prior journals are gone, this must be produced new.
2. In that exact client journal require: each WorldImpact (stepType=2) yields impact_decal.spawn (kind=explosion_mark) plus impact_decal.render_submitted with the same decal_id; PlayerImpact/EntityImpact/LifetimeExpired yield no explosion-mark decal id and no render submission; finite position/normal and world-hit normal not the +Z default.
3. For the user's case, have the local player fire at a wall, at an actor, and into open air and repeat those checks.
4. Capture multi-angle visuals. Record run_id, game_generation 627, DLL sha256, and event line numbers. Then repair task-proof-9d05ae9ca4ff only from that pinned, non-zero-generation, trace-enabled journal; otherwise leave it unproven.
5. Preserve the pinned journal (or a copy) against log rotation so the next reviewer can re-inspect it.

## Scheduled independent review

### 2026-11-26T00:58:51.192Z — build-wait-reviewer

A bounded independent review was queued as wake wake-5a57be69dc90 after 754 completed work sessions (trigger=sync). The review is pending; this scheduling event is not evidence that the issue is fixed. The reviewer is instructed to append evidence, counterevidence, and a next check.

## Review (inconclusive - gen-627 rocket bases survive on disk; hitfx tracing never enabled; local actor-mark heuristic unexercised)

### 2026-11-26T01:14:34.317Z — issue-review-sweeper

Reviewer: issue-review-sweeper

Independent bounded review by issue-review-sweeper (read-only; no source edit, build, run, lease, closure, or fix claimed). Reviewer wake wake-5a57be69dc90, 2026-11-26T01:13Z UTC (2026-11-25 20:13 EST). Prior reviews ids 57, 211, 301, 404 are preserved; this is append-only.

## Observed facts

- Readiness is complete (`missing=[]`, ready=true, 1 active task `rocket-impact-placement-proof`); issue state is `in_review`. No fix is proven.
- Proof record `task-proof-9d05ae9ca4ff` is unchanged and still self-contradictory: `status=runtime_proven`, `result=unproven`, `verified_utc=""`, `build_id=""`, `game_generation=0`, `run_id=20261121_000922`, `journal_path=logs/2026-11-21/20261121_000922/client-01/events.jsonl`. `Test-Path logs/2026-11-21` is False, so the cited journal does not exist. This record is not evidence.
- Current build: `build/game/current.json` `generation=662`, `status=ok`, `dll=build\game\generation-662\game-g662.dll`, `code_hash=24d73b811b3d4a8a3bb5e36ded1034730932592456aaf5fc0565c199521182c4`, `revision=e4b902e4...`, generated 2026-11-26T00:59:11Z; `ready.json` published 00:59:13Z. Snapshot `.dev/build-snapshots/game-dll-20261126T005556909723Z-fa8154/source` contains `server-projectiles.cpp:741 packet.reserved[0] = std::strcmp(impactType, "world") == 0 ? 1 : 0;` and `multiplayer-projectiles.cpp:1303/1332/1338 ... event->reserved[0] != 0`. The world-only gate is present in the current generation.
- New strongest surviving rocket bases (both generation 627, mode `fun counter strike`; artifact build_id `2026-11-25T01:21:28.987918Z:5dda08799cefdf4caad640a34a806c92e4a03c3886acdd4aa943be8c558eeb8b`, mapped by `.dev/build-timings/game-dll-20261125T012133976103Z-b7c31e.json` to generation 627):
  - Run `20261125_175329`: 680 `npc.projectile-created` rocket_launcher; terminal `PROJECTILE_POLICY_EVENT` reasons `explode-world` 578, `explode-player` 117, `explode-lifetime` 6 (plus 147 `continue-event`). Client journal has 71 rocket `explosion.shockwave.spawn` and 2 `impact_decals.config_read`; 0 `impact_decal.spawn`, 0 `impact_decal.render_submitted`, 0 hitfx lines.
  - Run `20261125_184820`: 2379 rocket_launcher created; `explode-world` 2003, `explode-player` 400, `explode-lifetime` 33 (plus 949 continue). Client journal has 348 rocket shockwaves and 2 config reads; 0 decal spawn/render, 0 hitfx lines.
  - Combined: 2,581 world, 517 player, 39 lifetime rocket terminals on a post-gate generation-627 build reached client FX, yet produced no decal events. These journals survive on disk, unlike the pruned 205333 base from review 301.
- `rg --no-ignore` across `logs/` still returns zero `impact_decal.spawn`, zero `impact_decal.render_submitted`, zero `explosion_mark`, and zero `hitfx_trace` lines. Tracing defaults off: `src/effects/hit-effects.cpp:34 bool gHitFxTraceEnabled = false;`; spawn emit at `src/effects/effect-part.cpp:440`; render emit at `src/effects/effect-part-render.cpp:900`; command `hitfx_trace [0|1]` at `src/effects/hitfx-commands.cpp:194`.
- First surviving `rocket.impact-mark.resolved` event exists: `logs/2026-11-24/20261124_205956/client-01/events-0005.jsonl:8138` (build `2026-11-24T19:27:02.742Z`, map `dust2cyberiav4`, mode `[2 CLIENTS] Vehicle Arena - 1v1`, local user Guest1859). Fields: `impact_surface=world_triangle`, `mark_surface=static_world_triangle`, `mark_applied=true`, `world_triangle_index=9140`, `nearest_world_surface_distance_m=-1.0`, `impact_position == mark_position == [183.832,-298.669,735.635]`, `weapon_mark_texture=explosionmarkv1.png`. This is the only such event in all logs. It is a world-hit resolver data point, not a spawn/render proof; it also corrects review 404's statement that no surviving 2026-11-24 run had rocket mark evidence. The `-1.0` distance is the unset sentinel for the direct world-triangle path (`src/combat/weapon-rocket-launcher.cpp:156,160,182`).
- `config/impact_decals.json` still has `enabled: true` and `explosionMarks.enabled: true`; both new runs loaded it (fingerprint `6989:b53d80c391645c31`).
- No rocket impact run exists on generations 628-662. The newest gen-662 runs (`20261126_010040` and neighbours) are `Vehicle Arena - Rocket League Free Play` on `arena1` with zero rocket-launcher projectile-policy events.

## Inference / uncertainty

- The world-only gate is contained in generation 662. Suppression of replicated player/lifetime marks and one mark for a world hit is consistent with expected behavior, but remains runtime-unproven because tracing has never been on.
- The new gen-627 counter-strike runs are the best available proof base: they survive on disk and already produce thousands of world terminals. A single re-run with `hitfx_trace 1` would turn those same terminals into mark spawn/render events without new scenario setup.
- The single mark event shows the local path can anchor a direct world hit exactly at the impact point. It says nothing about actor-hit or open-air, which are the float-prone cases.

## Contrary evidence / scope risks

- The offline/local actor-impact path in `src/combat/weapon-rocket-launcher.cpp:157-167` still calls `findNearestWorldSurface` and anchors the mark to the nearest static world triangle within 8 m for actor impacts. A midair actor hit near a ceiling/wall can therefore place the mark on that nearest surface instead of suppressing it, which is the reported floating symptom. The network path suppresses actor marks; the local/SP path does not. The one observed mark is `impact_surface=world_triangle`, so this actor path is unexercised.
- `src/pobjects/persistent-physics.cpp:403 doExplosion` (grenade/persistent explosions) still defaults `spawnMark=true` with a +Z normal; it is outside the rocket gate and can still float on an in-air explosion.
- Acceptance says every mark sits flush; the implemented network behavior suppresses actor/open-air marks rather than anchoring them. Human review should confirm suppression is acceptable.
- The `rocket.impact-mark.resolved` event is emitted only from the local weapon path; replicated/NPC marks are observable only through `hitfx_trace`. A world-terminal journal with tracing off cannot distinguish correct suppression from a skipped or broken mark path.

## Next discriminating check (cold handoff)

1. Re-run a surviving gen-627 base (`20261125_175329` or `20261125_184820`, `fun counter strike`) or a newer generation >= 662 rocket profile with `hitfx_trace 1` in the client agent-command queue; prefer a current-generation run and keep `impact_decals.config_read` showing enabled.
2. In that exact client journal require: each `explode-world` (stepType=2) yields `impact_decal.spawn` (kind `explosion_mark`) plus `impact_decal.render_submitted` with the same `decal_id`; `explode-player`/`explode-lifetime` yield no explosion-mark decal id and no render submission; spawn position/normal are finite and the world-hit normal is not the +Z default.
3. Separately exercise the local/offline actor case: fire a rocket at an actor in open air and require `rocket.impact-mark.resolved` with `impact_surface=actor` and either `mark_applied=false`/`mark_surface=none_within_8m`, or a `nearest_world_surface_distance_m` consistent with a truly adjacent surface and a mark visibly flush. A mark anchored to a surface >0 m away from a midair actor is the floating defect.
4. Capture multi-angle visuals for the world-hit mark and the actor case; record run_id, game_generation, DLL sha256, and event line numbers.
5. Repair `task-proof-9d05ae9ca4ff` only from that pinned, non-zero-generation, trace-enabled journal; otherwise leave it unproven. Preserve a journal copy against log rotation.

Verdict: inconclusive - gen-627 rocket bases survive on disk; hitfx tracing still never enabled; local actor-mark heuristic unexercised.

## Scheduled independent review

### 2026-11-27T01:24:01.541Z — opencode-deepseek-v4-1

A bounded independent review was queued as wake wake-78fa8195e509 after 812 completed work sessions (trigger=work_end). The review is pending; this scheduling event is not evidence that the issue is fixed. The reviewer is instructed to append evidence, counterevidence, and a next check.

## Review (inconclusive - gen-748 rocket terminals exist in live journal; tracing never enabled; local actor heuristic unexercised)

### 2026-11-27T01:39:47.396Z — issue-review-sweeper

Reviewer: issue-review-sweeper

Independent bounded review by issue-review-sweeper (read-only; no source edit, build, run, lease, closure, or fix claimed). Reviewer wake wake-78fa8195e509, 2026-11-27T01:24Z. Prior reviews ids 57, 211, 301, 404, 459 are preserved; this is append-only.

## Observed facts

- Readiness complete: missing=[], ready=true, score=8, state=in_review, 1 active task rocket-impact-placement-proof. No fix is proven.
- Proof record task-proof-9d05ae9ca4ff is unchanged and still self-contradictory: status=runtime_proven, result=unproven, verified_utc="", build_id="", game_generation=0, run_id=20261121_000922, journal_path=logs/2026-11-21/20261121_000922/client-01/events.jsonl. There is no logs/2026-11-21 directory (old logs use MM-DD-YYYY roots), so the cited journal cannot exist. This record is not evidence. Root cause is still devscripts/agent_coord.py:1604-1605, where proof_add() defaults status="runtime_proven" while result stays unproven.
- Current build: build/game/current.json generation=748, status=ok, dll=build\game\generation-748\game-g748.dll, code_hash=f47559bffec6fb40f9d3ae13fb5ca7862952e05b640bd8dbb2eeda644926b5f6, revision=b78e4669..., generated 2026-11-27T00:59:36Z; ready.json published 00:59:38Z.
- The world-only gate is present in the current-generation snapshot .dev/build-snapshots/game-dll-20261127T012317214621Z-4a732c/source: server-projectiles.cpp:741 `packet.reserved[0] = std::strcmp(impactType, "world") == 0 ? 1 : 0;`; multiplayer-projectiles.cpp:1297/1326/1332 pass `event->reserved[0] != 0`, and hasWorldImpactAnchor is at 2502-2506. The gate commit d89884f6 remains in history.
- NEW current-generation rocket base exists and is live today: run 20261127_011757 (build 2026-11-27T00:44:04Z, game_generation=748, game_dll_sha256=f47559bf..., profile npc-navigation, launch_mode 31, mode "tdm npc elite", map atdm, 1 NPC; still online at ~01:33Z). Its server journal has 12 npc.projectile-created rocket_launcher launches and rocket terminals 6 explode-world (stepType=2) + 4 explode-player (4) + 2 explode-lifetime (7) + 4 continue-event. Its client journal has 1 impact_decals.config_read and 400 rocket_launcher explosion.shockwave.spawn. It is another agent's live run; I only read its journals and did not adopt or control it.
- Despite that, run 011757 has 0 impact_decal.spawn, 0 impact_decal.render_submitted, 0 hitfx_trace, and 0 rocket.impact-mark.resolved. Tracing is still off: gHitFxTraceEnabled defaults false (src/effects/hit-effects.cpp:34); spawn emit at src/effects/effect-part.cpp:440; render emit at src/effects/effect-part-render.cpp:900; the `hitfx_trace [0|1]` command exists at src/effects/hitfx-commands.cpp:194 but no run issues it.
- Across all 2026-11-26/2026-11-27 journals (238 events*.jsonl), there are zero impact_decal.spawn, zero impact_decal.render_submitted, zero hitfx_trace, zero explosion_mark, and zero rocket.impact-mark.resolved. No captured run has ever enabled tracing.
- The prior gen-627 bases 20261125_175329 and 20261125_184820 still survive on disk with their client-01 events. However logs/2026-11-24 is now empty (0 run dirs), so the single-ever rocket.impact-mark.resolved event from 20261124_205956 (review 459) is pruned and can no longer be re-inspected.
- config/impact_decals.json still has enabled=true and explosionMarks.enabled=true.
- Working tree: the only uncommitted changes to src/actor/player-ai.cpp and src/combat/client-collision-world-view.cpp are one-line object-cache recovery comments; they do not touch the gate or decal path.

## Inference / uncertainty

- Source/build containment is solid for generation 748: the network path suppresses marks for non-world terminal impacts and requests one for a world impact at the packet position/normal. That is consistent with "no floating", but remains unproven at runtime because tracing has never been on.
- Run 011757 is now the strongest available base: it is on the CURRENT generation, it survives on disk, and it already produces 6 world + 4 player + 2 lifetime rocket terminals plus client shockwaves. A re-run of that profile with hitfx_trace 1 would turn those terminals into decal spawn/render events without any new scenario setup.
- The user's local predicted-rocket case is still unexercised: rocket.impact-mark.resolved is emitted only from the local weapon path (weapon-rocket-launcher.cpp:169-191), and no surviving journal contains it. The NPC/replicated path that 011757 exercises is the same gating users see for replicated explosions, but it is not the local-rocket case the user reported.

## Contrary evidence / scope risks

- Local actor path still anchors to nearby geometry: src/combat/weapon-rocket-launcher.cpp:90-120 findNearestWorldSurface searches an 8.0 m AABB for the nearest static triangle, and :157-167 applies that as the mark position for actor impacts. A midair actor hit near a wall/ceiling can therefore place the mark on that surface instead of suppressing it; the network path suppresses actor marks. The two modes differ, and this is the float-prone path.
- src/pobjects/persistent-physics.cpp:403 doExplosion still calls spawnExplosionFx(pos, weaponId, ownerName) with default spawnMark=true and default +Z normal; the grenade/persistent explosion path is outside this gate and can still float on an in-air explosion.
- Acceptance says every explosion mark sits flush; the implemented network behavior suppresses actor/open-air marks rather than anchoring them. Human review should confirm suppression is the intended outcome.
- The one earlier world-hit mark data point is gone (pruned), so even the previously-observed "world_triangle mark applied" claim is no longer independently re-inspectable.

## Next discriminating check (cold handoff)

1. Produce a trace-enabled run on generation >=748. Cheapest: re-run the current npc-navigation profile like 20261127_011757 (or ask its owner to append `hitfx_trace 1` before firing), and keep impact_decals.config_read showing enabled. Do not control the existing live process.
2. In that exact client journal require: each explode-world (stepType=2) yields impact_decal.spawn (kind=explosion_mark) plus impact_decal.render_submitted with the same decal_id; explode-player/explode-lifetime yield no explosion_mark decal id and no render submission; spawn position/normal are finite and the world-hit normal is not the +Z default.
3. Separately exercise the local player rocket: fire at a wall, at an actor in open air, and into open air, requiring rocket.impact-mark.resolved with impact_surface=actor and either mark_applied=false/mark_surface=none_within_8m or a nearest_world_surface_distance_m consistent with a truly adjacent surface and a visibly flush mark. A mark anchored to a surface >0 m from a midair actor is the float defect.
4. Capture multi-angle visuals for the world-hit mark and the actor case. Record run_id, game_generation 748, DLL sha256 f47559bf..., and event line numbers.
5. Repair task-proof-9d05ae9ca4ff only from that pinned, non-zero-generation, trace-enabled journal; preserve a journal copy against log rotation so the next reviewer can re-inspect it. Do not close on compilation, shockwave FX, or the current contradictory record.

Verdict: inconclusive - gen-748 rocket terminals now exist in a live surviving journal, but tracing has still never been enabled and the local actor-mark heuristic remains unexercised.

## Scheduled independent review

### 2026-11-28T08:20:37.750Z — rocket-rl-settle

A bounded independent review was queued as wake wake-246c95495aac after 888 completed work sessions (trigger=work_end). The review is pending; this scheduling event is not evidence that the issue is fixed. The reviewer is instructed to append evidence, counterevidence, and a next check.

## Review (inconclusive - gen-816 gate present; new local world-hit marks anchor exactly; hitfx never enabled; actor/open-air unproven)

### 2026-11-28T08:31:00.943Z — issue-review-sweeper

Reviewer: issue-review-sweeper

Independent bounded review by issue-review-sweeper (read-only; no source edit, build, run, lease, closure, or fix claimed). Reviewer wake wake-246c95495aac, 2026-11-28T08:30Z. Prior reviews ids 57, 211, 301, 404, 459, 507 are preserved; this is append-only.

## Observed facts

- Readiness is complete (`missing=[]`, ready=true, 1 active task `rocket-impact-placement-proof`); issue state is `in_review`. No fix is proven.
- Proof record `task-proof-9d05ae9ca4ff` is unchanged and still self-contradictory: `status=runtime_proven`, `result=unproven`, `verified_utc=""`, `build_id=""`, `game_generation=0`, `run_id=20261121_000922`, journal `logs/2026-11-21/20261121_000922/client-01/events.jsonl`. That journal no longer exists, so the record is not evidence either way.
- Current build: `build/game/current.json` `generation=816`, `status=ok`, `dll=build\game\generation-816\game-g816.dll`, `code_hash=6b13b5de7473f0efee423da1a1ac8624b5c651ef28b9282954a381fd16daba04`, generated 2026-11-28T08:15:20Z. Snapshot `.dev/build-snapshots/game-dll-20261128T081455389961Z-9fcc1f/source` contains the world-only gate: `src/network/server-projectiles.cpp:747 packet.reserved[0] = std::strcmp(impactType, "world") == 0 ? 1 : 0;`; `multiplayer-projectiles.cpp:1297/1326/1332 ... event->reserved[0] != 0`; `hasWorldImpactAnchor` at 2502-2506.
- New surviving rocket-terminal bases on recent, post-gate builds (all still on disk):
  - Run `20261128_062046` (gen 808, mode `payload`, map `mimita-pipes`): server journal 176 `explode-world`, 28 `explode-player`, 3 `explode-lifetime`, 301 `npc.projectile-created`.
  - Run `20261128_054617_01` (Vehicle Arena - Rocket League Free Play, map `slaughterhouse1`, artifact build `2026-11-27T17:45:19Z` = gen 814): server journal 821 `explode-world`, 106 `explode-player`, 73 `explode-lifetime`.
  - Run `20261128_061051` (Vehicle Arena - Rocket League Free Play, gen 814): client-01 has 16 `rocket.impact-mark.resolved` events. All 16 report `impact_surface=world_triangle`, `mark_applied=true`, `mark_surface=static_world_triangle`, `nearest_world_surface_distance_m=-1.0`, and `impact_position == mark_position` (e.g. `events-0005.jsonl` line 26162 at `[-6.738,-1.170,844.102]`, `world_triangle_index=2156`). This is the first surviving local-player world-hit resolver sample and it corrects prior reviews' claim that no such sample survives.
- Decals are enabled: `config/impact_decals.json` has `enabled=true`, `explosionMarks.enabled=true`, radius 4.0, texture `assets/textureshq/explosionmarkv1.png`.
- Despite that, across all of `logs/2026-11-28`: 0 `impact_decal.spawn`, 0 `impact_decal.render_submitted`, 0 `hitfx_trace`. Tracing still defaults off: `src/effects/hit-effects.cpp:34 bool gHitFxTraceEnabled = false;`; spawn emit at `effect-part.cpp:440`; render emit at `effect-part-render.cpp:900`; command `hitfx_trace [0|1]` at `hitfx-commands.cpp:194`.
- No rocket run exists yet on the current generation 816; the newest rocket terminals are on gen 808/814.

## Inference / uncertainty

- Source/build containment is solid for generation 816: the network path suppresses marks for non-world terminal impacts and requests one for a validated world impact at the packet position/normal. That is consistent with "no floating", but remains runtime-unproven because hitfx tracing has never been enabled in any captured run.
- The 16 world-triangle marks show the local-player path anchors a direct world hit exactly at the impact point (impact_position == mark_position, no nearest-surface offset). They do not exercise the float-prone actor-hit case, where `findNearestWorldSurface` searches an 8 m AABB.
- Absence of decal spawn/render events is explained by the default-off tracer, not by correct or missing marks.

## Contrary evidence / scope risks

- `src/combat/weapon-rocket-launcher.cpp` still calls `findNearestWorldSurface` (8.0 m AABB) and applies that nearest triangle as the mark position for actor impacts, while the network path suppresses actor marks. The two modes differ; a midair actor hit near a wall/ceiling is the reported floating symptom and remains unexercised.
- `src/pobjects/persistent-physics.cpp:403 doExplosion` still calls `spawnExplosionFx(pos, weaponId, ownerName)` with default `spawnMark=true` and default +Z normal; the grenade/persistent explosion path is outside this gate and can still float on an in-air explosion.
- Acceptance says every mark sits flush; the implemented network behavior suppresses actor/open-air marks rather than anchoring them. Human review should confirm suppression is the intended outcome.
- The three recent build attempts report `unavailable: matched_prebuild_resource_baseline; host_commit_charge_and_limit; journal_aligned_live_mode_workload_and_frame_tick_metrics` (gap_keys `build-resource-sampling:game-dll-20261128T081455389961Z-9fcc1f`, `...T080734594288Z-dde9ce`, `...T075614669320Z-cb02af`). These are global build-sampling gaps unrelated to decal placement; not inferred as a cause here.

## Next discriminating check (cold handoff)

1. Produce one trace-enabled run on generation >= 816 (prefer 816). Cheapest: re-run the `20261128_061051`-style local rocket scenario, or a mode-45/mode-43 rocket profile, with `hitfx_trace 1` in the client agent-command queue. Keep `impact_decals.config_read` showing enabled.
2. In that exact client journal require: a world hit yields `rocket.impact-mark.resolved` (`impact_surface=world_triangle`, `impact_position==mark_position`) AND `impact_decal.spawn` (kind `explosion_mark`) AND `impact_decal.render_submitted` with the same `decal_id`; an actor hit yields `impact_surface=actor` with either `mark_applied=false`/`mark_surface=none_within_8m` or a `nearest_world_surface_distance_m` consistent with a truly adjacent surface; an open-air/lifetime explosion yields no `explosion_mark` decal id and no render submission. Check position/normal are finite and the world-hit normal is not the +Z default.
3. Capture multi-angle visuals of the world-hit mark and the actor case. Record run_id, game_generation 816, DLL sha256 `6b13b5de...`, and event line numbers; preserve a journal copy against log rotation.
4. Repair `task-proof-9d05ae9ca4ff` only from that pinned, non-zero-generation, trace-enabled journal; otherwise leave it unproven. Do not close on compilation, shockwave FX, or the current contradictory record.

Verdict: inconclusive - gate present in gen 816; new local world-hit marks anchor exactly; hitfx tracing still never enabled; actor-hit and open-air paths remain unproven.

## Scheduled independent review

### 2026-11-29T18:47:24.913Z — rpg-data-saving-implementation

A bounded independent review was queued as wake wake-6bf7cdd0b269 after 999 completed work sessions (trigger=sync). The review is pending; this scheduling event is not evidence that the issue is fixed. The reviewer is instructed to append evidence, counterevidence, and a next check.

## Review (inconclusive - gen-890 gate present; current-gen rocket terminals survive; hitfx tracing never enabled; local actor heuristic unexercised)

### 2026-11-29T18:56:58.347Z — issue-review-sweeper

Reviewer: issue-review-sweeper

Independent bounded review by issue-review-sweeper (read-only; no source edit, build, run, lease, closure, or fix claimed). Reviewer wake wake-6bf7cdd0b269, 2026-11-29T18:47Z. Prior reviews ids 57, 211, 301, 404, 459, 507, 568 are preserved; this is append-only.

## Observed facts

- Readiness is complete: `missing=[]`, `ready=true`, `score=8`, `state=in_review`, 1 active task `rocket-impact-placement-proof`. No fix is proven.
- Proof record `task-proof-9d05ae9ca4ff` is unchanged and still self-contradictory: `status=runtime_proven`, `result=unproven`, `verified_utc="`, `build_id="`, `game_generation=0`, `run_id=20261121_000922`, journal `logs/2026-11-21/20261121_000922/client-01/events.jsonl`. That journal does not exist. This record is not evidence.
- Current build: `build/game/current.json` `generation=890`, `status=ok`, `dll=build\game\generation-890\game-g890.dll`, `code_hash=3c06dc6af08d7d8e6e84ef1e428f5edce5b72aa7a05a4f1d5def0a5496587975`, `revision=9bbe3909...`, generated 2026-11-29T18:45:52Z.
- The world-only gate is in that generation's snapshot `.dev/build-snapshots/game-dll-20261129T184522391186Z-a1e17c/source`: `src/network/server-projectiles.cpp:747 packet.reserved[0] = std::strcmp(impactType, world) == 0 ? 1 : 0;`; `multiplayer-projectiles.cpp:1298/1327/1333 ... event->reserved[0] != 0`; `hasWorldImpactAnchor` at 2503-2507. `git blame` still attributes line 747 to `d89884f6` (2026-11-21). The gate is contained in the current generation.
- NEW strongest base, on the CURRENT generation: run `20261129_184600` (`game_generation=890`, `game_dll_sha256=3c06dc6a...` exactly matching current.json, mode `juggernaut horde`, launch_mode 44, map `dust2cyberiav4`, profile `.dev/tmp/horde-100-npc-proof.json`, started 18:46:00Z). Server journal: 467 `explode-world` (stepType=2), 410 `explode-player` (stepType=4), 4 `explode-lifetime` (stepType=7) rocket_launcher terminal `PROJECTILE_POLICY_EVENT`s. Client journal: 1 `impact_decals.config_read` (fingerprint `6989:f3972049c898b0c9`) and 873 `explosion.shockwave.spawn` for `rocket_launcher`. Despite that: 0 `impact_decal.spawn`, 0 `impact_decal.render_submitted`, 0 `hitfx_trace`, 0 `rocket.impact-mark.resolved`.
- Corroborating current-generation run `20261129_183441` (gen 887, same mode/map/profile): 368 `explode-world`, 440 `explode-player`, 3 `explode-lifetime`; 811 client rocket shockwaves; same zeros. Run `20261129_170954_01`: 175 world / 157 player / 326 shockwaves; same zeros.
- Across all of `logs/` (`rg --no-ignore`): 0 `impact_decal.spawn`, 0 `impact_decal.render_submitted`, 0 `hitfx_trace`, 0 `explosion_mark`. No captured run has ever enabled tracing. Tracing still defaults off: `src/effects/hit-effects.cpp:34 bool gHitFxTraceEnabled = false;`; spawn emit at `src/effects/effect-part.cpp:447`; render emit at `src/effects/effect-part-render.cpp:906`; command `hitfx_trace [0|1]` at `src/effects/hitfx-commands.cpp:194`.
- New local-resolver sample: `logs/2026-11-28/20261128_235837/client-01/events-0001.jsonl` (client-only, mode-3 debug local build, `source_generation=103`, dirty worktree, so not a pinned network generation) has exactly one `rocket.impact-mark.resolved`: `impact_surface=world_triangle`, `mark_surface=static_world_triangle`, `mark_applied=true`, `world_triangle_index=283`, `nearest_world_surface_distance_m=-1.0`, `impact_position == mark_position == [-858.230,54.118,2341.312]`. It corroborates the 16 gen-814 world-hit samples from review 568 but still exercises no actor or open-air case.
- `config/impact_decals.json` still has `enabled: true` and `explosionMarks.enabled=true` (radius 4.0, texture `assets/textureshq/explosionmarkv1.png`).
- Working tree: `git status` shows no modifications to `src/effects/*`, `src/network/server-projectiles.cpp`, `src/network/multiplayer-projectiles.cpp`, `src/combat/weapon-rocket-launcher.cpp`, `src/pobjects/persistent-physics.cpp`, or hitfx commands.
- Adjacent but distinct: new issue `issue-7869c134f6ba` reports long-distance decals flickering visible/absent (rendering), not the in-air placement symptom tracked here.

## Inference / uncertainty

- The world-only gate is contained in generation 890, and run 184600 is the first surviving current-generation base with both world and actor rocket terminals plus 873 client shockwaves. It is the best available trigger set for the next check: a re-run with `hitfx_trace 1` would turn those terminals into decal spawn/render events without any new scenario setup.
- Absence of decal spawn/render is explained by the default-off tracer, not by correct or missing marks. The journals cannot distinguish correct suppression from a skipped or broken mark path.
- The local player's predicted-rocket actor case (the reported symptom) is still unexercised: the only local resolver samples are `world_triangle`, and the network/NPC path suppresses actor marks instead of anchoring them.

## Contrary evidence / scope risks

- `src/combat/weapon-rocket-launcher.cpp:90-120 findNearestWorldSurface` still searches an 8.0 m AABB for the nearest static triangle, and `:157-167` applies that nearest triangle as the mark position for actor impacts (`rocket.impact-mark.resolved` records `nearest_world_surface_distance_m`). A midair actor hit within 8 m of a wall/ceiling can place a mark on that surface; the network path suppresses actor marks. The two modes differ and the float-prone local actor heuristic remains unproven.
- `src/pobjects/persistent-physics.cpp:387,403 doExplosion` still calls `spawnExplosionFx(pos, obj.weaponId, obj.ownerName)` with default `spawnMark=true` and default +Z normal; the grenade/persistent explosion path is outside this gate and can still float on an in-air explosion.
- Acceptance says every explosion mark sits flush; the implemented network behavior suppresses actor/open-air marks rather than anchoring them. Human review should confirm suppression is the intended outcome.
- Run 184600 used an EXE whose `source_generation=139` (EXE build identity), while the game DLL is pinned gen 890; the decal emitters are in that gen-890 DLL, so this is adequate for the client mark path.

## Next discriminating check (cold handoff)

1. Produce one trace-enabled run on generation >= 890 (prefer 890). Cheapest: re-run the surviving `20261129_184600` juggernaut-horde profile with `hitfx_trace 1` in the client command queue, or ask that run's owner to append it before firing. Keep `impact_decals.config_read` showing enabled.
2. In that exact client journal require: each `explode-world` (stepType=2) yields `impact_decal.spawn` (kind `explosion_mark`) plus `impact_decal.render_submitted` with the same `decal_id`; `explode-player`/`explode-lifetime` yield no explosion-mark decal id and no render submission; spawn position/normal are finite and the world-hit normal is not the +Z default.
3. Separately fire the local player rocket at a wall, at an actor in open air, and into open air, requiring `rocket.impact-mark.resolved` with `impact_surface=actor` and either `mark_applied=false`/`mark_surface=none_within_8m` or a `nearest_world_surface_distance_m` consistent with a truly adjacent surface and a visibly flush mark. A mark anchored to a surface >0 m from a midair actor is the float defect.
4. Capture multi-angle visuals of the world-hit mark and the actor case. Record run_id, `game_generation=890`, DLL sha256 `3c06dc6a...`, and event line numbers; preserve a journal copy against log rotation.
5. Repair `task-proof-9d05ae9ca4ff` only from that pinned, non-zero-generation, trace-enabled journal; otherwise leave it unproven. Do not close on compilation, shockwave FX, or the current contradictory record.

Verdict: inconclusive - gen-890 gate present and surviving current-generation rocket terminals exist (467 world / 410 actor / 4 lifetime, 873 client shockwaves), but hitfx tracing has still never been enabled and the local actor-mark heuristic remains unexercised.

## Scheduled independent review

### 2026-12-01T01:28:32.717Z — daily-review-20261201

A bounded independent review was queued as wake wake-0f68c4aea507 after 1097 completed work sessions (trigger=sync). The review is pending; this scheduling event is not evidence that the issue is fixed. The reviewer is instructed to append evidence, counterevidence, and a next check.

## Review (inconclusive - gen-945 gate present; new gen-937 world-hit mark sample; hitfx tracing never enabled; local actor/open-air unproven)

### 2026-12-01T01:52:23.164Z — issue-review-sweeper

Reviewer: issue-review-sweeper

Independent bounded review by issue-review-sweeper (read-only; no source edit, build, run, lease, closure, or fix claimed). Reviewer wake wake-0f68c4aea507, 2026-12-01T01:28Z UTC. Prior reviews ids 57, 211, 301, 404, 459, 507, 568, 638 are preserved; this is append-only.

## Observed facts

- Readiness complete: `missing=[]`, ready=true, score=8, state=in_review, 1 active task `rocket-impact-placement-proof`. No fix is proven.
- Proof record `task-proof-9d05ae9ca4ff` (task_proofs row id 39) is unchanged and still self-contradictory: `status=runtime_proven`, `result=unproven`, `verified_utc=""`, `build_id=""`, `game_generation=0`, `run_id=20261121_000922`, journal `logs/2026-11-21/20261121_000922/client-01/events.jsonl`. There is no `logs/2026-11-21` directory, so the cited journal does not exist. This record is not evidence.
- Current build: `build/game/current.json` `generation=945`, `status=ok`, `dll=build\\game\\generation-945\\game-g945.dll`, `code_hash=8bbc9da78979f6acab8509bffc913fb5971b70c6edc01accff6d7831d2625aca`, `revision=2ef2a884...`, generated 2026-11-30T15:20:57Z. Change report: `src/mapeditor/map-editor.cpp` only.
- The world-only gate is in that generation's snapshot `.dev/build-snapshots/game-dll-20261130T151925357803Z-01c57f/source`: `server-projectiles.cpp:747 packet.reserved[0] = std::strcmp(impactType, "world") == 0 ? 1 : 0;`; `multiplayer-projectiles.cpp:1299/1328/1334 ... event->reserved[0] != 0`; `hasWorldImpactAnchor` at 2510-2514. `git blame` attributes line 747 to `d89884f64` (2026-11-21). The gate is contained in the current generation.
- NEW surviving local-resolver sample: run `20261130_072103` client-01 `events-0009.jsonl` has 5 `rocket.impact-mark.resolved` events (lines ~33784, 34421, 34472, 34529, 34585; wall times 16:15:52Z-16:16:11Z), all `impact_surface=world_triangle`, `mark_surface=static_world_triangle`, `mark_applied=true`, `nearest_world_surface_distance_m=-1.0`, and `impact_position == mark_position` (e.g. `[19.492,-37.927,897.567]`, `world_triangle_index=1475`). The client journal also has `impact_decals.config_read` (`config/impact_decals.json`, fingerprint `6989:f3972049c898b0c9`) and `explosion.shockwave.spawn` for that run.
- Run `20261130_072103` launched 07:21:03Z with client artifact build `2026-11-30T06:53:14.724296Z` (source_generation 0). The latest published game DLL at that launch was generation 937 (`.dev/build-timings/game-dll-20261130T065038980058Z-9adf57.json`, published 06:52:20Z), so this is a post-gate gen-937 sample, not generation 945 (inference from publish time). The client has been offline since ~16:41Z; I only read its journals and did not adopt or control it.
- Across all of `logs/` there are now 22 surviving `rocket.impact-mark.resolved` events (16 in `20261128_061051`, 1 in `20261128_235837`, 5 in `20261130_072103`). Every one is `impact_surface=world_triangle`; none is an actor or open-air sample.
- Still zero `impact_decal.spawn`, zero `impact_decal.render_submitted`, and zero `hitfx_trace` across all logs. No captured run has ever enabled tracing. Tracing still defaults off: `src/effects/hit-effects.cpp:34 bool gHitFxTraceEnabled = false;`; spawn emit at `src/effects/effect-part.cpp:440/447`; render emit at `src/effects/effect-part-render.cpp:900/906`; command `hitfx_trace [0|1]` at `src/effects/hitfx-commands.cpp:194`.
- `config/impact_decals.json` still has `enabled: true` and `explosionMarks.enabled=true`.
- The newest gen-945 run `20261130_153656` is `Vehicle Arena - Rocket League Free Play` on `rl_arena` (game_generation 945, dll sha256 `8bbc9da7...`) and produced no rocket-launcher projectile-policy impacts, so it is not a placement base.
- Relevant source is clean in the working tree: no modifications to `src/effects/*`, `src/network/server-projectiles.cpp`, `src/network/multiplayer-projectiles.cpp`, `src/combat/weapon-rocket-launcher.cpp`, `src/pobjects/persistent-physics.cpp`, or hitfx commands.
- `brain_check.build_resource_gaps` lists three `missing_build_resource_measurement` gaps for attempts `game-dll-20261130T161341433385Z-d6a00f`, `...T155602695329Z-4a1dfc`, `...T153936620018Z-86bb58` (all `state=completed`, all `status=captured` but missing `matched_prebuild_resource_baseline`, host commit-charge/limit, and journal-aligned mode/frame metrics). These are global build-sampling gaps, not a decal-placement cause.

## Inference / uncertainty

- Source/build containment is solid for generation 945, and the gen-937 run `072103` adds five more local world-hit resolver samples where the mark lands exactly on the impact point. This remains consistent with "no floating" for direct world hits.
- Absence of decal spawn/render is explained by the default-off tracer, not by correct or missing marks. The journals still cannot distinguish correct suppression from a skipped or broken mark path.
- The reported symptom is the local predicted-rocket actor case; that remains unexercised. All 22 resolver samples are world hits, and the network/NPC path suppresses actor marks rather than anchoring them.

## Contrary evidence / scope risks

- `src/combat/weapon-rocket-launcher.cpp:90-120 findNearestWorldSurface` still searches an 8.0 m AABB for the nearest static triangle, and `:157-167` applies that triangle as the mark position for actor impacts (`rocket.impact-mark.resolved` records `nearest_world_surface_distance_m`). A midair actor hit within 8 m of a wall/ceiling can place a mark on that unrelated surface; the network path suppresses actor marks. The two modes differ, and this float-prone local actor heuristic is unproven.
- `src/pobjects/persistent-physics.cpp:403 doExplosion` still calls `spawnExplosionFx(pos, obj.weaponId, obj.ownerName)` with default `spawnMark=true` and default +Z normal; the grenade/persistent explosion path is outside this gate and can still float on an in-air explosion.
- Acceptance says every mark sits flush; the implemented network behavior suppresses actor/open-air marks rather than anchoring them. Human review should confirm suppression is the intended outcome.
- Previous bases cited by reviews 568/638 (gen 808/814/890) are still subject to log retention; the only new sample this sweep is gen 937. A pinned journal copy is still required before any proof claim.

## Next discriminating check (cold handoff)

1. Produce one trace-enabled run on generation >=945 (prefer 945). Cheapest: run an existing rocket scenario/profile (mode-45 networking-validation, mode-43 rocket duel, or the `20261129_184600` juggernaut-horde profile) through the root dev-loop with `hitfx_trace 1` in the client agent-command queue, and keep `impact_decals.config_read` showing enabled.
2. In that exact client journal require: each `explode-world` (stepType=2) yields `impact_decal.spawn` (kind `explosion_mark`) plus `impact_decal.render_submitted` with the same `decal_id`; `explode-player`/`explode-lifetime` yield no explosion-mark decal id and no render submission; spawn position/normal are finite and the world-hit normal is not the +Z default.
3. Separately fire the local player rocket at a wall, at an actor in open air, and into open air, requiring `rocket.impact-mark.resolved` with `impact_surface=actor` and either `mark_applied=false`/`mark_surface=none_within_8m` or a `nearest_world_surface_distance_m` consistent with a truly adjacent surface plus a visibly flush mark. A mark anchored to a surface >0 m from a midair actor is the float defect.
4. Capture multi-angle visuals of the world-hit mark and the actor case. Record run_id, `game_generation=945`, DLL sha256 `8bbc9da7...`, and event line numbers; preserve a journal copy against log rotation.
5. Repair `task-proof-9d05ae9ca4ff` only from that pinned, non-zero-generation, trace-enabled journal; otherwise leave it unproven. Do not close on compilation, shockwave FX, or the current contradictory record.

Verdict: inconclusive - gen-945 gate present; a new gen-937 local run gives 5 more exact world-hit marks, but hitfx tracing has still never been enabled and the local actor/open-air path remains unexercised. The proof record remains self-contradictory and is not evidence.

## Scheduled independent review

### 2026-12-02T10:18:18.353Z — server-60hz-pairs

A bounded independent review was queued as wake wake-07d5f30e5534 after 1140 completed work sessions (trigger=work_end). The review is pending; this scheduling event is not evidence that the issue is fixed. The reviewer is instructed to append evidence, counterevidence, and a next check.

## Review (inconclusive - gen-959 current-gen base exists; hitfx tracing never enabled; local actor/open-air unproven; prior bases pruned)

### 2026-12-02T10:23:33.704Z — issue-review-sweeper

Reviewer: issue-review-sweeper

Independent bounded review by issue-review-sweeper (read-only; no source edit, build, run, lease, closure, or fix claimed). Reviewer wake wake-07d5f30e5534, 2026-12-02T10:23Z UTC. Prior reviews ids 57, 211, 301, 404, 459, 507, 568, 638, 710 are preserved; this is append-only.

## Observed facts

- Readiness complete: `missing=[]`, ready=true, score=8, state=in_review, 1 active task `rocket-impact-placement-proof`. No fix is proven.
- Proof record `task-proof-9d05ae9ca4ff` (task_proofs row id 39) is unchanged and still self-contradictory: `status=runtime_proven`, `result=unproven`, `verified_utc=""`, `build_id=""`, `game_generation=0`, `run_id=20261121_000922`, journal `logs/2026-11-21/20261121_000922/client-01/events.jsonl`. There is no `logs/2026-11-21` directory, so the cited journal cannot exist. This record is not evidence either way.
- Current build: `build/game/current.json` `generation=959`, `status=ok`, `dll=build\\game\\generation-959\\game-g959.dll`, `code_hash=1e2158103c719b2a4d125bc603e85238fb398a4800fb38ec8038c1daa3558857`, `revision=8d1a931c...`, generated 2026-12-02T10:11:27Z; change report `src/npc/npc.cpp` only. Snapshot `.dev/build-snapshots/game-dll-20261202T101030563774Z-a495b4/source` contains the world-only gate: `src/network/server-projectiles.cpp:747 packet.reserved[0] = std::strcmp(impactType, "world") == 0 ? 1 : 0;`, with `multiplayer-projectiles.cpp` `hasWorldImpactAnchor` at 2510-2514. The gate is contained in generation 959.
- NEW strongest base is on the CURRENT generation: run `20261202_101344` (`game_generation=959`, `game_dll_sha256=1e2158103c719b2a4d125bc603e85238fb398a4800fb38ec8038c1daa3558857` exactly matching current.json, test_run_kind `parallel_agent_test`, requested_agent `server-60hz-actors`, profile `networking-validation`, launch_mode 44, mode `juggernaut horde`, map `dust2cyberiav4`, status `stopped`, started 10:13:44Z). Server journal: 222 `rocket_launcher` `stepType=2` world terminals, 115 `explode-player`, 2 `explode-lifetime` (342 `npc.projectile-created` overall). Client journal: 1 `impact_decals.config_read`, 212 `explosion.shockwave.spawn` for `rocket_launcher`, and 0 `impact_decal.spawn`, 0 `impact_decal.render_submitted`, 0 `hitfx_trace`, 0 `rocket.impact-mark.resolved`. I only read another agent's stopped run; I did not adopt or control it.
- Corroborating post-gate bases on generation 953: run `20261202_072447` (176 world / 75 player terminals), `20261202_072148` (119 world / 33 player), `20261202_063430` (187 world / 149 player / 1 lifetime) all show 0 decal spawn/render/hitfx. Run `20261202_070215_arm-aim-proof` (gen 957) has 6 world / 3 player and the same zeros.
- Across all of `logs/` there is still ZERO `hitfx_trace`, ZERO `impact_decal.spawn`, and ZERO `impact_decal.render_submitted`. No captured run has ever enabled tracing. Tracing still defaults off: `src/effects/hit-effects.cpp:34 bool gHitFxTraceEnabled = false;`; spawn emit at `src/effects/effect-part.cpp:440` (`impact_decal.spawn` 447); render emit at `src/effects/effect-part-render.cpp:900/906`; command `hitfx_trace [0|1]` at `src/effects/hitfx-commands.cpp:194`.
- Log retention has now pruned the prior rocket bases: `logs/2026-11-28/20261128_061051` and `logs/2026-11-29/20261129_184600` exist as directories but contain no files (0 files recursively). The 16 gen-814 `rocket.impact-mark.resolved` samples from 061051 and the 467-world gen-890 base from 184600 cited by reviews 568/638/710 are therefore gone. Only 5 `rocket.impact-mark.resolved` events survive anywhere: `logs/2026-11-30/20261130_072103/client-01/events-0009.jsonl` lines 33784/34421/34472/34529/34585, all `impact_surface=world_triangle`, `mark_surface=static_world_triangle`, `mark_applied=true`, `nearest_world_surface_distance_m=-1.0`, `impact_position == mark_position` (e.g. `[19.492,-37.927,897.567]`, `world_triangle_index=1475`).
- `config/impact_decals.json` still has top-level `enabled: true` and `explosionMarks.enabled: true`; the run 101344 client loaded it (one `impact_decals.config_read`).
- No relevant process is live: `evidence-watch.py list --json` returns empty `processes`.

## Inference / uncertainty

- Source/build containment is solid for generation 959: the network path suppresses marks for non-world terminal impacts and requests one for a validated world hit at the packet position/normal. That is consistent with "no floating", but remains runtime-unproven because tracing has never been enabled in any captured run.
- Run 101344 is now the best available trigger set: current generation, survives on disk (so far), and already produces 222 world + 115 player + 2 lifetime rocket terminals plus 212 client shockwaves. A single re-run of that profile with `hitfx_trace 1` would convert those terminals into decal spawn/render events without new scenario setup.
- Absence of decal spawn/render is explained by the default-off tracer, not by correct or missing marks. The journals cannot distinguish correct suppression from a skipped or broken mark path.
- The reported symptom is the local predicted-rocket actor/open-air case; that remains unexercised. All 5 surviving resolver samples are world hits, and the network/NPC path suppresses actor marks rather than anchoring them. (This sweep's only new evidence is another current-generation non-trace base plus the loss of older bases to retention.)

## Contrary evidence / scope risks

- `src/combat/weapon-rocket-launcher.cpp:90 findNearestWorldSurface` still searches an 8.0 m AABB for the nearest static triangle, and `:158` applies that triangle as the mark position for actor impacts (fields at `:182-183` include `nearest_world_surface_distance_m` and `mark_surface` `static_world_triangle`/`none_within_8m`). A midair actor hit within 8 m of a wall/ceiling can place a mark on that unrelated surface; the network path suppresses actor marks. The two modes differ and this float-prone local actor heuristic remains unproven.
- `src/pobjects/persistent-physics.cpp:403 doExplosion` still calls `spawnExplosionFx(pos, obj.weaponId, obj.ownerName)` with default `spawnMark=true` and default +Z normal; the grenade/persistent explosion path is outside this gate and can still float on an in-air explosion.
- Acceptance says every mark sits flush; the implemented network behavior suppresses actor/open-air marks rather than anchoring them. Human review should confirm suppression is the intended outcome.
- `config/weapons/rocket_launcher/config.json` appears modified in the working tree (unrelated to the decal emitter; not evaluated here). `src/effects/*`, `src/network/server-projectiles.cpp`, `src/network/multiplayer-projectiles.cpp`, `src/combat/weapon-rocket-launcher.cpp`, `src/pobjects/persistent-physics.cpp`, and `src/effects/hitfx-commands.cpp` are not modified.
- Retention means any proof base must be copied out of `logs/` promptly; this sweep again cites a base that could rotate away before the next review.

## Next discriminating check (cold handoff)

1. Produce one trace-enabled run on generation >=959 (prefer 959). Cheapest: re-run the surviving `20261202_101344` networking-validation juggernaut-horde profile with `hitfx_trace 1` in the client agent-command queue, and keep `impact_decals.config_read` showing enabled. Copy the client journal out of `logs/` immediately after.
2. In that exact client journal require: each `explode-world` (stepType=2) yields `impact_decal.spawn` (kind `explosion_mark`) plus `impact_decal.render_submitted` with the same `decal_id`; `explode-player`/`explode-lifetime` yield no explosion-mark decal id and no render submission; spawn position/normal are finite and the world-hit normal is not the +Z default.
3. Separately fire the local player rocket at a wall, at an actor in open air, and into open air, requiring `rocket.impact-mark.resolved` with `impact_surface=actor` and either `mark_applied=false`/`mark_surface=none_within_8m` or a `nearest_world_surface_distance_m` consistent with a truly adjacent surface plus a visibly flush mark. A mark anchored to a surface >0 m from a midair actor is the float defect.
4. Capture multi-angle visuals of the world-hit mark and the actor case. Record run_id, `game_generation=959`, DLL sha256 `1e215810...`, and event line numbers; preserve a journal copy against log rotation.
5. Repair `task-proof-9d05ae9ca4ff` only from that pinned, non-zero-generation, trace-enabled journal; otherwise leave it unproven. Do not close on compilation, shockwave FX, or the current contradictory record.

Verdict: inconclusive - gen-959 gate present and a new current-generation base exists (222 world / 115 player / 2 lifetime terminals, 212 client shockwaves), but hitfx tracing has still never been enabled and the local actor/open-air path remains unexercised. The proof record remains self-contradictory and is not evidence; older bases are now pruned.

## Scheduled independent review

### 2026-12-03T19:04:50.933Z — build-wait-reviewer

A bounded independent review was queued as wake wake-0dff3013601e after 1186 completed work sessions (trigger=sync). The review is pending; this scheduling event is not evidence that the issue is fixed. The reviewer is instructed to append evidence, counterevidence, and a next check.

## Review (inconclusive - gen 987 + pinned gen 983 gate present; new gen-983 base has 7 exact world-hit marks but hitfx tracing never enabled; local actor/open-air unproven; older bases pruned)

### 2026-12-03T19:15:52.962Z — issue-review-sweeper

Reviewer: issue-review-sweeper

Independent bounded review by issue-review-sweeper (read-only; no source edit, build, run, lease, closure, or fix claimed). Reviewer wake wake-0dff3013601e, 2026-12-03T19:04Z UTC. Prior reviews ids 57, 211, 301, 404, 459, 507, 568, 638, 710, 734 are preserved; this is append-only.

## Observed facts

- Readiness complete: `missing=[]`, `ready=true`, `score=8`, state `in_review`, 1 active task `rocket-impact-placement-proof`. No fix is proven.
- Proof record `task-proof-9d05ae9ca4ff` (row id 39) is UNCHANGED and still self-contradictory: `status=runtime_proven`, `result=unproven`, `verified_utc=`, `build_id=`, `game_generation=0`, `run_id=20261121_000922`, journal `logs/2026-11-21/20261121_000922/client-01/events.jsonl`. The logs tree uses `MM-DD-YYYY` roots, so that journal cannot exist. This record is not evidence.
- Current build: `build/game/current.json` `generation=987`, `status=ok`, `dll=build\\game\\generation-987\\game-g987.dll`, `code_hash=b47302ad2b1c15dcfb222c63630604450cc03f264212a7b4c52d617d17340da5`, `revision=39065465...`, generated 2026-12-03T18:57:01Z. Its change report includes `src/network/server-projectiles.cpp` and `src/network/multiplayer-projectiles.cpp` (gate files) plus a `src/network/server.h` header fanout of 59.
- The world-only gate is contained in the gen-987 snapshot `.dev/build-snapshots/game-dll-20261203T185334678445Z-fba98d/source`: `src/network/server-projectiles.cpp:747 packet.reserved[0] = std::strcmp(impactType, world) == 0 ? 1 : 0;`; `multiplayer-projectiles.cpp:1299/1328/1334 ... event->reserved[0] != 0`; `hasWorldImpactAnchor` at 2528. I also verified the gate in the exact gen-983 snapshot the new base pinned (`.dev/build-snapshots/game-dll-20261203T172118586649Z-2cc0ab/source`, same line 747, `hasWorldImpactAnchor` 2510). Gate containment is solid for gen 983 and gen 987.
- NEW strongest base since review 734 (gen 959): run `20261203_172446`, pinned candidate `game_generation=983`, `game_dll_sha256=ca0c56a5b67a7cdc0603c8243d4496f47a6dbf6828159449e18b230276a62fb2`, `test_run_kind=parallel_agent_test`, profile `networking-validation`, mode `juggernaut horde`, map `dust2cyberiav4`, launch_mode 44. Server journal: 2703 `explode-world`, 1942 `explode-player`, 11 `explode-lifetime`. Client journal: 3685 `explosion.shockwave.spawn` for `rocket_launcher`, and 7 NEW `rocket.impact-mark.resolved` events (seqs 1248348-1249396, wall 17:58:07Z-17:58:17Z). All 7 are `impact_surface=world_triangle`, `mark_surface=static_world_triangle`, `mark_applied=true`, `nearest_world_surface_distance_m=-1.0`, `impact_position == mark_position` (e.g. `[-874.592,78.776,2341.312]`, `world_triangle_index=321`). Despite that: 0 `impact_decal.spawn`, 0 `impact_decal.render_submitted`, 0 `hitfx_trace`, 0 `explosion_mark` in that run.
- Corroborating base run `20261203_181925` (gen 983, same dll sha `ca0c56a5...`, stopped): 1778 world / 1731 player / 8 lifetime terminals, 3517 client shockwaves, 0 resolver, 0 decal. I only read these journals; I did not adopt or control any run.
- Across ALL of `logs/`: 0 `impact_decal.spawn`, 0 `impact_decal.render_submitted`, 0 `hitfx_trace`. No captured run has ever enabled tracing. Tracing still defaults off in gen 987: `src/effects/hit-effects.cpp:34 bool gHitFxTraceEnabled = false;`; spawn emit `effect-part.cpp:447`; render emit `effect-part-render.cpp:906`.
- RETENTION: the prior 5-sample resolver base `logs/2026-11-30/20261130_072103` now contains 0 files, and the older `20261128_061051` / `20261129_184600` bases cited by reviews 568/638/710/734 are already gone. The only surviving `rocket.impact-mark.resolved` events anywhere are the 7 in run `20261203_172446` (all world hits). None is an actor or open-air sample.
- `config/impact_decals.json` still has top-level `enabled: true` and `explosionMarks.enabled: true`.
- `brain_check.build_resource_gaps` lists three `missing_build_resource_measurement` gaps for attempts `game-dll-20261203T185334678445Z-fba98d` (206.9 s), `...T183444091090Z-ffecfc` (1082.7 s), `...T182105050079Z-c71afb` (317.7 s); all `state=completed` but missing matched-prebuild baseline, host commit-charge/limit, and journal-aligned mode/frame metrics. Global build-sampling gaps, not a decal-placement cause.

## Inference / uncertainty

- Source/build containment is solid for gen 983 (the new base) and gen 987. The 7 new resolver samples again show direct world hits anchor exactly (`impact_position == mark_position`, no nearest-surface offset), consistent with no floating for world hits.
- Absence of decal spawn/render is still explained by the default-off tracer, not by correct or missing marks. The journals still cannot distinguish correct suppression from a skipped or broken mark path.
- The reported symptom is the local predicted-rocket actor case (and the implicit open-air/persistent explosion case). It remains unexercised: every surviving resolver sample is `world_triangle`, and the network/NPC path suppresses actor marks rather than anchoring them.

## Contrary evidence / scope risks

- `src/combat/weapon-rocket-launcher.cpp:94 findNearestWorldSurface` still uses `constexpr float maxDistance = 8.0f;` and `:158` applies that nearest static triangle as the mark position for an actor impact; `:171/:182` emit `nearest_world_surface_distance_m`. A midair actor hit within 8 m of a wall/ceiling can still place a mark on that unrelated surface. This float-prone local path is unexercised.
- `src/pobjects/persistent-physics.cpp:403 doExplosion` still calls `spawnExplosionFx(pos, obj.weaponId, obj.ownerName)` with default `spawnMark=true` and default +Z normal; the grenade/persistent explosion path is outside this gate and can still float on an in-air explosion.
- Acceptance says every explosion mark sits flush; the implemented network behavior suppresses actor/open-air marks rather than anchoring them. Human review should confirm suppression is the intended outcome rather than a second defect.
- All prior resolver bases are now pruned by retention before independent re-inspection; the new gen-983 base is likewise time-limited. A pinned journal copy must be saved promptly once produced.

## Next discriminating check (cold handoff)

1. Produce one trace-enabled run on generation >=987 (prefer 987). Cheapest: re-run the surviving `20261203_172446` networking-validation juggernaut-horde profile through the root dev-loop with `hitfx_trace 1` in the client agent-command queue, OR ask that run's owner to append it before firing (do not control another agent's live process). Keep `impact_decals.config_read` showing enabled and copy the client journal out of `logs/` immediately.
2. In that exact client journal require: each `explode-world` (stepType=2) yields `impact_decal.spawn` (kind `explosion_mark`) plus `impact_decal.render_submitted` with the same `decal_id`; `explode-player`/`explode-lifetime` yield no explosion-mark decal id and no render submission; spawn position/normal are finite and the world-hit normal is not the +Z default.
3. Separately fire the local player rocket at a wall, at an actor in open air, and into open air, requiring `rocket.impact-mark.resolved` with `impact_surface=actor` and either `mark_applied=false`/`mark_surface=none_within_8m` or a `nearest_world_surface_distance_m` consistent with a truly adjacent surface plus a visibly flush mark. A mark anchored to a surface >0 m from a midair actor is the float defect.
4. Capture multi-angle visuals of the world-hit mark and the actor case. Record run_id, `game_generation`, DLL sha256, and event line numbers; preserve a journal copy against log rotation.
5. Repair `task-proof-9d05ae9ca4ff` only from that pinned, non-zero-generation, trace-enabled journal; otherwise leave it unproven. Do not close on compilation, shockwave FX, or the current contradictory record.

Verdict: inconclusive - gen 987 and its pinned gen-983 base both contain the world-only gate; the new gen-983 base run `20261203_172446` produces 2703 world / 1942 player / 11 lifetime rocket terminals and 7 exact world-hit marks, but hitfx tracing has still never been enabled and the local actor/open-air path remains unexercised. The proof record remains self-contradictory and is not evidence; all older resolver bases have been pruned by retention.

## Scheduled independent review

### 2026-12-04T19:39:10.514Z — root

A bounded independent review was queued as wake wake-266949588e70 after 1311 completed work sessions (trigger=sync). The review is pending; this scheduling event is not evidence that the issue is fixed. The reviewer is instructed to append evidence, counterevidence, and a next check.

## Review (inconclusive - gen-1033 gate present; new live gen-1033 rocket base (61 world/8 actor/4 lifetime) but tracing off; all resolver samples pruned; local actor/open-air unproven)

### 2026-12-04T19:45:05.001Z — issue-review-sweeper

Reviewer: issue-review-sweeper

Independent bounded review by issue-review-sweeper (read-only; no source edit, build, run, lease, closure, or fix claimed). Reviewer wake wake-266949588e70, 2026-12-04T19:44Z UTC. Prior reviews ids 57, 211, 301, 404, 459, 507, 568, 638, 710, 734, 758 are preserved; this is append-only.

## Observed facts

- Readiness complete: `missing=[]`, `ready=true`, `score=10`, state `in_review`, 1 active task `rocket-impact-placement-proof`. No fix is proven.
- Proof record `task-proof-9d05ae9ca4ff` (task_proofs row id 39) is UNCHANGED and still self-contradictory: `status=runtime_proven`, `result=unproven`, `verified_utc="`, `build_id="`, `game_generation=0`, `run_id=20261121_000922`, journal `logs/2026-11-21/20261121_000922/client-01/events.jsonl`. The logs tree uses `MM-DD-YYYY` roots, so that journal cannot exist. Its event predicate is `impact_decal.render_submitted` on `decal_id`. This record is not evidence.
- Current build: `build/game/current.json` `generation=1033`, `status=ok`, `dll=build\\game\\generation-1033\\game-g1033.dll`, `code_hash=3b4039e0ec9323d42c6a0b0ac9ae4f3aa81d14ec45fe4f83e36d4314526c024d`, generated `2026-12-04T19:14:44Z`; change report `src/luau/luau-code-editor.cpp` and `src/mapeditor/map-editor.cpp`.
- The world-only gate is contained in the gen-1033 snapshot `.dev/build-snapshots/game-dll-20261204T191419541019Z-a618b5/source`: `src/network/server-projectiles.cpp:748 packet.reserved[0] = std::strcmp(impactType, world) == 0 ? 1 : 0;`; `src/network/multiplayer-projectiles.cpp:1330/1359/1365 ... event->reserved[0] != 0`; `hasWorldImpactAnchor` at 2559-2563. Tracing still defaults off: `src/effects/hit-effects.cpp:34 bool gHitFxTraceEnabled = false;`.
- IMPORTANT: the decal trace events are fully gated by the tracer. `impact_decal.spawn` is emitted only inside `if (gHitFxTraceEnabled)` in `src/effects/effect-part.cpp` (~line 438); `impact_decal.render_submitted` only inside `if (gHitFxTraceEnabled && !decal.firstDrawTraced ...)` in `src/effects/effect-part-render.cpp` (~line 900). The decal is pushed into `mSurfaceDecals` BEFORE the trace gate, so absent spawn/render events do not prove absent decals.
- NEW live current-generation base, still running: run `20261204_143456` (NPC Dev Server, pid 23584, last event 19:43:28Z) loaded and activated game DLL `build\\game\\generation-1033\\game-g1033.dll` (server `game.generation.activated` at `2026-12-04T19:14:45Z`), profile `vehicle-freeplay`, map `rl_arena`. Across its journals there are 61 `rocket_launcher` `explode-world`/stepType=2 terminals, 8 `explode-player`/stepType=4, and 4 `explode-lifetime` (42 stepType=7). Its client loaded `config/impact_decals.json` enabled (`impact_decals.config_read`, fingerprint `7275:ee85c041a998a1cd`; `explosionMarks.enabled=true`, radius 4.0). Despite that: 0 `rocket.impact-mark.resolved`, 0 `impact_decal.spawn`, 0 `impact_decal.render_submitted`, 0 `hitfx_trace`, 0 `explosion_mark`. I only read the live journals; I did not control or adopt the process.
- NEW confirmed current-generation parallel_agent_test run `20261204_191721` (gen 1033, `game_dll_sha256=3b4039e0...` matching `current.json` code hash, vehicle-freeplay `rl_arena`, stopped): only 1 `impact_decals.config_read`; no rocket terminals, so not a placement base.
- RETENTION WORSENED: `logs/2026-12-03/20261203_172446` now contains only its `run.json` (1 file); the 7 gen-983 world-hit `rocket.impact-mark.resolved` samples cited by review 758 are gone. `rg --no-ignore -l rocket.impact-mark.resolved` over ALL existing `logs/2026-*` directories returns no matches (exit 1). There are now ZERO surviving resolver samples anywhere, world-hit or otherwise. Likewise 0 `impact_decal.spawn`/`render_submitted`/`hitfx_trace` and 0 `explosion_mark` across all existing `logs/2026-*`.
- `config/impact_decals.json` now is expanded (blood/gore/bulletHoles/worldCracks) and still has top-level `enabled:true` and `explosionMarks.enabled:true`; the fingerprint change from `6989:f3972049c898b0c9` to `7275:ee85c041a998a1cd` tracks that expansion, not a disabled mark.
- relevant source is clean in the working tree: `git status --porcelain` is empty for `src/effects`, `src/network/server-projectiles.cpp`, `src/network/multiplayer-projectiles.cpp`, `src/combat/weapon-rocket-launcher.cpp`, `src/pobjects/persistent-physics.cpp`, `config/impact_decals.json`, `config/weapons/rocket_launcher/config.json`.
- `brain_check.build_resource_gaps` lists three `missing_build_resource_measurement` gaps for attempts `game-dll-20261204T191419541019Z-a618b5` (25.4 s), `...T183416400586Z-a50b33` (36.1 s), `...T181252248927Z-a2f288` (39.7 s); all `state=completed` but missing matched-prebuild baseline, host commit-charge/limit, and journal-aligned mode/frame metrics. Global build-sampling gaps, not a decal-placement cause.

## Inference / uncertainty

- Source/build containment is solid for generation 1033, and the new live base proves current-generation rocket terminals still occur (61 world / 8 actor / 4 lifetime) with the mark config enabled.
- The absence of decal spawn/render is exactly explained by the default-off tracer (both emits are inside `if (gHitFxTraceEnabled)`), so the journals still cannot distinguish correct suppression from a skipped/broken mark path. This is a tracer-coverage gap, not evidence of correctness.
- The user-reported symptom is the LOCAL predicted-rocket actor/open-air case. It remains unexercised: all observed terminals in 143456 are `process:server` (NPC/replicated), and with every resolver sample now pruned, the repository currently holds no `rocket.impact-mark.resolved` evidence at all. This is weaker than review 758 (7 world-hit samples) purely because of retention.

## Contrary evidence / scope risks

- `src/combat/weapon-rocket-launcher.cpp:94 findNearestWorldSurface` still uses `constexpr float maxDistance = 8.0f;` and applies that nearest static triangle as the mark position for actor impacts; `rocket.impact-mark.resolved` records `nearest_world_surface_distance_m`/`mark_surface`. A midair actor hit within 8 m of a wall/ceiling can still place a mark on that unrelated surface; the network path suppresses actor marks. The two modes differ and this float-prone local path is unproven.
- `src/pobjects/persistent-physics.cpp:403 doExplosion` still calls `spawnExplosionFx(pos, obj.weaponId, obj.ownerName)` with default `spawnMark=true` and default +Z normal; the grenade/persistent explosion path is outside this gate and can still float on an in-air explosion.
- Acceptance says every mark sits flush; the implemented network behavior suppresses actor/open-air marks rather than anchoring them. Human review should confirm suppression is the intended outcome, not a second defect.
- Retention destroys the only resolver evidence between sweeps. Any future proof base must be copied out of `logs/` immediately, or the next review will again find zero samples.
- The live run 143456 has a client journal whose server-role lines span several PIDs and whose `run.json` lists only server-01; its exact client/server/EXE binding has minor identity noise, but the `game.generation.activated` event pins the game DLL to generation 1033.

## Next discriminating check (cold handoff)

1. Produce ONE trace-enabled run on generation >=1033 (prefer 1033). Cheapest: re-run the surviving `20261204_143456` vehicle-freeplay rocket scenario (or the `20261204_191721` profile) through the root dev-loop with `hitfx_trace 1` in the client agent-command queue. Do not modify the currently live 143456 process; ask its owner to append the command before firing. IMMEDIATELY copy the client journal out of `logs/` to a durable path.
2. In that exact client journal require: each rocket `explode-world` (stepType=2) yields `impact_decal.spawn` kind `explosion_mark` plus `impact_decal.render_submitted` with the same `decal_id`; `explode-player`/`explode-lifetime` yield no `explosion_mark` decal id and no render submission; spawn position/normal finite and the world-hit normal not the +Z default.
3. Separately fire the local player rocket at a wall, at an actor in open air, and into open air, requiring `rocket.impact-mark.resolved` with `impact_surface=actor` and either `mark_applied=false`/`mark_surface=none_within_8m` or a `nearest_world_surface_distance_m` consistent with a truly adjacent surface plus a visibly flush mark. A mark anchored to a surface >0 m from a midair actor is the float defect.
4. Capture multi-angle visuals of the world-hit mark and the actor case. Record run_id, `game_generation=1033`, DLL identity, and event line numbers; preserve the journal copy.
5. Repair `task-proof-9d05ae9ca4ff` only from that pinned, non-zero-generation, trace-enabled journal; otherwise leave it unproven. Do not close on compilation, shockwave FX, or the current contradictory record.

Verdict: inconclusive - gen-1033 gate present; new live gen-1033 base has 61 world / 8 actor / 4 lifetime rocket terminals with marks enabled but tracing off; ALL prior resolver samples are now pruned so no `rocket.impact-mark.resolved` evidence survives; local actor/open-air path unproven.

## Scheduled independent review

### 2026-12-05T23:48:59.886Z — dashboard-stale-attempt

A bounded independent review was queued as wake wake-a23f31dd9baa after 1369 completed work sessions (trigger=sync). The review is pending; this scheduling event is not evidence that the issue is fixed. The reviewer is instructed to append evidence, counterevidence, and a next check.

## Scheduled independent review

### 2026-12-06T00:25:02.381Z — rl-physics-handoff

A bounded independent review was queued as wake wake-28ed3783af5a after 1374 completed work sessions (trigger=work_end). The review is pending; this scheduling event is not evidence that the issue is fixed. The reviewer is instructed to append evidence, counterevidence, and a next check.

## Review (inconclusive - gen-1053 gate present; newest gen-1048 base has rocket terminals but tracing off and no client-predicted actor; all resolver samples pruned; proof record self-contradictory)

### 2026-12-06T00:31:39.468Z — issue-review-sweeper

Reviewer: issue-review-sweeper

Independent bounded review by issue-review-sweeper (read-only; no source edit, build, run, lease, closure, or fix claimed). Reviewer wake wake-28ed3783af5a, 2026-12-06T00:25Z UTC. Prior reviews ids 57, 211, 301, 404, 459, 507, 568, 638, 710, 734, 758, 835 are preserved; this is append-only.

## Observed facts

- Readiness complete: `missing=[]`, `ready=true`, `score=10`, `state=in_review`, 1 active task `rocket-impact-placement-proof`. No fix is proven.
- Proof record `task-proof-9d05ae9ca4ff` (task_proofs row id 39) is UNCHANGED and still self-contradictory: `status=runtime_proven`, `result=unproven`, `verified_utc=""`, `build_id=""`, `game_generation=0`, `run_id=20261121_000922`, journal `logs/2026-11-21/20261121_000922/client-01/events.jsonl`. `Test-Path logs/2026-11-21` is False; the logs tree has both `MM-DD-YYYY` and `YYYY-MM-DD` roots but neither contains that run. Its predicate is `impact_decal.render_submitted` on `decal_id`. This record is not evidence.
- Current build: `build/game/current.json` `generation=1053`, `status=ok`, `dll=build\\game\\generation-1053\\game-g1053.dll`, `code_hash=aaae1fcc5482842f1a9965dbdb42570a2e76a9fb372f053e76356944e8214d87`, `revision=1e1665d2...`, generated `2026-12-06T00:18:56Z`; change report `src/vehicles/vehicle-system.cpp` only; `total_seconds=29.328`, worker capacity dropped to 1 for `memory_aware_jobs` (available_ram_mb 4582.4 -> 3872.8, cpu 78.8-89.3%).
- The world-only gate is contained in the generation-1053 snapshot `.dev/build-snapshots/game-dll-20261206T001826582264Z-b76936/source`: `src/network/server-projectiles.cpp:748 packet.reserved[0] = std::strcmp(impactType, "world") == 0 ? 1 : 0;`; `src/network/multiplayer-projectiles.cpp:1330/1359/1365 ... event->reserved[0] != 0`; `hasWorldImpactAnchor` at 2559-2563. Tracing still defaults off: `src/effects/hit-effects.cpp:34 bool gHitFxTraceEnabled = false;`.
- Trace emits remain fully tracer-gated in the current tree: `impact_decal.spawn` only inside `if (gHitFxTraceEnabled)` at `src/effects/effect-part.cpp:440` (emit 447); `impact_decal.render_submitted` only inside `if (gHitFxTraceEnabled && !decal.firstDrawTraced ...)` at `src/effects/effect-part-render.cpp:903` (emit 909). The decal is pushed into `mSurfaceDecals` before the trace gate, so absent spawn/render events do not prove absent decals.
- NEW newest relevant journal: run `20261205_235042`, client-01 pid 26372 (run.json state `stale`, last event `2026-12-05T23:53:18Z`, uptime 2216 s). Client journal line 3 pins game DLL `build\\game\\generation-1048\\game-g1048.dll` (abi 2). Across `client-01/events-0001.jsonl`: 14 `rocket_launcher` `explode-world` (stepType=2), 2 `explode-player` (stepType=4), 0 `explode-lifetime`; 21 `explosion.shockwave.spawn`; 1 `impact_decals.config_read` (enabled). Despite that: 0 `rocket.impact-mark.resolved`, 0 `impact_decal.spawn`, 0 `impact_decal.render_submitted`, 0 `hitfx_trace`, 0 `explosion_mark`. All sampled terminals are `process":"server"` (pid 24844), i.e. replicated/NPC, not client-predicted.
- Across ALL existing `logs/` roots: `rg --no-ignore -l` returns ZERO matches for `rocket.impact-mark.resolved`, `impact_decal.spawn`, `impact_decal.render_submitted`, and `hitfx_trace`. Retention has again destroyed every prior resolver sample (world-hit or otherwise); no trace-enabled run has ever been captured.
- `config/impact_decals.json` still has top-level `"enabled": true` (line 2) and `explosionMarks.enabled: true` with radius 4.0 (lines 255-257).
- Working tree `git status --porcelain` is NOT fully clean: `src/effects/effect-part-render.cpp` is modified (uncommitted, not mine). The diff adds `#include "perf/perf-spike.h"` and `MIMITA_PERF_SCOPE("EffectPartSystem::Render")` / `MIMITA_PERF_SCOPE("EffectPartSystem::Decals")`. This is performance instrumentation only; it does not change decal placement, the mark config, the world-only gate, or the trace gate. `src/effects/*` otherwise, `src/network/server-projectiles.cpp`, `src/network/multiplayer-projectiles.cpp`, `src/combat/weapon-rocket-launcher.cpp`, `src/pobjects/persistent-physics.cpp`, `config/impact_decals.json`, and `config/weapons/rocket_launcher/config.json` are clean.
- `evidence-watch.py list --json` shows 2 processes: client 26372 (`20261205_235042`, stale ~34 min) and server 24844 (payload, `mimita-pipes`, 1 NPC). No live trace-enabled decal run is present.
- `brain_check.build_resource_gaps` lists three NEW `missing_build_resource_measurement` gaps, all `state=completed`, `status=captured`: `game-dll-20261206T001826582264Z-b76936` (29.906 s), `...001234554735Z-62dfb3` (32.703 s), `...000405324982Z-4ae14d` (93.281 s); each missing `matched_prebuild_resource_baseline`, `host_commit_charge_and_limit`, and `journal_aligned_live_mode_workload_and_frame_tick_metrics`. These are global build-sampling gaps, not a decal-placement cause; recorded once on the resource-evidence issue.

## Inference / uncertainty

- Source/build containment is solid for generation 1053, and the new gen-1048 base confirms current-ish rocket terminals still occur (14 world / 2 player) with the mark config enabled.
- The absence of decal spawn/render is exactly explained by the default-off tracer; the journals still cannot distinguish correct suppression from a skipped/broken mark path. This is a tracer-coverage gap, not evidence of correctness.
- The user-reported symptom is the LOCAL predicted-rocket actor/open-air case. It remains unexercised: every observed terminal is `process:server`, and there are now zero `rocket.impact-mark.resolved` samples anywhere.
- The proof record remains self-contradictory and is not evidence either way.

## Contrary evidence / scope risks

- `src/combat/weapon-rocket-launcher.cpp` `findNearestWorldSurface` still uses an 8.0 m AABB and applies that nearest static triangle as the mark position for actor impacts; a midair actor hit within 8 m of a wall/ceiling can still anchor a mark to unrelated geometry. The network path suppresses actor marks; the two modes differ and this float-prone local path is unproven.
- `src/pobjects/persistent-physics.cpp:403 doExplosion` still calls `spawnExplosionFx(pos, obj.weaponId, obj.ownerName)` with default `spawnMark=true` and default +Z normal; the grenade/persistent explosion path is outside this gate and can still float on an in-air explosion.
- Acceptance says every mark sits flush; the implemented network behavior suppresses actor/open-air marks rather than anchoring them. Human review should confirm suppression is the intended outcome, not a second defect.
- The uncommitted `src/effects/effect-part-render.cpp` perf instrumentation touches a render-owner file. It is not the fix and should not be mistaken for one; if it lands it needs its own build note and does not advance decal proof.
- Retention destroys resolver evidence between sweeps; any future proof base must be copied out of `logs/` immediately.

## Next discriminating check (cold handoff)

1. Produce ONE trace-enabled run on generation >=1053 (prefer 1053) through the root dev-loop with `hitfx_trace 1` in the client agent-command queue; keep `impact_decals.config_read` enabled. Do not control the stale 26372 process. IMMEDIATELY copy the client journal out of `logs/` to a durable path.
2. In that exact client journal require: each rocket `explode-world` (stepType=2) yields `impact_decal.spawn` kind `explosion_mark` plus `impact_decal.render_submitted` with the same `decal_id`; `explode-player`/`explode-lifetime` yield no `explosion_mark` decal id and no render submission; spawn position/normal finite and the world-hit normal not the +Z default.
3. Separately fire the local player rocket at a wall, at an actor in open air, and into open air, requiring `rocket.impact-mark.resolved` with `impact_surface=actor` and either `mark_applied=false`/`mark_surface=none_within_8m` or a `nearest_world_surface_distance_m` consistent with a truly adjacent surface plus a visibly flush mark. A mark anchored to a surface >0 m from a midair actor is the float defect.
4. Capture multi-angle visuals of the world-hit mark and the actor case. Record run_id, `game_generation=1053`, DLL `code_hash=aaae1fcc...`, and event line numbers; preserve the journal copy.
5. Repair `task-proof-9d05ae9ca4ff` only from that pinned, non-zero-generation, trace-enabled journal; otherwise leave it unproven. Do not close on compilation, shockwave FX, or the current contradictory record.

Verdict: inconclusive - gen-1053 gate present; newest gen-1048 base has 14 world / 2 player rocket terminals with marks enabled but tracing off and no client-predicted actor sample; all resolver samples are pruned; the proof record remains self-contradictory; an unrelated perf instrumentation edit is dirty in the render-owner file.

## Scheduled independent review

### 2026-12-07T02:25:32.699Z — daily-review-20261207

A bounded independent review was queued as wake wake-b259c4b63a15 after 1633 completed work sessions (trigger=sync). The review is pending; this scheduling event is not evidence that the issue is fixed. The reviewer is instructed to append evidence, counterevidence, and a next check.

## Review (inconclusive - gen-1092 gate present; newest gen-1088 base 486 world/75 player/3223 lifetime terminals with tracing off and no client-predicted sample; all resolver samples pruned; proof record self-contradictory)

### 2026-12-07T02:30:20.248Z — issue-review-sweeper

Reviewer: issue-review-sweeper

Independent bounded review by issue-review-sweeper (read-only; no source edit, build, run, lease, closure, or fix claimed). Reviewer wake wake-b259c4b63a15, 2026-12-07T02:25Z UTC. Prior reviews ids 57, 211, 301, 404, 459, 507, 568, 638, 710, 734, 758, 835, 882 are preserved; this is append-only.

## Observed facts

- Readiness complete: `missing=[]`, `ready=true`, `score=10`, state `in_review`, 1 active task `rocket-impact-placement-proof`. No fix is proven.
- Proof record `task-proof-9d05ae9ca4ff` (row id 39) is UNCHANGED and still self-contradictory: `status=runtime_proven`, `result=unproven`, `verified_utc=""`, `build_id=""`, `game_generation=0`, `run_id=20261121_000922`, journal `logs/2026-11-21/20261121_000922/client-01/events.jsonl`. The retained logs roots are `2026-12-06`, `2026-12-05` and `12-06-2026`; no `2026-11-21` run exists. Its predicate is `impact_decal.render_submitted` on `decal_id`. This record is not evidence.
- Current build: `build/game/current.json` `generation=1092`, `status=ok`, `dll=build\\game\\generation-1092\\game-g1092.dll`, `code_hash=91e441a40e180d394fecedae16d37a24ccc5aaa4d1596b007795221709046ea8`, `revision=6963dee4...`, generated `2026-12-06T23:20:41Z`; change report `src/vehicles/vehicle-system.cpp` only.
- The world-only gate is contained in the gen-1092 snapshot `.dev/build-snapshots/game-dll-20261206T232010791995Z-a00735/source`: `src/network/server-projectiles.cpp:844 packet.reserved[0] = std::strcmp(impactType, "world") == 0 ? 1 : 0;`; `src/network/multiplayer-projectiles.cpp` `hasWorldImpactAnchor` at 2559-2563. Tracing still defaults off: `src/effects/hit-effects.cpp:34 bool gHitFxTraceEnabled = false;`.
- Trace emits remain fully tracer-gated in the current tree: `impact_decal.spawn` only inside `if (gHitFxTraceEnabled)` at `src/effects/effect-part.cpp:440`; `impact_decal.render_submitted` only inside `if (gHitFxTraceEnabled && !decal.firstDrawTraced ...)` at `src/effects/effect-part-render.cpp:912`; command `hitfx_trace [0|1]` at `src/effects/hitfx-commands.cpp:196-197`. The decal is pushed into `mSurfaceDecals` before the trace gate, so absent spawn/render events do not prove absent decals.
- NEW newest rocket base: run `20261206_190303`, client-01 (artifact `2026-12-06T19:03:00.569282Z`, journal pins `game-g1088.dll`, mode "Vehicle Arena - Rocket League Free Play", map `rl_arena`, last event `2026-12-06T23:13:46Z`; ~2.1 GB across `events-0065.jsonl`, `events-0066.jsonl`, `events.jsonl`). Counts: 486 `rocket_launcher` `explode-world` (stepType=2), 75 `explode-player` (stepType=4), 3223 `explode-lifetime` (stepType=7), ALL with `"process":"server"` (replicated, not client-predicted); 577 `explosion.shockwave.spawn`; 5 `impact_decals.config_read`. Despite that: 0 `rocket.impact-mark.resolved`, 0 `impact_decal.spawn`, 0 `impact_decal.render_submitted`, 0 `hitfx_trace`.
- Across ALL existing `logs/` roots, `rg --no-ignore -l` returns ZERO matches for `rocket.impact-mark.resolved`, `impact_decal.spawn`, `impact_decal.render_submitted`, and `hitfx_trace`. Retention has again destroyed every earlier resolver base; no trace-enabled run has ever been captured, and no retained agent-command queue contains `hitfx_trace`.
- `config/impact_decals.json` still has top-level `"enabled": true` (line 2) and `explosionMarks.enabled: true` (line 5).
- One live process is registered: server run `20261206_231402` (pid 13052, vehicle_freeplay `rl_arena`, 1 NPC, journal under `logs/2026-12-06/20261206_231347/server-01`). Its journal contains zero `rocket_launcher` stepType terminals, so it is not a decal base. I only read it; I did not control or adopt it.
- Working tree is clean for the relevant paths: `git status --porcelain` is empty for `src/effects`, `src/network/server-projectiles.cpp`, `src/network/multiplayer-projectiles.cpp`, `src/combat/weapon-rocket-launcher.cpp`, `src/pobjects/persistent-physics.cpp`, `config/impact_decals.json`, and `config/weapons/rocket_launcher/config.json`.
- `brain_check.build_resource_gaps` lists three `missing_build_resource_measurement` gaps for attempts `game-dll-20261206T232010791995Z-a00735` (31.65 s), `...T231149637884Z-769fb1` (45.86 s), `...T224923970688Z-8a8000` (53.345 s); all `state=completed` but missing matched-prebuild baseline, host commit-charge/limit, and journal-aligned mode/frame metrics. All three gap keys are already recorded in issue-136d4553ff92 (and the resource-use issue b9edd402e658); no duplicate was appended. They are global build-sampling gaps, not a decal-placement cause.

## Inference / uncertainty

- Source/build containment is solid for generation 1092, and the newest gen-1088 base confirms rocket terminals and client shockwave FX still occur with the mark config enabled.
- The absence of decal spawn/render is exactly explained by the default-off tracer; the journals still cannot distinguish correct suppression from a skipped or broken mark path. This is a tracer-coverage gap, not evidence of correctness.
- The user-reported symptom is the LOCAL predicted-rocket actor/open-air case. It remains unexercised: every observed terminal in the newest base is `process:server`, and there are zero surviving resolver samples anywhere.
- The proof record remains self-contradictory and is not evidence either way.

## Contrary evidence / scope risks

- `src/combat/weapon-rocket-launcher.cpp:94 findNearestWorldSurface` still uses `constexpr float maxDistance = 8.0f;` and applies that nearest static triangle as the mark position for actor impacts at `:158`; a midair actor hit within 8 m of a wall/ceiling can anchor a mark to unrelated geometry. The network path suppresses actor marks; the two modes differ and this float-prone local path is unproven.
- `src/pobjects/persistent-physics.cpp:403 doExplosion` still calls `spawnExplosionFx(pos, obj.weaponId, obj.ownerName)` with default `spawnMark=true` and default +Z normal; the grenade/persistent explosion path is outside this gate and can still float on an in-air explosion.
- Acceptance says every mark sits flush; the implemented network behavior suppresses actor/open-air marks rather than anchoring them. Human review should confirm suppression is the intended outcome, not a second defect.
- Retention destroys resolver evidence between sweeps; any future proof base must be copied out of `logs/` immediately.

## Next discriminating check (cold handoff)

1. Produce ONE trace-enabled run on generation >=1092 (prefer 1092) through the root dev-loop with `hitfx_trace 1` in the client agent-command queue; keep `impact_decals.config_read` enabled. IMMEDIATELY copy the client journal out of `logs/` to a durable path.
2. In that exact client journal require: each rocket `explode-world` (stepType=2) yields `impact_decal.spawn` kind `explosion_mark` plus `impact_decal.render_submitted` with the same `decal_id`; `explode-player`/`explode-lifetime` yield no `explosion_mark` decal id and no render submission; spawn position/normal finite and the world-hit normal not the +Z default.
3. Separately fire the local player rocket at a wall, at an actor in open air, and into open air, requiring `rocket.impact-mark.resolved` with `impact_surface=actor` and either `mark_applied=false`/`mark_surface=none_within_8m` or a `nearest_world_surface_distance_m` consistent with a truly adjacent surface plus a visibly flush mark. A mark anchored to a surface >0 m from a midair actor is the float defect.
4. Capture multi-angle visuals of the world-hit mark and the actor case. Record run_id, `game_generation=1092`, DLL `code_hash=91e441a4...`, and event line numbers; preserve the journal copy.
5. Repair `task-proof-9d05ae9ca4ff` only from that pinned, non-zero-generation, trace-enabled journal; otherwise leave it unproven. Do not close on compilation, shockwave FX, or the current contradictory record.

Verdict: inconclusive - gen-1092 gate present; newest gen-1088 base has 486 world / 75 player / 3223 lifetime rocket terminals and 577 client shockwaves but tracing off and only server-process terminals; all resolver samples remain pruned; the proof record remains self-contradictory.

## Scheduled independent review

### 2026-12-10T05:15:22.200Z — creator-studio-luau-world-cont

A bounded independent review was queued as wake wake-790b3ec28489 after 1901 completed work sessions (trigger=work_end). The review is pending; this scheduling event is not evidence that the issue is fixed. The reviewer is instructed to append evidence, counterevidence, and a next check.

## Review (inconclusive - gen-1173 gate present; new gen-1124 base 20261208_171924 has first surviving resolver samples since 1013 (3 exact world hits) but hitfx tracing never enabled anywhere; newest gen-1173 base 051209 has 29/11/3 terminals, 0 decal; local actor/open-air unproven; proof record self-contradictory)

### 2026-12-10T05:18:40.938Z — issue-review-sweeper

Reviewer: issue-review-sweeper

Independent bounded review by issue-review-sweeper (read-only; no source edit, build, run, lease, closure, or fix claimed). Reviewer wake wake-790b3ec28489, 2026-12-10T05:15Z UTC. Prior reviews ids 57, 211, 301, 404, 459, 507, 568, 638, 710, 734, 758, 835, 882, 1013 are preserved; this is append-only (14 prior reviews confirmed in brain.db).

## Observed facts

- Readiness complete: `missing=[]`, `ready=true`, `score=10`, state `in_review`, 1 active task `rocket-impact-placement-proof`. No fix is proven.
- Proof record `task-proof-9d05ae9ca4ff` (row id 39) is UNCHANGED and still self-contradictory: `status=runtime_proven`, `result=unproven`, `verified_utc=""`, `build_id=""`, `game_generation=0`, `run_id=20261121_000922`, journal `logs/2026-11-21/20261121_000922/client-01/events.jsonl`, predicate `impact_decal.render_submitted` on `decal_id`. Retained logs roots are now `12-05-2026`..`12-10-2026` and `2026-12-08`/`2026-12-09`/`2026-12-10`; no `2026-11-21` run exists. This record is not evidence.
- Current build: `build/game/current.json` `generation=1173`, `status=ok`, `dll=build\game\generation-1173\game-g1173.dll`, `code_hash=bb707aabb397931e3b129f0a71e1fd596745c2b0c63eb1b6ede1b29f349680aa`, `revision=d740eb2f...`, generated `2026-12-10T05:07:47Z`, changed source `src/luau/luau-script-host.cpp` only.
- World-only gate contained in gen-1173 snapshot `.dev/build-snapshots/game-dll-20261210T050715990229Z-44f2b5/source`: `src/network/server-projectiles.cpp:845 packet.reserved[0] = std::strcmp(impactType, "world") == 0 ? 1 : 0;`; `src/network/multiplayer-projectiles.cpp:1331/1360/1366 event->reserved[0] != 0`; `hasWorldImpactAnchor` at 2570. Tracing still defaults off: `src/effects/hit-effects.cpp:34 bool gHitFxTraceEnabled = false;`.
- Tracer gating re-verified in current tree: decal is pushed into `mSurfaceDecals` at `src/effects/effect-part.cpp:435/437` BEFORE the trace gate at `:440`; `impact_decal.spawn` emitted at `:447` only inside `if (gHitFxTraceEnabled)`. `impact_decal.render_submitted` only inside `if (gHitFxTraceEnabled && !decal.firstDrawTraced ...)` at `src/effects/effect-part-render.cpp:912` (emit `:918`). Absent spawn/render events therefore do not prove absent decals.
- NEW surviving resolver samples since review 1013 (which found zero): run `20261208_171924` `client-01/events-0002.jsonl` contains the ONLY `rocket.impact-mark.resolved` file surviving anywhere in `logs/` — 3 events (2026-12-08T17:46:50Z/51Z/53Z), all `impact_surface=world_triangle`, `mark_surface=static_world_triangle`, `mark_applied=true`, `nearest_world_surface_distance_m=-1.0`, `impact_position == mark_position` (triangles 15568, 1991, 15611). Same run across surviving files: 280 `explode-world`, 28 `explode-player`, 0 `explode-lifetime`, 349 `explosion.shockwave.spawn`, 2 `impact_decals.config_read`; 0 `impact_decal.spawn`/`render_submitted`/`hitfx_trace`. Sampled terminals are `"process":"server"`. Only that run's `client-01` journals + `dev-loop/events.jsonl` + `run.json` survive (no `server-01` directory). Generation pin: `events-0002.jsonl` mentions only `generation-1124`, and `events-0001.jsonl` probe loads `generation-1124/game-g1124.dll` at 17:19:25Z — inference: gen 1124, no swap string in that segment.
- NEW current-generation base: run `20261210_051209` (stopped, `npc_waves_respawn_test`, `npcwavesv2`, profile `tdm-validation`) pinned `game_generation=1173`, `game_dll_sha256=bb707aab...` matching current.json. Counts: 29 `explode-world`, 11 `explode-player`, 3 `explode-lifetime`, 44 `explosion.shockwave.spawn`, 1 `impact_decals.config_read`, 604 `rocket_launcher` lines; 0 `rocket.impact-mark.resolved`, 0 `impact_decal.spawn`, 0 `impact_decal.render_submitted`, 0 `hitfx_trace`, 0 `explosion_mark`.
- Live run `20261210_042939` (client pid 25928 / server pid 24740, `vehicle_freeplay` `rl_arena`, online at inspection): both processes activated gen 1173 at 2026-12-10T05:07:49Z; 4 `impact_decals.config_read`; but 0 `rocket_launcher`/`explode-*` lines at inspection (~05:15Z), so not a placement base. Its client agent-command queue contains no `hitfx_trace` (rg exit 1). I only read it; I did not control or adopt it.
- Across ALL retained `logs/`: still 0 `impact_decal.spawn`, 0 `impact_decal.render_submitted`, 0 `hitfx_trace`. No trace-enabled run has ever been captured. Retention again removed the gen-1088 base cited by review 1013 (`2026-12-06` root gone; roots now start at `12-05-2026`).
- `config/impact_decals.json` still top-level `"enabled": true` (line 2) and `explosionMarks.enabled: true` (line 5).
- Relevant paths clean in working tree (`git status --porcelain` empty for `src/effects`, gate/network files, `weapon-rocket-launcher.cpp`, `persistent-physics.cpp`, `config/impact_decals.json`, rocket config); tree overall has 288 dirty entries not mine — not claimed here.
- `brain_check.build_resource_gaps`: three Dec-10 `missing_build_resource_measurement` gaps, all `completed`/`captured` missing matched-prebuild baseline, host commit-charge/limit, journal-aligned metrics: `game-dll-20261210T050715990229Z-44f2b5` (32.979 s), `...T044633075979Z-f0a429` (204.299 s), `...T041612068175Z-79a241` (1082.703 s). Each gap_key is already recorded (44f2b5/f0a429 in issue-5534074d9309 review; 79a241 in issue-974d8f7035f5 evidence/reviews, messages msg-622eb396b86f/msg-a237244de9a5) — verified in brain.db, no duplicate appended. Global build-sampling gaps, not a decal-placement cause.

## Inference / uncertainty

- Source/build containment is solid for gen 1173, and the 3 new gen-1124 resolver samples again show direct world hits anchor exactly (no nearest-surface offset), consistent with no floating for world hits.
- Absence of decal spawn/render is exactly explained by the default-off tracer; journals still cannot distinguish correct suppression from a skipped/broken mark path. The proof predicate event itself is tracer-gated, so a default run can never satisfy it.
- The reported symptom is the LOCAL predicted-rocket actor/open-air case. It remains unexercised: every surviving resolver sample is `world_triangle`; no `impact_surface=actor` sample exists anywhere.

## Contrary evidence / scope risks

- `src/combat/weapon-rocket-launcher.cpp:94 findNearestWorldSurface` still `constexpr float maxDistance = 8.0f;` and `:158` applies that nearest static triangle as mark position for actor impacts. A midair actor hit within 8 m of a wall/ceiling can anchor a mark to unrelated geometry; network path suppresses actor marks. Two modes differ; float-prone local path unproven.
- `src/pobjects/persistent-physics.cpp:403 doExplosion` still `spawnExplosionFx(pos, obj.weaponId, obj.ownerName)` with default `spawnMark=true` and default +Z normal; grenade/persistent path outside this gate can still float in-air.
- Acceptance says every mark sits flush; implemented network behavior suppresses actor/open-air marks rather than anchoring them. Human review should confirm suppression is intended, not a second defect.
- Retention: run 171924 already lost its server journal; the 3 resolver samples will prune likewise. Any proof base must be copied out of `logs/` immediately.

## Next discriminating check (cold handoff)

1. Produce ONE trace-enabled run on generation >=1173 (prefer 1173) through the root dev-loop with `hitfx_trace 1` in the client agent-command queue; keep `impact_decals.config_read` enabled. IMMEDIATELY copy the client journal out of `logs/` to a durable path. (Cheapest trigger: re-run the `20261210_051209` npc-waves/tdm-validation profile that already yields rocket terminals.)
2. In that exact client journal require: each rocket `explode-world` (stepType=2) yields `impact_decal.spawn` kind `explosion_mark` plus `impact_decal.render_submitted` with the same `decal_id`; `explode-player`/`explode-lifetime` yield no `explosion_mark` decal id and no render submission; spawn position/normal finite and world-hit normal not the +Z default.
3. Separately fire the local player rocket at a wall, at an actor in open air, and into open air, requiring `rocket.impact-mark.resolved` with `impact_surface=actor` and either `mark_applied=false`/`mark_surface=none_within_8m` or a `nearest_world_surface_distance_m` consistent with a truly adjacent surface plus a visibly flush mark. A mark anchored to a surface >0 m from a midair actor is the float defect.
4. Capture multi-angle visuals of world-hit mark and actor case. Record run_id, `game_generation=1173`, DLL sha256 `bb707aab...`, event line numbers; preserve journal copy.
5. Repair `task-proof-9d05ae9ca4ff` only from that pinned, non-zero-generation, trace-enabled journal; otherwise leave it unproven. Do not close on compilation, shockwave FX, or the current contradictory record.

Verdict: inconclusive - gen-1173 gate present; new gen-1124 base (20261208_171924) gives first surviving resolver samples since review 1013 (3 exact world hits; 280 world/28 player terminals) but hitfx tracing has still never been enabled anywhere; newest gen-1173 base (20261210_051209) has 29/11/3 terminals with 0 resolver/decal; local actor/open-air unproven; proof record remains self-contradictory.
