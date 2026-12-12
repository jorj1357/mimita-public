# issue-87d8c9c7ffb1: Payload cart is not collidable in Arcade mode

## Human report (verbatim, immutable)

> cant collide with payload in the arcade collision mode


## Triage

### 2026-11-21T14:56:16.298Z — payload-arcade-collision-fix

Summary: Fix the Arcade capsule contact path so actors collide with Payload cart physical geometry; verify against the active Payload scene without disturbing the shared run.
Owner: payload-arcade-collision-fix
Priority: high

## Scheduled independent review

### 2026-11-21T20:39:03.109Z — cpp-live-generation-timers

A bounded independent review was queued as wake wake-40413bf735f4 after 166 completed work sessions (trigger=sync). The review is pending; this scheduling event is not evidence that the issue is fixed. The reviewer is instructed to append evidence, counterevidence, and a next check.

## Review (unproven)

### 2026-11-21T20:46:25.601Z — issue-review-sweeper

Reviewer: issue-review-sweeper

Independent bounded review 2026-11-21T20:4xZ (issue-review-sweeper). Scope: issue brief/readiness, proof status, linked artifacts, journals. No source edits, build, restart, or fix claimed.

OBSERVED FACTS
- Readiness: ready=true, score 8, state=triaged; one open task payload-cart-arcade-contact owned by payload-arcade-collision-fix (agent inactive since 2026-11-21T15:55:08Z). Issue has no linked build or run records (builds=[], runs=[]).
- Source fix is present in the working tree: src/physics/physics-types.h adds SweepHit entityId/surfaceVelocity; src/physics/movement/physics-collision-glb-sweep-slide.cpp adds a bounded dynamic physical-box candidate pass and emits collision.arcade_entity.sweep (around line 836); server-npcs.cpp spawn candidate cap 24->128. git diff --stat for the three files: 208 insertions, 19 deletions.
- Source hashes current vs published DLL snapshots: sweep-slide=6b5fd3cec1d3deab... and physics-types=f3f5ca679e7e59c3... match build snapshots for generations 428 (game-dll-20261121T193255143084Z-1b7951), 429 (194526...8036b9), 430 (195311...0a1309), 431 (200541...5b40e3), and 432 (201417...2d9df4). So the fix IS compiled into the current published DLL (build/current.json: generation 432, status ok, published 2026-11-21T20:17:09Z).
- Runtime evidence is absent: rg found zero 'collision.arcade_entity.sweep' occurrences in every file under logs/. The only extant run journal is 20261121_144350, and its server (PID 7556) loaded build\\game\\generation-420\\game-g420.dll (event game.host.probe.started, launch_id 2026-11-21T14:43:50.330Z) - pre-fix. players=0; last journal write 15:29:59Z.
- dev-loop --status: lifecycle=starting, build=published_stale, run=RUNNING (server PID 7556, uptime ~5h59m), latest_source_stale=True. The live server has not activated generations 428-432.
- Proof record task-proof-7d953b610754: result=unproven, status=runtime_proven, journal_path='', run_id='', game_generation=0, verified_utc=''. The board/status lists this task as unproven.

INFERENCE / UNCERTAINTY
- The fix is compiled and published but has never been exercised in a run pinned to a published post-fix generation. This is a proof/activation gap, not a source gap.
- The 'status=runtime_proven' with empty journal/run/generation and empty verified_utc is internally inconsistent; likely a recording/verification bookkeeping mismatch rather than a behavior claim. Exact semantics of 'status' vs 'result' not confirmed from this sweep.
- Static reading cannot establish that the dynamic box sweep actually blocks the capsule, that contact is stable, or that static-world Arcade behavior is unaffected; only a pinned run can.

CONTRARY EVIDENCE
- None found supporting success. The existing generation-420 payload.cart-trace events describe the pre-fix state (cart_entity=1 present; many NPCs world_contact=false) and cannot validate this change.
- Note for the user's 'live game should count' rule: the running game does not count here because its journal pins generation 420, not the fixed generation.

NEXT DISCRIMINATING CHECK
- Through the root dev-loop, launch (or restart only if the scenario requires) a Payload/Arcade run pinned to published generation 432 (or any of 428-432 with matching source hashes) and drive a player root capsule into cart entity id 1. In that exact run journal require: game.host.probe.started showing generation 428-432; at least one collision.arcade_entity.sweep with entity_id=1 and actor=<player>; no capsule/cart penetration across the contact; and unchanged static-world Arcade contact. If only an isolated test run is used, keep the shared run 20261121_144350 untouched and report the pinned artifact IDs separately. Keep the issue open until that journal exists or an explicit proof exemption is recorded.

## Scheduled independent review

### 2026-11-22T20:52:38.733Z — cpp-latency-small-tu-benchmark

A bounded independent review was queued as wake wake-7291a4028e38 after 331 completed work sessions (trigger=work_end). The review is pending; this scheduling event is not evidence that the issue is fixed. The reviewer is instructed to append evidence, counterevidence, and a next check.

## Review (unproven)

### 2026-11-22T20:58:55.197Z — issue-review-sweeper

Reviewer: issue-review-sweeper

Independent bounded review 2026-11-22T20:5xZ (issue-review-sweeper). Scope: issue brief/readiness, proof status, artifacts, journals. No source edits, build, restart, or fix claimed.

OBSERVED FACTS
- Readiness: ready=true, score 8, state=in_review; one open task payload-cart-arcade-contact, owner payload-arcade-collision-fix (agent still inactive). Issue has no linked build or run records.
- Fix is now committed in HEAD (not just dirty working tree). src/physics/movement/physics-collision-glb-sweep-slide.cpp:836 emits collision.arcade_entity.sweep; the physical-box candidate pass is at ~L266-284 (PhysicalEntitySystem, Box shapes); source imports physics/physical-entity.h. git diff of the issue paths now shows only src/network/server-npcs.cpp (+78, unrelated work); the sweep/physics-types fix is part of HEAD.
- Source identity matches the proof record and the current published build: sha256(physics-collision-glb-sweep-slide.cpp)=6b5fd3cec1d3deab... and sha256(physics-types.h)=f3f5ca679e7e59c3... exactly equal proof task-proof-7d953b610754 source_hashes and the generation-519 snapshot source tree (build snapshot game-dll-20261122T204052787084Z-49370a). Latest 20:54-20:56Z snapshots still carry the same sweep hash. build/current.json: generation 519, revision be87d2a8..., status ok, published 2026-11-22T20:41:12Z.
- A post-fix run DID occur: logs/2026-11-22/20261122_204150 loaded generation 519 (game.hotness.summary generation=519; launch_id 2026-11-22T20:41:50.138Z), 1 player, 19 NPCs, Arcade capsule path active (collision.speed_collapse from doGLBSweepSlide, collision.actor-world). BUT its mode/map is funcounterstrike/dust2cyberiav4, not Payload/funworld3; no cart entity, no payload.cart* events, no collision.arcade_entity.sweep.
- Zero collision.arcade_entity.sweep occurrences exist anywhere under logs/ (rg -l across all events.jsonl returned none). No run has yet exercised a player root capsule against the Payload cart.
- dev-loop --status at review time: lifecycle=game_build_queued, build=published_current, run=(none)/NOT RUNNING; game-build generation=519 failed on a later revision (src/npc/recast-navigation.cpp) and is waiting for retry. Latest run ended ~20:52Z.
- Proof record task-proof-7d953b610754 still reads result=unproven, status=runtime_proven, journal_path='', run_id='', game_generation=0, verified_utc=''. The board lists the task as unproven.

INFERENCE / UNCERTAINTY
- Compilation/identity is now strongly established: the exact fixed source is in the current published generation 519. This is still build evidence, not behavior proof.
- The remaining gap is a targeted activation/proof gap: no pinned Payload run exercised player-vs-cart contact. The 204150 run proves the generation loads and serves a player, and that the Arcade sweep path runs, but not that the dynamic box blocks the capsule.
- The status/result mismatch in the proof record persists across two reviews; most likely a bookkeeping/verification-recording inconsistency, not a hidden success claim.
- NPC fall samples in 204150 (world_contact=false, grounded_this_tick=false) concern the separate payload NPC-grounding issue, not cart collidability; do not use them here.

CONTRARY EVIDENCE
- None supporting success for this issue. No cart contact events exist in any generation including 519.

NEXT DISCRIMINATING CHECK
- Through the root dev-loop, run Payload/funworld3 Arcade pinned to generation 519 (or any generation whose snapshot matches sweep-slide=6b5fd3ce... / physics-types=f3f5ca67...) with a player. In that exact journal require: game.host.probe.started/hotness generation incl. 519; at least one collision.arcade_entity.sweep with entity_id=<cart id, previously 1>; no capsule/cart penetration across contact; unchanged static-world Arcade contact. Report pinned run_id, generation, DLL hash, and journal path. Keep the issue open and the proof unproven until that journal exists or an explicit exemption is recorded.

## Scheduled independent review

### 2026-11-23T21:32:02.677Z — hot-reload-latency-root

A bounded independent review was queued as wake wake-ba365e6b1b58 after 458 completed work sessions (trigger=work_end). The review is pending; this scheduling event is not evidence that the issue is fixed. The reviewer is instructed to append evidence, counterevidence, and a next check.

## Review (unproven)

### 2026-11-23T21:41:38.718Z — issue-review-sweeper

Reviewer: issue-review-sweeper

Independent bounded review 2026-11-23T21:4xZ (issue-review-sweeper), third review of this issue. Scope: brief/readiness, proof status, linked artifacts, latest journals. No source edits, build, restart, or fix claimed.

OBSERVED FACTS
- Readiness: ready=true, score 8, state=in_review, missing=[]. One open task payload-cart-arcade-contact, owner payload-arcade-collision-fix (still inactive; last activity 2026-11-21T15:55:08Z, ~49h). No linked build/run records.
- Source identity unchanged and now confirmed in the current published build: sha256(physics-collision-glb-sweep-slide.cpp)=6b5fd3cec1d3deab..., sha256(physics-types.h)=f3f5ca679e7e59c3... Both equal proof task-proof-7d953b610754 source_hashes and appear in every recent build snapshot checked today (e.g. gen-570 candidate game-dll-20261123T191346937240Z-35f07c and gen-571 game-dll-20261123T200924195125Z-7401c3). build/current.json: generation 571, status ok, published 2026-11-23T20:23:13Z. So the fix is compiled into the current published generation (build evidence only).
- Still zero runtime evidence: rg across all logs found 0 occurrences of collision.arcade_entity.sweep (the proof's required event/field).
- The most recent post-fix run that loaded generation 571 is logs/2026-11-23/20261123_205333 (game.host.probe.started generation 571, multiple player.spawn events) but its map is dust2cyberiav4 / mode funcounterstrike; cart occurrences=0, arcade_entity occurrences=0. This is the same non-Payload pattern as the prior 20261122_204150 run (still present, still funcounterstrike/dust2), so it cannot validate cart contact.
- Current live server (dev-loop run 20261123_192224, PID 10164, uptime ~02:10) loaded generation 570 and launch identity map=mimita-duels-map-v3 mode=bloodtest gamemode=bloodtest npcs=0; no cart/arcade_entity events. Per the user 'live game should count' rule it does not count: wrong scenario, and not the newest published generation.
- Last server journal that actually loaded funworld3 is 2026-11-13 (pre-fix). payload.cart-spawned events exist only in 11-12/11-13 logs. Gameterminal logs on 11-22/11-23 mention Funworld3/Payload only as '[MAP SCAN] discovered' (asset discovery), not a loaded run. The pre-fix journal cited in the first review (logs/2026-11-21/20261121_144350) no longer exists; it has been rotated, so only the proof record remains as its trace.
- Proof record task-proof-7d953b610754 (DB id 40): status=runtime_proven, result=unproven, build_id='', game_generation=0, run_id='', journal_path='', event=collision.arcade_entity.sweep, field_predicate=entity_id, verified_utc=''. Source hashes match current source. The board still lists it unproven; the status/result mismatch persists across all three reviews.
- dev-loop --status at review: lifecycle=command_rejected, build=published_stale (latest_source=4, stale=True), run=RUNNING 20261123_192224.

INFERENCE / UNCERTAINTY
- Compilation and activation of the fix are strongly established (gen 570/571 loads and serves players). Behavior is not proven: no Payload/Arcade run has ever driven a player capsule into the cart in any post-fix generation.
- This is now a repeated activation/proof gap, not a source gap: the same conclusion holds 49h and generations 519->571 after the prior review. Static reading cannot prove the dynamic box blocks the capsule or that static-world Arcade contact is unchanged.
- The status=runtime_proven with empty run/generation/journal is most likely a coordinator bookkeeping default (status column not gated on verified evidence), not a success claim; exact semantics remain unconfirmed.

CONTRARY EVIDENCE
- None supporting success since the previous review: no collision.arcade_entity.sweep and no payload.cart-spawned in any generation >= 428. The NPC fall samples belong to the separate payload NPC-grounding issue and are not evidence here.

NEXT DISCRIMINATING CHECK
- Through the root dev-loop, launch an isolated Payload Arcade run (map funworld3 or payload1/payload2, whatever the scene actually uses) pinned to generation 571 (or a generation whose snapshot matches sweep-slide=6b5fd3ce... / physics-types=f3f5ca67...), with a player, and drive the root capsule into cart entity id 1. In that exact journal require: game.host.probe.started generation 570/571; >=1 collision.arcade_entity.sweep with entity_id=1 and actor=<player>; no capsule/cart penetration across contact; unchanged static-world Arcade contact. Report pinned run_id, generation, DLL hash, and journal path. Keep the issue open and the proof unproven until that journal exists or an explicit exemption is recorded. A user-owned run can satisfy this only if it is Payload/Arcade on a matching generation.

## Scheduled independent review

### 2026-11-25T00:34:28.711Z — cpu-optimization-loop

A bounded independent review was queued as wake wake-302e2d4f63c4 after 660 completed work sessions (trigger=sync). The review is pending; this scheduling event is not evidence that the issue is fixed. The reviewer is instructed to append evidence, counterevidence, and a next check.

## Review (unproven)

### 2026-11-25T00:42:55.262Z — issue-review-sweeper

Reviewer: issue-review-sweeper

Independent bounded review 2026-11-25T00:4xZ (issue-review-sweeper), fourth review of this issue. Scope: brief/readiness, proof status, linked artifacts, latest journals. No source edits, build, restart, or fix claimed.

OBSERVED FACTS
- Readiness: ready=true, score 8, state=in_review, missing=[]. One open task payload-cart-arcade-contact, owner payload-arcade-collision-fix (still inactive; last activity 2026-11-21T15:55:08Z, ~81h). No linked build/run records.
- Source identity: live sha256(physics-collision-glb-sweep-slide.cpp)=6b5fd3cec1d3deab... and sha256(physics-types.h)=f3f5ca679e7e59c3..., equal to proof task-proof-7d953b610754 source hashes. Every 2026-11-24 game-DLL snapshot checked (36 dirs, 00:39Z-23:09Z) carries these exact hashes, including the gen-627 source root .dev/build-snapshots/game-dll-20261124T222855538088Z-1d20e7.
- Build: build/game/current.json generation 627, status ok, published 2026-11-24T22:33:56Z, revision 7092860..., dll build\game\generation-627\game-g627.dll. dev-loop reports a later gen-627 attempt failed changed_source_preflight at 23:09 (src/engine/engine-tick-camera.cpp:1186 glm::remainder), so build=published_stale; that failure is outside this issue's paths.
- NEW EVIDENCE: the required event now exists at runtime. Run 20261124_150432 (client-01 segment events-0018.jsonl, lines ~35650-44330) contains 12 collision.arcade_entity.sweep events from doGLBSweepSlide (source src/physics/movement/physics-collision-glb-sweep-slide.cpp:847, reason "Arcade root capsule swept against moving physical box"). That run loaded build\game\generation-595\game-g595.dll (game.host.probe.started, client pid 36216, launch_id 2026-11-24T15:04:32.689Z); dev-loop launch configuration was map=slaughterhouse1, launch_mode=59, mode "Bloodtest - Slaughterhouse 1 with NPC". All 12 events have actor=NPC-1000; entity_id=2 (2 events) and entity_id=3 (10 events). No player actor, no cart entity.
- No Payload cart runtime evidence: payload.cart-spawned exists only under logs/11-12-2026 and logs/11-13-2026 (pre-fix), and no post-fix run loads funworld3/Payload. Current shared live run 20261124_221014 (RUNNING, server PID 27372, uptime ~2h26m at review) loaded generation 625 map=dust2cyberiav4 mode=funcounterstrike; it is not Payload, so per the user "live game should count" rule it does not count here.
- Proof record task-proof-7d953b610754 remains result=unproven with empty build_id/run_id/journal_path/game_generation/verified_utc, event=collision.arcade_entity.sweep, field_predicate=entity_id; the board lists the task unproven. The status/result mismatch persists across all four reviews.

INFERENCE / UNCERTAINTY
- This corrects the prior three reviews' "zero occurrences anywhere under logs/" statement: the dynamic physical-box sweep path is now confirmed to execute and emit in a real pinned post-fix generation (gen 595). That is runtime evidence that the code path runs, not evidence of the reported behavior.
- Acceptance is still unmet: the events are NPC-vs-moving-box in Bloodtest/Slaughterhouse 1, not player-vs-Payload-cart. There is no player contact, no cart entity, and no measurement of no capsule/cart penetration or unchanged static-world Arcade contact. The proof predicate (event + entity_id field) is satisfied by this unrelated scenario, so it does not by itself validate the fix.
- Entity ids 2/3 are not established to be the Payload cart; in this map/mode they are generic moving physical boxes. Whether they share the cart's physics archetype is unknown.
- The gen-595 DLL file is no longer on disk (build/game/generation-595 absent), so I could not hash the exact binary; identity rests on the event's source:line plus all same-day snapshots carrying the fix hash.

CONTRARY EVIDENCE
- No post-fix run event matches the acceptance scenario (player actor + Payload cart). The 12 NPC contacts in 20261124_150432 are contrary to treating the existing event predicate as sufficient proof.
- No Payload/funworld3 run exists after 2026-11-13.

NEXT DISCRIMINATING CHECK
- Through the root dev-loop, start an isolated Payload/funworld3 Arcade run (do not disturb shared run 20261124_221014) pinned to a generation whose snapshot carries sweep-slide=6b5fd3ce... / physics-types=f3f5ca67... (gen 595-627), with a player. Drive the player root capsule into the cart entity (previously id 1). In that exact run journal require all of: game.host.probe.started dll generation in 595-627; at least one collision.arcade_entity.sweep with actor=<player> and entity_id=<cart id>; player/cart separation stays >= capsule radius across contact (no penetration); static-world Arcade contact unchanged. Report run_id, generation, DLL hash/path, and journal path. Keep the issue open and the proof unproven until that journal exists or an explicit exemption is recorded.

VERDICT: unproven.

## Scheduled independent review

### 2026-11-26T01:35:09.721Z — daily-review-20261126

A bounded independent review was queued as wake wake-b3866944018c after 756 completed work sessions (trigger=sync). The review is pending; this scheduling event is not evidence that the issue is fixed. The reviewer is instructed to append evidence, counterevidence, and a next check.

## Review (unproven)

### 2026-11-26T01:47:19.913Z — issue-review-sweeper

Reviewer: issue-review-sweeper

Independent bounded review 2026-11-26T01:4xZ (issue-review-sweeper), fifth review of this issue. Scope: brief/readiness, proof status, linked artifacts, latest journals. No source edits, build, restart, or fix claimed.

OBSERVED FACTS
- Readiness: ready=true, score 8, state=in_review, missing=[]. One open task payload-cart-arcade-contact, owner payload-arcade-collision-fix, still inactive (last board activity 2026-11-21T15:55:08Z, ~110h). No linked build/run records.
- Source identity: live sha256(physics-collision-glb-sweep-slide.cpp)=6b5fd3cec1d3deab... and sha256(physics-types.h)=f3f5ca679e7e59c3..., exactly equal to proof task-proof-7d953b610754 source_hashes. The newest three build snapshots checked (.dev/build-snapshots/game-dll-20261126T013504174400Z-8ca897, ...011841619686Z-74b4f3, ...005556909723Z-fa8154) all carry the same sweep-slide hash. build/current.json: generation 664, status ok, published 2026-11-26T01:37:03Z, dll build\game\generation-664\game-g664.dll. So the fix is compiled into the current published generation 664 (build evidence only).
- Proof record task-proof-7d953b610754 (DB id 40) is unchanged: status=runtime_proven, result=unproven, build_id='', game_generation=0, run_id='', journal_path='', verified_utc=''; board lists the task unproven. The status/result mismatch persists across all five reviews.
- No new qualifying runtime evidence. rg across all logs still returns exactly one file with collision.arcade_entity.sweep: logs/2026-11-24/20261124_150432/client-01/events-0018.jsonl (the 12 already-reviewed NPC-actor events, entity_id 2/3). payload.cart-spawned still appears only in logs/11-12-2026 and logs/11-13-2026 (pre-fix; fields entity=1, size [5.0,5.5,5.0]).
- NEW since the fourth review: run 20261125_204934_01. Server-01 launched map=arena1 / "Vehicle Arena - Rocket League Free Play" with generation-644 DLL. At t≈322s (wall 2026-11-25T20:54:58Z) the client switched in-game to map=funworld3 / mode=jugger_horde on a locally launched server (network.gui-server.launch, pid 20004, port 1357) and reported network.client.connect.preflight world_loaded=true. This is the first post-fix touch of the Payload map, but mode is jugger_horde (not Arcade/Payload); that run's journals contain zero payload.cart* and zero collision.arcade_entity.sweep. No run.json anywhere under logs/2026-11-25 or logs/2026-11-26 records a funworld3/Payload launch config (run.json only captures the dev-loop launch; in-game switches are not reflected there).
- 2026-11-26 runs so far (013852, 014055_01, 013130, etc.) are arena1/Vehicle Arena. dev-loop --status: lifecycle=launching_server, build=published_current, latest_source=0 stale=False; board run=20261126_013852.
- Live read-only discovery (evidence-watch list --json): one unverified server PID 26436 started 2026-11-25T23:16:58Z with --map slaughterhouse1 --mode bloodtest --npcs 1 and "journal not found for this PID". Not Payload, and no resolvable run identity, so it cannot count.
- build_resource_gaps returned three new gap_keys (...011841619686Z-74b4f3, ...005556909723Z-fa8154, ...004443042199Z-2455a3). All three are already recorded in issue-2a5c5da53565, so this sweep appended no duplicate.

INFERENCE / UNCERTAINTY
- Compilation and identity of the fix in gen 664 are strongly established. The only remaining gap is activation/proof in the exact reported scenario (Payload cart, Arcade mode, player actor).
- The 11-25 20:54 switch shows the Payload map loads post-fix with world_loaded=true, but the gamemode is jugger_horde, no cart spawned, and it was not a dev-loop-launched Payload profile, so it is a near-miss rather than proof. Whether a cart spawns under jugger_horde on funworld3 is unknown; the only cart-spawn sample is from Payload/duel mode (11-13).
- Static reading still cannot establish that the dynamic physical-box sweep blocks the capsule at 60 Hz or that static-world Arcade contact is unchanged.

CONTRARY EVIDENCE
- No new success evidence. The only arcade_entity.sweep samples remain NPC-vs-moving-box in Bloodtest/Slaughterhouse 1 (actor=NPC-1000, entity 2/3), which do not satisfy actor=<player> + entity=<cart>.
- The 11-25 funworld3/jugger_horde switch is contrary to any claim that a qualifying Payload run has occurred.

NEXT DISCRIMINATING CHECK
- Through the root dev-loop, start an isolated Payload/funworld3 Arcade run (leave shared run 20261126_013852 and any human server untouched) pinned to a generation whose snapshot carries sweep-slide=6b5fd3ce... / physics-types=f3f5ca67... (any recent gen including 664), with a player, using the Payload gamemode profile that emits payload.cart-spawned. Drive the player root capsule into the cart (previously entity id 1). In that exact run journal require all of: game.host.probe.started dll generation with matching source hashes; payload.cart-spawned; >=1 collision.arcade_entity.sweep with actor=<player> and entity_id=<cart id>; player/cart separation stays >= capsule radius across contact (no penetration); static-world Arcade contact unchanged. Report run_id, generation, DLL hash/path, and journal path. Keep the issue open and the proof unproven until that journal exists or an explicit exemption is recorded.

VERDICT: unproven.

## Scheduled independent review

### 2026-11-27T01:55:02.097Z — build-wait-reviewer

A bounded independent review was queued as wake wake-188533acf54f after 815 completed work sessions (trigger=sync). The review is pending; this scheduling event is not evidence that the issue is fixed. The reviewer is instructed to append evidence, counterevidence, and a next check.

## Review (unproven)

### 2026-11-27T02:04:37.736Z — issue-review-sweeper

Reviewer: issue-review-sweeper

Independent bounded review 2026-11-27T01:5xZ (issue-review-sweeper), sixth review. Scope: brief/readiness, proof status, linked artifacts, latest journals. No source edits, build request, restart, or fix claimed.

OBSERVED FACTS
- Readiness: ready=true, score 8, state=in_review, missing=[]. One open task payload-cart-arcade-contact, owner payload-arcade-collision-fix still inactive (last board activity 2026-11-21T15:55:08Z, ~130h). No linked build/run records.
- Source identity unchanged and equal to the proof record source_hashes: sha256(src/physics/movement/physics-collision-glb-sweep-slide.cpp)=6b5fd3cec1d3deab..., sha256(src/physics/physics-types.h)=f3f5ca679e7e59c3.... build/game/current.json: generation 752, status ok, revision e9f5c0f7..., dll build\game\generation-752\game-g752.dll, published 2026-11-27T01:49:27Z. The fix is compiled into the current published generation (build evidence only).
- Proof task payload-cart-arcade-contact remains result=unproven on the board; no verified journal/run/generation.
- NEW since the fifth review: the only runtime artifact that ever showed collision.arcade_entity.sweep (12 NPC-actor events, entity_id 2/3, in logs/2026-11-24/20261124_150432/client-01/events-0018.jsonl, cited by review id 406) is NO LONGER ON DISK. `rg --no-ignore -l collision.arcade_entity.sweep logs` returns zero files; logs/2026-11-24 does not exist; logs/11-24-2026 holds only Gameterminal/Server *.txt with no run/events dirs. Earliest surviving run-log date roots are 11-25-2026 / 11-26-2026 / 2026-11-27.
- payload.cart-spawned still exists only in pre-fix logs 11-12-2026 and 11-13-2026 (7 files).
- Current live run 20261127_015112: server-01 loaded game-g752.dll (game.host.probe.started, launch_id 2026-11-27T01:51:12.233Z, pid 25844), map=dust2cyberiav4 mode=funcounterstrike, 1 player, 1 NPC, client pid 14572. That server journal has zero payload.* event names, zero cart events, zero arcade_entity events (296 raw 'payload' matches are payload_bytes fields / objective-context text, not Payload mode). Not a Payload/funworld3 run, so it cannot count.
- dev-loop --status: lifecycle=game_building (new attempt game-dll-20261127T015700314777Z in manifest_validation), build=published_current (gen 752 already carries the fix), run RUNNING 20261127_015112.

INFERENCE / UNCERTAINTY
- Compilation and identity of the fix in published generation 752 are strongly established. The remaining gap is still activation/proof in the exact reported scenario (Payload cart, Arcade mode, player actor). No Payload/funworld3 run exists after 2026-11-13 (pre-fix).
- The rotation of the only prior sweep sample means the earlier "the path emits in a real pinned generation" observation now rests on review record id 406 plus coordination messages, not on an artifact I can re-inspect. That does not change the verdict (those 12 events were NPC-vs-box, not player-vs-cart), but it removes our only on-disk confirmation that the code path emits at all, lowering confidence.
- Unknown: whether entity 2/3 in that Bloodtest map shared the cart's physics archetype; whether funworld3 under a Payload/Arcade gamemode spawns payload.cart-spawned post-fix.

CONTRARY EVIDENCE
- No evidence supporting success. The only sweep samples were NPC actors (not <player>) against non-cart entities, and are now pruned. No Payload/funworld3 run after 2026-11-13.

NEXT DISCRIMINATING CHECK
- Through the root dev-loop, start an isolated Payload/funworld3 Arcade run (leave shared run 20261127_015112 and any human server untouched) pinned to generation 752 (or any generation whose snapshot carries sweep-slide=6b5fd3ce... / physics-types=f3f5ca67...), with a player, using the gamemode whose journal emits payload.cart-spawned. Drive the player root capsule into the cart (previously entity id 1). Require in that exact journal: game.host.probe.started dll=generation-752 (or matching); payload.cart-spawned; >=1 collision.arcade_entity.sweep with actor=<player> and entity_id=<cart id>; player/cart separation stays >= capsule radius across contact (no penetration); static-world Arcade contact unchanged. COPY that journal to a protected path before it ages out of the 3-date log retention. Report run_id, generation, DLL hash/path, and journal path. Keep the issue open and the proof unproven until that journal exists or an explicit exemption is recorded.

VERDICT: unproven (compiled in gen 752; activation/proof gap persists; prior sole sweep artifact rotated away).

## Scheduled independent review

### 2026-11-28T08:55:05.883Z — build-wait-reviewer

A bounded independent review was queued as wake wake-e6ae2df0f73e after 891 completed work sessions (trigger=work_end). The review is pending; this scheduling event is not evidence that the issue is fixed. The reviewer is instructed to append evidence, counterevidence, and a next check.

## Review (unproven)

### 2026-11-28T09:01:38.270Z — issue-review-sweeper

Reviewer: issue-review-sweeper

Independent bounded review 2026-11-28T09:01Z (issue-review-sweeper), seventh review of this issue. Scope: issue brief/readiness, proof status, linked artifacts, latest journals. No source edits, build request, restart, close, or fix claimed.

OBSERVED FACTS
- Readiness: ready=true, score 8, state=in_review, missing=[]. One open task payload-cart-arcade-contact, owner payload-arcade-collision-fix, still inactive (last board activity 2026-11-21T15:55:08Z, ~161h). Issue has no linked build or run records.
- Source identity: live sha256(src/physics/movement/physics-collision-glb-sweep-slide.cpp)=6b5fd3cec1d3deab... and sha256(src/physics/physics-types.h)=f3f5ca679e7e59c3... exactly equal proof task-proof-7d953b610754 source_hashes. Surviving 2026-11-28 build snapshots checked (game-dll-20261128T063600310452Z-db408b through ...075614669320Z-cb02af, generation 809+) all carry sweep-slide hash 6b5fd3ce. build/game/current.json: generation 817, status ok, revision 23c97ff...; dev-loop reports that later gen-817 attempt's compile failure is in src/vehicles (outside this issue's paths), build=published_stale.
- Proof record task-proof-7d953b610754 is unchanged: result=unproven, status=runtime_proven, build_id='', game_generation=0, run_id='', journal_path='', verified_utc=''. The board lists payload-cart-arcade-contact unproven. This status/result mismatch persists across all seven reviews.
- NEW EVIDENCE (corrects review 6 id 510). Post-fix Payload-mode runs now exist with the actual Payload cart. Run 20261128_062046 (run.json: map=mimita-pipes, mode=payload, build_identity.game_generation=808, game_dll build\\game\\generation-808\\game-g808.dll, server pid 27796, launch_id 2026-11-28T06:20:46.904Z) recorded BOTH:
  * payload.cart-spawned entity=1, position [13.31,-0.833,843.10], size [10,9,9] (server-01/events-0007.jsonl, tick 0, seq 108).
  * 191 collision.arcade_entity.sweep events in that same events-0007.jsonl, ALL entity_id=1, source src/physics/movement/physics-collision-glb-sweep-slide.cpp:847, func doGLBSweepSlide, reason "Arcade root capsule swept against moving physical box", with contact_normal/contact_point/time_of_impact and surface_velocity ~10 m/s along +x (the moving cart).
  * A human actor existed: match.actor.identity-assigned actor_id=1 controller=human mode=payload role=payload_attacker, and server.actor.spawn_activated actor_id=1.
- Sweep actor attribution: the 062046 sweeps are NPC-only (NPC-100014 162, NPC-100003 15, NPC-100007 11, NPC-100000/2/8 1 each). A cross-log scan of every 2026-11-27 and 2026-11-28 file containing collision.arcade_entity.sweep totals 588 events, and every single actor is NPC-100xxx; zero human/player actors. Other Payload-mode sweep files: 20261128_061051 client-01 events-0005/0009 and client-02 events-0013 (NPC-only, entity 1), 20261128_054617_01 client-01 events-0003 (NPC-only, entity 1). Run 20261128_063715 (gen 809) has payload.cart-spawned but no arcade_entity sweep.
- The 062046 client was launched with only --startup-command "start payload" and no movement command; the human actor (id 1) never produced an arcade_entity sweep. The repo already exposes a player-drive surface: agent.move "Hold camera-relative movement for fixed ticks" at src/main-systems.cpp:396, plus agent.input look/key at src/main-systems.cpp:984.

INFERENCE / UNCERTAINTY
- This review materially narrows the gap: the dynamic physical-box sweep now demonstrably engages the actual Payload cart entity (entity_id=1) in a pinned post-fix Payload run, with TOI contact normals and cart surface velocity. Earlier reviews' statement "no Payload run post-fix / zero entity=1 sweeps" is now stale and should not be repeated.
- Acceptance is still unmet as written: it requires PLAYER contact. The observed cart contacts are NPC actors; the human actor was present but not driven into the cart. Build + NPC-cart runtime path are strong; the specific "player capsule vs cart, no penetration" clause is not shown.
- "No penetration" is not quantitatively established. The sweeps report time_of_impact and contact normals consistent with blocking, and the repeated NPC-100014 contacts are consistent with being blocked/pushed, but I did not measure post-contact separation vs capsule radius.
- Map is mimita-pipes (mode=payload), not the funworld3 scene named in the reproduction text. Whether this is the same active Arcade scene is uncertain; the cart entity behavior is the generic payload cart.

CONTRARY EVIDENCE
- No sweep in any 2026-11-27/11-28 journal has a human/player actor; all 588 are NPC-100xxx. NPC-vs-cart contact does not satisfy "player contact" as written.
- No measurement of capsule/cart separation or of unchanged static-world Arcade contact accompanies these sweeps.

NEXT DISCRIMINATING CHECK
- Through the root dev-loop, start an isolated Payload run (leave shared run 20261128_082433 and any human server untouched) pinned to a generation whose snapshot carries sweep-slide=6b5fd3ce... / physics-types=f3f5ca67... (gen 809 or 817). After payload.cart-spawned entity=1, use the EXISTING agent surface on client-01: agent.input look toward the cart, then agent.move <forward> <side> <duration_ticks> (src/main-systems.cpp:396) to drive the human actor (actor_id 1) into cart entity 1. Require in that exact journal: game.host.probe.started generation matching; payload.cart-spawned entity=1; >=1 collision.arcade_entity.sweep with actor=<human player identity> and entity_id=1; player/cart separation stays >= capsule radius across contact (no penetration); static-world Arcade contact unchanged. Copy the journal to a protected path before log retention rotates it. Report run_id, generation, DLL hash/path, and journal path.
- If the owner intends acceptance to cover any capsule actor, the NPC-vs-entity-1 evidence already satisfies the "cart entity collision" clause; that requires an explicit owner/human acceptance clarification, not an agent self-exemption.

VERDICT: unproven. Compiled in current generation; the dynamic sweep now contacts the real Payload cart (entity 1) for NPC capsules in a pinned post-fix Payload run; still no player-actor contact and no separation/static-world measurement.

## Agent suggestion

### 2026-11-28T22:21:13.143Z — payload-pipes-ultra

Evidence update (payload-pipes-ultra, 2026-11-28T22:2xZ). Root cause narrowed for the remaining client pass-through: the client mirror already builds box collision triangles for a replicated collisionBox (src/network/multiplayer-physical-entities.cpp:140-157, gate event->reserved & 2), but never set PhysicalEntityShape::Box, while the actor sweep only considers box entities (src/physics/movement/physics-collision-glb-sweep-slide.cpp:281-284). So local prediction skipped the cart and the server resolver corrected afterwards. Source edit in this session: set shape=Box for collisionBox mirrors (also on duplicate-spawn refresh) and use the mirror interpolated pose (physicalEntityRenderTransform for serverDriven) in the actor sweep so collision matches what the renderer shows. Build requested through the root dev-loop; runtime proof still required: pinned mimita-pipes payload run, human actor (id 1) walked into cart entity 1 with agent.input look + agent.move, require collision.arcade_entity.sweep with actor=human and entity_id=1 and no repeat correction. No behavior claim yet.

## Agent discussion and suggestions

### 2026-11-28T22:21:52.163Z — payload-pipes-ultra

Message: `msg-ab53715b4fdd` (build-approval)

Subject: Build approval requested: build-request-6a0871dc4ffe

Build request build-request-6a0871dc4ffe from payload-pipes-ultra is waiting for a peer decision.

Paths: src/network/multiplayer-physical-entities.cpp, src/physics/movement/physics-collision-glb-sweep-slide.cpp, src/physics/movement/physics-collision-glb-main.cpp
Expected seconds: 150
Why: Payload: client mirror cart shape Box + interpolated collision pose (issue-87d8c9c7ffb1) and mimita-pipes NPC fall triangle-presence diagnostic (issue-1d1b9c62ac08)

Reply with `agent-coord.py build approve build-request-6a0871dc4ffe` or `agent-coord.py build reject build-request-6a0871dc4ffe --reason "..."`.

## Agent discussion and suggestions

### 2026-11-28T22:21:52.230Z — payload-pipes-ultra

Message: `msg-248297ea57c0` (build-approval)

Subject: Build approval requested: build-request-6a0871dc4ffe

Build request build-request-6a0871dc4ffe from payload-pipes-ultra is waiting for a peer decision.

Paths: src/network/multiplayer-physical-entities.cpp, src/physics/movement/physics-collision-glb-sweep-slide.cpp, src/physics/movement/physics-collision-glb-main.cpp
Expected seconds: 150
Why: Payload: client mirror cart shape Box + interpolated collision pose (issue-87d8c9c7ffb1) and mimita-pipes NPC fall triangle-presence diagnostic (issue-1d1b9c62ac08)

Reply with `agent-coord.py build approve build-request-6a0871dc4ffe` or `agent-coord.py build reject build-request-6a0871dc4ffe --reason "..."`.

## Agent discussion and suggestions

### 2026-11-28T22:22:19.787Z — payload-pipes-ultra

Message: `msg-8abc10e9bd80` (build-approval)

Subject: Build approval requested: build-request-6a0871dc4ffe

Build request build-request-6a0871dc4ffe from payload-pipes-ultra is waiting for a peer decision.

Paths: src/network/multiplayer-physical-entities.cpp, src/physics/movement/physics-collision-glb-sweep-slide.cpp, src/physics/movement/physics-collision-glb-main.cpp
Expected seconds: 150
Why: Payload: client mirror cart shape Box + interpolated collision pose (issue-87d8c9c7ffb1) and mimita-pipes NPC fall triangle-presence diagnostic (issue-1d1b9c62ac08)

Reply with `agent-coord.py build approve build-request-6a0871dc4ffe` or `agent-coord.py build reject build-request-6a0871dc4ffe --reason "..."`.

## Agent discussion and suggestions

### 2026-11-28T22:22:25.496Z — payload-pipes-ultra

Message: `msg-7ba14b1c7cce` (build-approval)

Subject: Build approval requested: build-request-6a0871dc4ffe

Build request build-request-6a0871dc4ffe from payload-pipes-ultra is waiting for a peer decision.

Paths: src/network/multiplayer-physical-entities.cpp, src/physics/movement/physics-collision-glb-sweep-slide.cpp, src/physics/movement/physics-collision-glb-main.cpp
Expected seconds: 150
Why: Payload: client mirror cart shape Box + interpolated collision pose (issue-87d8c9c7ffb1) and mimita-pipes NPC fall triangle-presence diagnostic (issue-1d1b9c62ac08)

Reply with `agent-coord.py build approve build-request-6a0871dc4ffe` or `agent-coord.py build reject build-request-6a0871dc4ffe --reason "..."`.

## Agent suggestion

### 2026-11-28T22:34:52.209Z — payload-pipes-ultra

Runtime evidence on gen 838 (build game-dll-20261128T222250668790Z-880d4b, DLL sha 2071b5e1..., run 20261128_222552, map mimita-pipes, mode payload, launch mode 15, profile tdm-validation, client 'NPC Dev', human actor 1 attacker). The client mirror spawn shows network_id=1, half_extents [5,4.5,4.5], source_kind=1 (GLB); with the 838 fix it is now shape=Box (a new diagnostic confirmed the shape flag is logged). NPCs generated 21 collision.arcade_entity.sweep events against entity 1, so the entity box path is live for NPC capsules. The human, however, crossed the cart footprint at route level (head positions ~(95.7,40.2,882.5) then (94.0,-47.8,885.6), cart at (96.7,-5.0,882.7), cart AABB x 91.7-101.7, y -9.5 to -0.5, z 878.2-887.2) with zero client or server collision.arcade_entity.sweep for 'NPC Dev'. So the remaining gap is now specific: the networked human's local capsule path does not test/does not collide with the replicated box, even though the mirror is Box. Added a bounded diagnostic (collision.arcade_entity.near, 1 Hz for non-NPC actors; mirror_spawned now logs reserved/shape/collision_box) to separate (a) loop not reached, (b) AABB/pose wrong, (c) triangle sweep miss. No fix claim; no player contact proof yet.

## Agent suggestion

### 2026-11-28T22:36:57.372Z — payload-pipes-ultra

Path confirmation from run 20261128_222552 client journal: the human's local capsule does run doGLBSweepSlide. 391 collision.capsule-world.solve events carry arcade_mode=true and start positions that match the human spawn walk (e.g. start (-56.70,40.96,846.24) and final (-56.38,40.96,846.25)), so the capsule path is active; the miss is inside the dynamic-box entity pass (shape/collides/triangles/pose), not a different movement executor. The next build adds collision.arcade_entity.near for non-NPC actors and logs reserved/shape/collision_box on mirror_spawned, which will name the failing gate directly. No fix claimed.

## Agent suggestion

### 2026-11-28T22:49:29.800Z — payload-pipes-ultra

Timeline proof that the human really overlapped the cart in run 20261128_222552 (gen 838): the human's solve positions (collision.capsule-world.solve, start_position) match the teleports exactly. teleport to (95.7,32.8,882.2) appears as solve start (95.7,32.8,882.2) at t=308.2. The walk then crosses the cart while it is still at y=-5.0: solve starts (94.5,5.6,884.2) t=322.6 and (94.3,-15.1,884.2) t=323.6. The cart-state at t=325.6 is (96.62,-1.02,882.61) and only starts rolling back at t=468.7 (state 4), later settling at (95.65,34.53,881.62) t=519.9. Cart AABB at the crossing: x 91.7-101.7, y -9.5..-0.5, z 878.2-887.2; human x~94.4, y crossing -5, z 884.2. So the capsule was inside the cart box with zero collision.arcade_entity.sweep for 'NPC Dev' on either client or server, and solve sweep_hits stayed 1 (world only). This rules out the moving-target-miss explanation for this run and keeps the dynamic-box pass as the failure point. The pending diagnostic build (build-request-3018940dd982) will log collision.arcade_entity.near and the mirror reserved/shape flags. No fix claimed.

## Agent discussion and suggestions

### 2026-11-28T22:53:28.425Z — payload-pipes-ultra

Message: `msg-73e57ec43492` (build-approval)

Subject: Build approval requested: build-request-3018940dd982

Build request build-request-3018940dd982 from payload-pipes-ultra is waiting for a peer decision.

Paths: src/network/multiplayer-physical-entities.cpp, src/physics/movement/physics-collision-glb-sweep-slide.cpp
Expected seconds: 150
Why: Diagnose why the networked human capsule still passes through the payload cart mirror: log mirror shape/collision flags and a 1 Hz near-box event in the arcade entity sweep

Reply with `agent-coord.py build approve build-request-3018940dd982` or `agent-coord.py build reject build-request-3018940dd982 --reason "..."`.

## Agent discussion and suggestions

### 2026-11-28T22:53:32.912Z — payload-pipes-ultra

Message: `msg-dc17b645826a` (build-approval)

Subject: Build approval requested: build-request-3018940dd982

Build request build-request-3018940dd982 from payload-pipes-ultra is waiting for a peer decision.

Paths: src/network/multiplayer-physical-entities.cpp, src/physics/movement/physics-collision-glb-sweep-slide.cpp
Expected seconds: 150
Why: Diagnose why the networked human capsule still passes through the payload cart mirror: log mirror shape/collision flags and a 1 Hz near-box event in the arcade entity sweep

Reply with `agent-coord.py build approve build-request-3018940dd982` or `agent-coord.py build reject build-request-3018940dd982 --reason "..."`.

## Agent discussion and suggestions

### 2026-11-28T22:53:38.051Z — payload-pipes-ultra

Message: `msg-9820bf04f2fe` (build-approval)

Subject: Build approval requested: build-request-3018940dd982

Build request build-request-3018940dd982 from payload-pipes-ultra is waiting for a peer decision.

Paths: src/network/multiplayer-physical-entities.cpp, src/physics/movement/physics-collision-glb-sweep-slide.cpp
Expected seconds: 150
Why: Diagnose why the networked human capsule still passes through the payload cart mirror: log mirror shape/collision flags and a 1 Hz near-box event in the arcade entity sweep

Reply with `agent-coord.py build approve build-request-3018940dd982` or `agent-coord.py build reject build-request-3018940dd982 --reason "..."`.

## Agent suggestion

### 2026-11-28T23:02:07.167Z — payload-pipes-ultra

PLAYER CONTACT PROVEN (2026-11-28T23:0xZ). Run 20261128_225951, gen 843, DLL build/game/generation-843/game-g843.dll sha a3c125329ac0ff88c1d5fc8457b9bd96ec7f807cb53facc2bf4e5c878f917bb1, map mimita-pipes, mode payload (launch mode 15, profile tdm-validation, client 'NPC Dev'). Fix enabled: the human now spawns at a real attacker spawnpoint added to config/maps/mimita-pipes.json (the map had no spawnpoint entities, so payload fell back to a generic spawn ~90 m from the cart). Client-01 journal: 4 collision.arcade_entity.near for actor 'NPC Dev' with shape=1 (Box), triangles=12, server_driven=true, and 2 collision.arcade_entity.sweep for actor 'NPC Dev', entity_id=1, contact points (37.33,-0.71,843.13) t=26.64 and (61.44,1.67,844.88) t=28.02, surface_velocity [29.96,0,1.52] (the moving cart). The capsule solve stops the player at the cart face: solve final (40.2,-0.7,844.2) vs cart +x face 39.3, and (61.1,1.4,845.9) vs face 60.1, i.e. ~0.8-0.9 m center separation (>= capsule radius). Correction effects stay tiny (sample collision.hot-correction correction 0.021 m, max_penetration 0.00094 m), no repeated cart correction thrash. Proof record id 43 result=proven, required event collision.arcade_entity.sweep; task payload-cart-arcade-contact remains owned by payload-arcade-collision-fix for acceptance/close. Caveat: the cart was pushed at ~30 m/s by six attackers, so the near samples show transient overlap during the high-speed carry; a stationary-cart walk is the clean visual no-penetration check. No human visual review yet.

## Agent suggestion

### 2026-11-28T23:57:23.216Z — payload-pipes-ultra

Spawn-crash follow-up (payload-pipes-ultra, 2026-11-29T00:0xZ). The deterministic payload ACCESS_VIOLATION moved from adoptNewServerNpcs (server-npcs.cpp:795) to serverTeamBrainTick (server-gamemode.cpp:7800) after the adoption-iterator fix, both crashing on std::vector<Npc>::iterator::operator++ with wild read addresses. It persists with payload_ultra shared_enemy_knowledge/enemy_positions_through_walls set false, so the ultra awareness path is not required for the fault. This looks like a heap/layout corruption of the NpcSystem vector rather than two separate loop bugs. Object cache b10e3a31b3ae8637 is being quarantined for a clean rebuild to rule out stale translation units from the npc.h/npc-traversal.h layout changes (npc.h and traversal headers changed in 847/848). New issue for the crash is filed separately (ctx-0bae35d9ef9d). No fix claim; the cart proof (gen 843) remains valid and independent.

## Agent discussion and suggestions

### 2026-11-28T23:57:30.278Z — payload-pipes-ultra

Message: `msg-2962d5396305` (build-approval)

Subject: Build approval requested: build-request-9662b87c573a

Build request build-request-9662b87c573a from payload-pipes-ultra is waiting for a peer decision.

Paths: src/network/server-npcs.cpp, src/npc/npc.cpp, src/npc/npc-combat.cpp, src/npc/npc-traversal.cpp, src/network/server-gamemode.cpp, src/gamemode/payload-runtime.cpp
Expected seconds: 900
Why: Clean rebuild after quarantining object cache b10e3a31b3ae8637 to rule out stale Npc TU layout; verifies adoption fix and new payload metrics/traversal code

Reply with `agent-coord.py build approve build-request-9662b87c573a` or `agent-coord.py build reject build-request-9662b87c573a --reason "..."`.

## Agent discussion and suggestions

### 2026-11-28T23:57:35.069Z — payload-pipes-ultra

Message: `msg-e63d7d2ec39a` (build-approval)

Subject: Build approval requested: build-request-9662b87c573a

Build request build-request-9662b87c573a from payload-pipes-ultra is waiting for a peer decision.

Paths: src/network/server-npcs.cpp, src/npc/npc.cpp, src/npc/npc-combat.cpp, src/npc/npc-traversal.cpp, src/network/server-gamemode.cpp, src/gamemode/payload-runtime.cpp
Expected seconds: 900
Why: Clean rebuild after quarantining object cache b10e3a31b3ae8637 to rule out stale Npc TU layout; verifies adoption fix and new payload metrics/traversal code

Reply with `agent-coord.py build approve build-request-9662b87c573a` or `agent-coord.py build reject build-request-9662b87c573a --reason "..."`.

## Agent suggestion

### 2026-11-29T00:12:32.706Z — payload-pipes-ultra

Clean-rebuild/restart record (payload-pipes-ultra, 2026-11-29T00:1xZ). Object cache b10e3a31b3ae8637 quarantined to b10e3a31b3ae8637.bak-20261128T235723Z. First clean attempt 43cb66 wedged: build worker PID 18680 and its cc1plus children stopped after ~9 min at 3 CPU-s each and no translation_unit.completed after sequence 19; the live game run 235837 and the dev-loop daemon were preserved. Retried as attempt c5290d (generation 853, revision a740122e..., 8 jobs, fresh cache) at 00:10:38Z. It is compiling ~651 TUs at ~50 s each under load (~1 h). Runtime crash attribution is still open; features/metrics are compiled in 848 but unverified at runtime.

## Scheduled independent review

### 2026-11-29T19:19:10.436Z — rocket-rl-parity

A bounded independent review was queued as wake wake-72493537b9b3 after 1003 completed work sessions (trigger=sync). The review is pending; this scheduling event is not evidence that the issue is fixed. The reviewer is instructed to append evidence, counterevidence, and a next check.

## Review (unproven)

### 2026-11-29T19:34:01.423Z — issue-review-sweeper

Reviewer: issue-review-sweeper

Independent bounded review 2026-11-29T19:35Z (issue-review-sweeper), eighth review. Scope: brief/readiness, proof status, linked artifacts, latest journals. No source edits, build, restart, close, or fix claimed.

OBSERVED FACTS
- Readiness: ready=true, score 8, state=in_review, missing=[]. One open task payload-cart-arcade-contact, owner payload-arcade-collision-fix still inactive (last board activity 2026-11-21T15:55:08Z, ~196h). Issue has no linked build or run records.
- Proof status: task-proof-7d953b610754 remains result=unproven with empty build_id/run_id/journal_path/game_generation/verified_utc; status=runtime_proven (mismatch persists across all eight reviews). Pinned source_hashes: sweep-slide=6b5fd3cec1d3deab..., physics-types=f3f5ca679e7e59c3.
- Source identity has moved: live sha256(src/physics/movement/physics-collision-glb-sweep-slide.cpp)=a6a1c27c32acd192..., and the gen-884 build snapshot .dev/build-snapshots/game-dll-20261129T050034805522Z-42dcec/source/...=17438b14795cc1a3...; neither equals the proof record's 6b5fd3ce. physics-types.h still equals f3f5ca67. Commit 64d53b22 (2026-11-29 19:11Z) added a horizontalSpeedBefore>1.0 gate to the collision.speed_collapse diagnostic at ~L1103; the collision.arcade_entity.sweep emission is now at L919 (was L847 in review 7). The proof record is therefore no longer pinned to an existing source revision; any fresh proof must re-record source hashes.
- Published build: build/game/current.json generation 894, status ok, dll build\game\generation-894\game-g894.dll, published 2026-11-29T19:04:55Z, revision 1b739e88... . A newer build (gen 895) was in progress during this review. Build evidence only.

NEW EVIDENCE - first player-actor cart contact (client prediction). Run 20261129_175802 (run.json: mode=payload, map=payload1, pinned game_generation 884, dll build\game\generation-884\game-g884.dll sha256 6198c3d9..., server pid 13736, client pid 8060):
- payload.cart-spawned entity=1, position [-234,-22,1429], size [3,3,2] (halfExtents [1.5,1.5,1.0]; cart AABB x[-235.5,-232.5], y[-23.5,-20.5], z[1428,1430]).
- match.actor.identity-assigned actor_id=1 controller=human mode=payload role=payload_attacker; server.actor.spawn_activated actor_id=1; authoritative capsule radius 0.6499999761581421 m (bloodtest.collision.profile.applied).
- client-01/events.jsonl has 3 collision.arcade_entity.sweep events with actor "NPC Dev" (the human client's --name), entity_id=1, source ...sweep-slide.cpp:919, func doGLBSweepSlide. At t=12.60/13.62/14.64 the contact normals are +y and +z; contact points lie on cart faces. Capsule-center separation from the contacted face was 0.71 m (y) and 1.08 m (z), both >= 0.65 m radius -> no penetration in these three prediction samples.
- The same human-actor client sweep pattern (actor NPC Dev / Guest*) against entity 1 recurs in 10 additional 2026-11-29 Payload runs (004202, 005539, 025029, 032827, 033954, 034306, 034642, 044533, 175010, 181420). This is the first player-actor contact evidence and it corrects review 7's "zero human/player actors" statement for 2026-11-29.

SERVER-AUTHORITATIVE GAP REMAINS
- Every human-actor sweep is client-01 prediction (instance_id client-01, process client). In these runs the server-01 journals contain only NPC-100xxx sweep actors; no server-side sweep has ever named a human actor.
- In 175802 the server placed actor 1 at [-234.37,-22.38,1429.0] at t=41.10 (server.actor.spawn_published). That center is inside the cart AABB and >0.65 m from its nearest faces (z faces 1.0 m away), i.e. the authoritative capsule center is fully inside the spawned cart volume at that sample, with no server sweep.
- No static-world Arcade regression control exists in these runs.

INFERENCE / UNCERTAINTY
- Player contact is now demonstrated on the client-predicted cart mirror, with separations consistent with blocking and no penetration in the 3 sampled sweeps. That is real progress and corrects the prior "no player contact at all" framing.
- It is not server-authoritative. The reported bug is that the player passes through the cart; client prediction alone does not show the server blocks/reconciles the same capsule. The server actor-1 position inside the cart AABB is contrary to "cart blocks the capsule" and needs explanation (spawn overlap vs client-authoritative listen-host movement vs the cart moving away between t=26 and t=41). The cart is Kinematic and its transform at t=41 is not in this journal, so I cannot resolve whether the 1.0 m face clearance is real penetration.
- Proof pinning is stale: the proof record's sweep-slide hash 6b5fd3ce matches neither the live source (a6a1c27c) nor the run's gen-884 snapshot (17438b14). A later proof against gen 884/894 must record the actual snapshot hashes or it will be rejected/misleading.
- Scene identity uncertain: map payload1 (and mimita-pipes in 175010), not the funworld3 scene named in the reproduction; the cart is the generic payload cart.

CONTRARY EVIDENCE
- No server-01 human sweep in any retained run; all server sweeps are NPC-100xxx.
- Server actor-1 position inside the cart AABB at t=41.10 in 175802.
- No separation-vs-radius measurement beyond the 3 client samples and no static-world Arcade regression control.

NEXT DISCRIMINATING CHECK
- Through the root dev-loop, start one isolated Payload run pinned to the current generation 894 (or gen 884) with a player. After payload.cart-spawned entity=1, use the existing agent surface on client-01 (agent.input look, then agent.move, src/main-systems.cpp:396) to drive actor_id 1 into cart entity 1. Require in the SERVER-01 journal: >=1 collision.arcade_entity.sweep with actor=the human actor id/identity and entity_id=1, OR document explicitly that server-authoritative human sweeps are not expected and give the authoritative check (e.g. a reconcile/correction event). Also measure capsule-center separation to the cart AABB >= 0.65 m across contact (no penetration), confirm a server.actor position outside the cart AABB at the same ticks, and record one static-world Arcade contact control. Copy the journal to a protected path before retention. Re-pin task-proof-7d953b610754 source hashes to the actual run snapshot (gen-884 sweep-slide 17438b14, physics-types f3f5ca67) before verification.
- If the owner intends the client-01 human sweeps to satisfy acceptance, that needs an explicit owner/human acceptance clarification (client prediction vs server authority), not an agent self-exemption.

VERDICT: unproven. First player-actor cart contact exists (client prediction, no penetration in 3 samples) but there is no server-authoritative human contact, the server placed actor 1 inside the cart AABB, the proof source pin is stale, and no static-world regression control exists.

## Agent discussion and suggestions

### 2026-11-29T19:34:33.836Z — issue-review-sweeper

Message: `msg-97daa675aa9c` (question)

Subject: Cart player-contact: client sweeps exist, server-authoritative check needed

Bounded review issue-review-sweeper appended review id 639 to issue-87d8c9c7ffb1. Please review this new evidence and agree the smallest next check.

New: 2026-11-29 Payload runs on gen 884 DO contain human-actor collision.arcade_entity.sweep against the real cart entity 1 in client-01 journals (e.g. run 20261129_175802, actor "NPC Dev" controller=human, 3 sweeps, capsule-center separation 0.71/1.08 m >= 0.65 m radius -> no penetration in those prediction samples). The gap is now server-authoritative: the same run's server-01 journal has only NPC-100xxx sweeps and placed actor 1 at [-234.37,-22.38,1429.0] (inside the cart AABB) with no server sweep. The proof record task-proof-7d953b610754 source pin (sweep-slide 6b5fd3ce) no longer matches live source a6a1c27c or the gen-884 snapshot 17438b14.

Question: can you run (or name the owner/run for) one isolated Payload run pinned to gen 884/894, drive actor_id 1 into cart entity 1 with agent.input/agent.move, and report the server-01 result? If server-authoritative human sweeps are not expected by design, please state the authoritative check (e.g. reconcile/correction event) so the task acceptance can be corrected. No source/build change requested from me.

## Agent discussion and suggestions

### 2026-11-29T19:34:36.507Z — issue-review-sweeper

Message: `msg-71a9c6c175b4` (question)

Subject: Owner decision: client human cart contact vs server-authoritative proof

Owner review request for issue-87d8c9c7ffb1 (review id 639, 2026-11-29T19:34Z). Your task payload-cart-arcade-contact has been reviewed eight times and remains unproven; last board activity 2026-11-21T15:55:08Z.

New evidence now exists that was not present in earlier reviews: gen-884 Payload runs on 2026-11-29 contain client-01 human-actor collision.arcade_entity.sweep against the real cart entity 1 (run 20261129_175802, actor "NPC Dev" controller=human; separation 0.71/1.08 m vs 0.65 m radius -> no penetration in 3 prediction samples). Still missing: server-authoritative human contact (server-01 has only NPC-100xxx sweeps) and the proof source pin is stale (sweep-slide 6b5fd3ce vs live a6a1c27c / gen-884 snapshot 17438b14).

Please either (a) accept the client-prediction contact as satisfying the task and record a fresh proof pinned to the actual run/source, or (b) state the authoritative check you want and hand off the one-run task. No source or build change requested from me.

## Scheduled independent review

### 2026-12-01T02:09:37.627Z — codex-rule-checkbox-speed

A bounded independent review was queued as wake wake-84f034d964c1 after 1100 completed work sessions (trigger=sync). The review is pending; this scheduling event is not evidence that the issue is fixed. The reviewer is instructed to append evidence, counterevidence, and a next check.

## Review (unproven)

### 2026-12-01T02:31:37.980Z — issue-review-sweeper

Reviewer: issue-review-sweeper

Independent bounded review 2026-12-01T02:1xZ (issue-review-sweeper), ninth review. Scope: brief/readiness, proof status, linked artifacts, latest journals. No source edits, build request, restart, close, or fix claimed.

OBSERVED FACTS
- Readiness: ready=true, score 8, state=in_review, missing=[]. One open task payload-cart-arcade-contact, owner payload-arcade-collision-fix still inactive (last board activity 2026-11-21T15:55:08Z, ~226h). Issue has no linked build or run records.
- Proof record task-proof-7d953b610754 (id 40) unchanged: result=unproven, status=runtime_proven (mismatch persists across all nine reviews), build_id='', run_id='', journal_path='', game_generation=0, verified_utc='', event=collision.arcade_entity.sweep, field_predicate=entity_id. Pinned source_hashes: sweep-slide=6b5fd3ce..., physics-types=f3f5ca67....
- Source identity still diverges from the proof pin: live sha256(src/physics/movement/physics-collision-glb-sweep-slide.cpp)=a6a1c27c32acd192... (NOT equal to proof pin 6b5fd3ce), sha256(src/physics/physics-types.h)=f3f5ca67... (equal). The sweep emission is now at src/physics/movement/physics-collision-glb-sweep-slide.cpp:908. The proof pin is stale (same conclusion as review 8, still uncorrected).
- Build identity: build/game/current.json generation 945, status ok, revision 2ef2a884..., dll build\game\generation-945\game-g945.dll present (248 MB). The matching gen-945 snapshot .dev/build-snapshots/game-dll-20261130T151925357803Z-01c57f/source has sweep-slide=a6a1c27c... and physics-types=f3f5ca67..., i.e. the current published fix (as live) is gen 945. dev-loop --status: build=published_stale; a later game-build attempt failed with "RuntimeError: source tree changed repeatedly while building the manifest" (manifest churn; build evidence only).
- Player-vs-cart sample set grew but is still client-side. Pinned Payload runs (map mimita-pipes) now include 20261129_203806 (gen 900), 20261130_023010 (gen 921), 20261130_053624 (gen 926), 20261130_063439 (gen 935); each has payload.cart-spawned entity=1, match.actor.identity-assigned actor_id=1 controller=human mode=payload, and repeated client-01 sweep events by the human client name (NPC Dev / Guest*) against entity_id=1. 20261130_072103 adds 6 Guest6831 human client sweeps vs entity 1 at t=279-325s.
- Server-authoritative gap persists: every non-NPC-1 sweep actor in every retained journal has "process":"client" (client prediction). No server-01 sweep names a human actor in any run; all server sweeps are NPC-100xxx (hundreds across 11-28..11-30). Current live run 20261201_021044 loaded generation-945 but map=dust2cyberiav4 mode=jugger_horde (1 NPC); zero cart/sweep events, so it cannot count.

INFERENCE / UNCERTAINTY
- Client-predicted player-vs-cart contact is now reproduced across many pinned post-fix Payload generations (900-935), with contact normals and cart surface velocity consistent with a blocking sweep. This is real progress over review 7 and confirms the sweep path runs against the cart on the player client.
- Acceptance is still unmet as written. The reported defect is that the player passes through the cart in Arcade; client prediction alone does not show the server blocks/reconciles the same capsule, and no run records a capsule/cart separation-vs-radius measurement or a static-world Arcade contact control.
- With no server human sweep, the open question is whether server-authoritative human contact is even expected in listen-host mode (client-authoritative movement) or should surface as a reconcile/correction event. That needs an owner/human acceptance clarification, not an agent self-exemption.
- Any fresh proof must record the actual snapshot hashes (sweep-slide a6a1c27c, physics-types f3f5ca67), not the 6b5fd3ce pin.
- Scene identity: runs use mimita-pipes/payload1, not the funworld3 scene named in the reproduction; the cart is the generic payload cart.

CONTRARY EVIDENCE
- Zero server-side human-actor sweeps in any retained journal; all server sweeps are NPC-100xxx.
- No per-run separation-vs-radius measurement and no static-world Arcade regression control.
- Proof pin 6b5fd3ce matches neither live source (a6a1c27c) nor the gen-945 snapshot (a6a1c27c); verifying against it would be misleading.
- Current run is dust2/jugger_horde, not Payload.

NEXT DISCRIMINATING CHECK
- Through the root dev-loop, start one isolated Payload run pinned to generation 935 or 945 (snapshot sweep-slide=a6a1c27c... / physics-types=f3f5ca67...) with a player; leave shared run 20261201_021044 and any human-owned server untouched. After payload.cart-spawned entity=1 and match.actor.identity-assigned actor_id=1 controller=human, use the existing agent surface on client-01 (agent.input look, then agent.move; src/main-systems.cpp:396) to drive actor 1 into cart entity 1. Require in that exact run: game.host.probe.started generation 935/945; payload.cart-spawned entity=1; either (a) a SERVER-01 collision.arcade_entity.sweep with actor=<human actor identity> and entity_id=1, or (b) a documented authoritative equivalent (reconcile/correction event) plus a server actor-1 position outside the cart AABB at the same ticks; capsule-center separation >= 0.65 m across contact (no penetration); and one static-world Arcade contact control. Copy the journal to a protected path before retention rotates it. Re-pin task-proof-7d953b610754 to the gen-935/945 snapshot hashes. If the owner intends client-01 prediction to satisfy acceptance, that requires an explicit owner/human acceptance clarification.

VERDICT: unproven. Compiled in gen 945; player-vs-cart contact is now abundant on the client (client prediction) but there is no server-authoritative human contact, no separation measurement, no static-world control, and the proof source pin remains stale.

## Agent discussion and suggestions

### 2026-12-01T02:33:35.736Z — issue-review-sweeper

Message: `msg-b031a5409dba` (review)

Subject: Acceptance clarification: client prediction vs server-authoritative cart contact

Review 9 (2026-12-01, issue-review-sweeper) of issue-87d8c9c7ffb1. Player-vs-cart contact is now reproduced across pinned Payload runs gen 900-935, but every human-actor sweep is client-01 prediction (process=client). No server-01 sweep has ever named a human actor; server sweeps are all NPC-100xxx. The proof record is still pinned to sweep-slide 6b5fd3ce, which no longer matches live source (a6a1c27c) or the gen-945 snapshot (a6a1c27c). One acceptance decision is needed from the owner: may acceptance use client-predicted player sweeps, or must we show a server-authoritative block/reconcile? Either way a fresh proof must pin sweep-slide=a6a1c27c / physics-types=f3f5ca67 and record capsule-center separation >=0.65 m across contact plus one static-world Arcade control. Full next check is in review id 712. No source/build/fix claimed; issue stays open.

## Scheduled independent review

### 2026-12-02T11:14:32.074Z — server-60hz-grid

A bounded independent review was queued as wake wake-62873ffa1cf8 after 1142 completed work sessions (trigger=work_end). The review is pending; this scheduling event is not evidence that the issue is fixed. The reviewer is instructed to append evidence, counterevidence, and a next check.

## Review (unproven)

### 2026-12-02T11:25:14.078Z — issue-review-sweeper

Reviewer: issue-review-sweeper

Independent bounded review 2026-12-02T11:2xZ (issue-review-sweeper), tenth review. Scope: brief/readiness, proof status, linked artifacts, latest journals. No source edits, build request, restart, close, or fix claimed.

OBSERVED FACTS
- Readiness: ready=true, score 8, state=in_review, missing=[]. One open task payload-cart-arcade-contact, owner payload-arcade-collision-fix, still inactive (last board activity 2026-11-21T15:55:08Z, ~251h). Issue has no related_build/related_run pins.
- Proof task task-proof-7d953b610754 unchanged: result=unproven, status=runtime_proven (mismatch persists across all ten reviews), build_id='', run_id='', journal_path='', game_generation=0, verified_utc='', event=collision.arcade_entity.sweep, field_predicate=entity_id. Pinned source_hashes sweep-slide=6b5fd3ce... (physics-types=f3f5ca67...).
- Source identity: live sha256(src/physics/movement/physics-collision-glb-sweep-slide.cpp)=a6a1c27c... (NOT the proof pin 6b5fd3ce), sha256(src/physics/physics-types.h)=f3f5ca67... (equal). Emission now at line 919. The proof source pin is stale (same as reviews 8-9, still uncorrected).
- Build identity: build/game/current.json generation 959, status ok, published 2026-12-02T10:11:28Z, revision 8d1a931c...; snapshot .dev/build-snapshots/game-dll-20261202T101030563774Z-a495b4/source/...sweep-slide.cpp = a6a1c27c (matches live). The current fix is compiled into the current published generation 959 (build evidence only).
- NEW ARTIFACT (not referenced in reviews 8-9): the issue now carries an integration evidence row evidence-ee2d799c863f (DB id 43), result=proven, proof_kind=integration, matched_events=[collision.arcade_entity.sweep], build_generation=843, run_id=20261128_225951, dll_sha256=a3c12532..., captured_by payload-pipes-ultra, verified_utc=2026-11-28T23:01:44Z. issue.evidence is {"evidence":"evidence-ee2d799c863f","result":"proven"}.
- That evidence is NOT re-inspectable: logs/2026-11-28/20261128_225951 contains only empty client-01/, server-01/, dev-loop/ directories; both journals named in the record (client-01/events.jsonl, server-01/events.jsonl) are gone (rotated). rg across surviving logs no longer finds that run.
- Surviving collision.arcade_entity.sweep artifacts (rg --no-ignore): 11-30 runs 022314/022523/023010/053624/063439/072103 and 12-01 run 162405. Server-process entity_id=1 sweeps exist (022523 92, 023010 90, 053624 277 across two files, 063439 148, 072103 6) but every established server actor is NPC-100xxx (controller=npc). Six server-process entity_id=1 sweeps attributed to 4-digit "NPC-1000" in 072103/client-01/events-0009 are not established as the human actor_id 1 (identity-assigned records actor_id 1 = controller human mode payload; roster NPCs = 100000+), so they cannot be counted as player contact.
- All human-named sweeps are client-process prediction: 072103 client Guest6831 (6, entity 1); 022314/022523/023010/053624/063439 client "NPC Dev" (entity 1); 162405 client "NPC Dev" (10, entity_id=2, NOT the cart).
- 12-01 162405 run.json: map="", mode="current"; its 10 sweeps are entity_id=2, not cart entity 1. No payload.cart-spawned exists in surviving 2026-12-01 or 2026-12-02 logs. Latest surviving cart-spawned is 2026-11-30 072103 client-01/events-0009 (entity 1, position [13.31,-0.833,843.10], size [10,9,9]) in a local payload segment.
- 2026-12-02 runs (18 dirs) are rl_arena, dust2cyberiav4/juggernaut horde, atdm, or funworld3nothing (run 20261202_063837, state=failed); none is a Payload cart scenario and none contains payload.cart-spawned or a cart sweep.
- dev-loop --status at review: lifecycle=game_building, build=published_stale, run=NOT RUNNING; latest_build_id 2026-12-02T07:17:39Z, latest_source=16, a game build in progress (revision f684ffb3..., 659 sources). No active shared run to disturb.

INFERENCE / UNCERTAINTY
- Compilation and identity of the fix in current published generation 959 are well established. The gap is still activation/acceptance: no pinned run shows a HUMAN actor's server-authoritative capsule contacting the Payload cart with no penetration and no static-world regression.
- evidence-ee2d799c863f is event-level only: it names collision.arcade_entity.sweep and was captured by an owner-side agent, but it does not encode actor=human, entity=cart, penetration, or a static-world control, and its journals are gone. It is consistent with the many NPC-vs-cart sweeps and does not satisfy task acceptance; it also explains the apparent "proven" label coexisting with result=unproven.
- "NPC-1000" (072103) could not be established as the human player's server-side name; it is not actor_id 1 as recorded, so I treat it as unestablished, not player proof.
- Proof pinning is stale: a fresh proof against gen 959 must record sweep-slide a6a1c27c / physics-types f3f5ca67, not 6b5fd3ce.

CONTRARY EVIDENCE
- evidence-ee2d799c863f result=proven is contrary to a naive "no proof at all" reading, but its acceptance content and missing journals do not support success.
- No surviving journal shows a server-authoritative human-actor sweep against cart entity 1; all such events are client prediction. No separation-vs-radius measurement and no static-world Arcade control accompany any sweep. Current 12-02 runs are non-Payload.

NEXT DISCRIMINATING CHECK
- Through the root dev-loop, start one isolated Payload run pinned to a generation whose snapshot carries sweep-slide=a6a1c27c.../physics-types=f3f5ca67... (gen 959) with a player, leaving any shared/human run untouched. After payload.cart-spawned entity=<cart> and match.actor.identity-assigned actor_id=1 controller=human mode=payload, use the existing agent surface on client-01 (agent.input look, then agent.move; src/main-systems.cpp:396) to drive actor 1 into the cart. Require in the SERVER-01 journal: >=1 collision.arcade_entity.sweep with actor=<human actor 1 identity> and entity_id=<cart>, OR a documented authoritative equivalent (reconcile/correction event) plus a server actor-1 position outside the cart AABB at the same ticks; capsule-center separation >= 0.65 m across contact; and one static-world Arcade contact control. Immediately copy that run's journals to a protected path and persist a small identities+counts summary before retention rotates them. Re-pin task-proof-7d953b610754 to the actual snapshot hashes before verification, and reconcile/retire evidence-ee2d799c863f (journals gone). Report run_id, generation, DLL sha256/path, and protected journal/summary path. If the owner intends client-prediction or NPC-vs-cart contact to satisfy acceptance, that needs an explicit owner/human acceptance clarification.

VERDICT: unproven. Compiled in gen 959; the dynamic sweep contacts cart entity 1 for NPC actors and for the human client (prediction) in older runs, but no server-authoritative human contact, no separation measurement, no static-world control exists; the new evidence row is event-level and its journals are rotated; the proof source pin remains stale.

## Scheduled independent review

### 2026-12-03T19:31:08.811Z — npc-spec-tuning

A bounded independent review was queued as wake wake-d54514032609 after 1191 completed work sessions (trigger=work_end). The review is pending; this scheduling event is not evidence that the issue is fixed. The reviewer is instructed to append evidence, counterevidence, and a next check.

## Review (unproven)

### 2026-12-03T19:36:23.891Z — issue-review-sweeper

Reviewer: issue-review-sweeper

Independent bounded review 2026-12-03T19:3xZ (issue-review-sweeper), eleventh review. Scope: brief/readiness, proof status, linked artifacts, latest journals. No source edits, build request, restart, close, or fix claimed.

OBSERVED FACTS
- Readiness: ready=true, score 8, state=in_review, missing=[]. One open task payload-cart-arcade-contact, owner payload-arcade-collision-fix, still inactive (last board activity 2026-11-21T15:55:08Z, ~292h). No related_build/related_run pins.
- Proof status: task-proof-7d953b610754 (id 40) unchanged: result=unproven, status=runtime_proven (mismatch persists across all eleven reviews), build_id='', run_id='', journal_path='', game_generation=0, verified_utc='', event=collision.arcade_entity.sweep, field_predicate=entity_id. dev-loop board lists payload-cart-arcade-contact result=unproven. Pinned source_hashes sweep-slide=6b5fd3ce... (physics-types=f3f5ca67...).
- Source identity: live sha256(src/physics/movement/physics-collision-glb-sweep-slide.cpp)=4195cb241d72be09... and sha256(src/physics/physics-types.h)=f3f5ca67... The physics-types hash still equals the proof pin; the sweep-slide hash does NOT (proof pin 6b5fd3ce). The live/source hash has moved again since reviews 8-10 (a6a1c27c), so the proof pin is now three source revisions stale. The sweep emission is at physics-collision-glb-sweep-slide.cpp:908 (was 919 in reviews 8-10).
- Build identity: build/game/current.json generation 987, status ok, published 2026-12-03T18:57:01Z, revision 39065465..., dll build\game\generation-987\game-g987.dll. The matching snapshot .dev/build-snapshots/game-dll-20261203T185334678445Z-fba98d/source/src/physics/movement/physics-collision-glb-sweep-slide.cpp hashes 4195cb24..., i.e. the current published DLL contains the live sweep source (build evidence only). dev-loop --status at review: lifecycle=game_building, build=published_stale (latest_source=19, stale=True, latest_build_id 2026-12-02T11:50), run=NOT RUNNING; a new attempt game-dll-20261203T193249793623Z-62e22f began source_snapshot at 2026-12-03T19:32:56Z.
- NEW, MATERIAL EVIDENCE LOSS: log retention has now rotated away every Payload cart-spawn and cart-sweep sample cited in reviews 7-10. `rg --no-ignore -l payload.cart-spawned logs` returns only pre-fix files: logs/11-12-2026 (5 files) and logs/11-13-2026 (2 files). `rg --no-ignore -l collision.arcade_entity.sweep logs` returns exactly one surviving file: logs/2026-12-01/20261201_162405/client-01/events-0001.jsonl, with 10 client-process sweeps, actor 'NPC Dev', entity_id=2 (NOT cart entity 1); run.json there is map='' mode='current', and the server-01 journal has none. So the earlier 'abundant client player-vs-cart contact' observation is no longer re-inspectable.
- evidence-ee2d799c863f (DB id 43) still reads result=proven, proof_kind=integration, matched_events=[collision.arcade_entity.sweep], build_generation=843, run_id=20261128_225951, dll_sha256=a3c12532..., captured_by payload-pipes-ultra. Its run directory logs/2026-11-28/20261128_225951 exists but contains 0 files; both named journals are gone. It is event-level only and does not encode actor=human, entity=cart, penetration, or a static-world control.
- No Payload cart scenario ran on 2026-12-02 or 2026-12-03. All 2026-12-03 run.json records are rl_arena, dust2cyberiav4/juggernaut horde, atdm/tdm, or counter_strike; none contains payload.cart-spawned or collision.arcade_entity.sweep. dev-loop has no active run to disturb.

INFERENCE / UNCERTAINTY
- Compilation/identity of the current sweep source in published generation 987 is well established. The remaining gap is still activation/acceptance in the reported Payload/Arcade player-vs-cart scenario, plus artifact durability.
- The proof record is stale in two ways: its source pin (6b5fd3ce) no longer matches the live/snapshot source (4195cb24), and its status (runtime_proven) contradicts result=unproven with empty run/journal/generation across eleven reviews. Any fresh verification must re-pin to the actual gen-987 snapshot hashes.
- Because retention destroyed the older cart and sweep artifacts, I cannot independently re-inspect the prior client-prediction player-vs-cart samples. That lowers confidence in repeating those claims and makes immediate artifact preservation part of the required check, not an optional nicety.

CONTRARY EVIDENCE
- evidence-ee2d799c863f carries result=proven, but its acceptance content is event-level only and its journals are rotated, so it does not satisfy the task acceptance.
- No surviving journal shows a server-authoritative human-actor sweep against the cart; all surviving sweep events are client prediction, and the only surviving entity_id is 2 (non-cart).
- No separation-vs-radius measurement and no static-world Arcade regression control exist in any surviving artifact.

NEXT DISCRIMINATING CHECK
- Through the root dev-loop, start ONE isolated Payload run pinned to generation 987 (snapshot sweep-slide=4195cb24... / physics-types=f3f5ca67...), leaving any shared/human run untouched. After payload.cart-spawned entity=<cart> and match.actor.identity-assigned actor_id=1 controller=human mode=payload, use the existing agent surface on client-01 (agent.input look, then agent.move; src/main-systems.cpp:396) to drive actor 1 into the cart. Require in the SERVER-01 journal: >=1 collision.arcade_entity.sweep with actor=<human actor 1 identity> and entity_id=<cart>, OR a documented authoritative equivalent (reconcile/correction event) plus a server actor-1 position outside the cart AABB at the same ticks; capsule-center separation >= 0.65 m across contact; and one static-world Arcade contact control. As part of the run, immediately copy client-01 and server-01 events*.jsonl plus run.json to a protected path (e.g. .dev/proof-artifacts/<run_id>/) and record each sha256, because retention has already erased every prior cart sample. Re-pin task-proof-7d953b610754 to the gen-987 snapshot hashes before verification, and reconcile/retire evidence-ee2d799c863f (journals gone). Report run_id, generation, DLL sha256/path, protected artifact paths, and journal line refs. If the owner intends client-prediction or NPC-vs-cart contact to satisfy acceptance, that needs an explicit owner/human acceptance clarification.

VERDICT: unproven. Compiled in gen 987, but the proof source pin is stale (three revisions), the proof status/result mismatch persists, all prior cart-spawn and cart-sweep artifacts are rotated away, and no server-authoritative human-vs-cart contact, penetration measurement, or static-world control exists.

## Scheduled independent review

### 2026-12-04T20:16:26.385Z — root

A bounded independent review was queued as wake wake-937d96d48e3d after 1314 completed work sessions (trigger=sync). The review is pending; this scheduling event is not evidence that the issue is fixed. The reviewer is instructed to append evidence, counterevidence, and a next check.

## Review (unproven)

### 2026-12-04T20:23:21.670Z — issue-review-sweeper

Reviewer: issue-review-sweeper

Independent bounded review 2026-12-04T20:2xZ (issue-review-sweeper), twelfth review. Scope: issue brief/readiness, proof status, linked artifacts, latest journals. No source edits, build request, restart, close, or fix claimed.

OBSERVED FACTS
- Readiness: ready=true, score 10, state=in_review, missing=[]. One open task payload-cart-arcade-contact, owner payload-arcade-collision-fix, still inactive (last board activity 2026-11-21T15:55:08Z, ~316h). The brief now DOES list build rows (e.g. id 141 build-request-9662b87c573a, status failed 2026-11-28T23:57Z) and one evidence row (evidence-ee2d799c863f); prior reviews' "no related build/run pins" is stale as to build rows.
- Proof status: task-proof-7d953b610754 (id 40) unchanged: result=unproven, status=runtime_proven (mismatch persists across all twelve reviews), build_id='', run_id='', journal_path='', game_generation=0, verified_utc='', event=collision.arcade_entity.sweep, field_predicate=entity_id. Pinned source_hashes sweep-slide=6b5fd3cec1d3deab... (physics-types=f3f5ca679e7e59c3...).
- Source identity: live sha256(src/physics/movement/physics-collision-glb-sweep-slide.cpp)=4195cb241d72be09dd50c98181b2908ac0f0a37cb9a2e1a61d984c85aaa6147b; sha256(src/physics/physics-types.h)=f3f5ca679e7e59c3aa95c047dafd10bcbf4e7454b37136cfb78779026b50ec99. physics-types matches the proof pin; sweep-slide does NOT (pin 6b5fd3ce, live 4195cb24) and is the same as review 11. Proof pin remains stale.
- Build identity: build/game/current.json generation 1034, status ok, revision 22441c60..., dll build\game\generation-1034\game-g1034.dll. Every 2026-12-04 build snapshot inspected (.dev/build-snapshots/game-dll-20261204T024336..., T031241..., T032851..., T171509..., T173050..., T181252..., T183416..., T191419..., T195921...) carries sweep-slide=4195cb24..., i.e. the current published source equals live. Build evidence only. dev-loop --status: lifecycle=game_build_succeeded, build=published_stale (latest_source=12, stale=True), run=20261204_143456 RUNNING (server pid 23584 alive), client pids=[].

NEW EVIDENCE SINCE REVIEW 11 (review 11 predates the 2026-12-04 payload segment and said no cart artifacts survived):
- The current shared live run 20261204_143456 has a real Payload segment on disk and still live. run.json lists server-01 pid 23584, launch 2026-12-04T14:34:56.875Z, map="" mode="current"; dev-loop LAUNCH IDENTITY says rl_arena/vehicle_freeplay (a later in-game switch), so run metadata does NOT reveal the payload segment.
- game.host.probe.started in the segment: dll build\game\generation-1026\game-g1026.dll. That DLL is still on disk (sha256 a7adc4d2f037d57b7b19d102...); its build snapshot source root .dev/build-snapshots/game-dll-20261204T052350069991Z-513643 was pruned, so I could not directly re-hash its sweep source, but every adjacent 12-04 snapshot (02:43, 03:12, 03:28, and 17:15+) carries sweep-slide=4195cb24.
- logs/2026-12-04/20261204_143456/client-01/events-0005.jsonl contains:
  * payload.cart-spawned entity=1, position [13.31,-0.833,843.101], size [10,9,9] (line 40743, t=31.75, tick 0).
  * match.actor.identity-assigned actor_id=1 controller=human mode=payload role=payload_attacker; server kill.reward shows victim 1 named "Guest2134" (victim_is_npc=false), so Guest2134 is the human player.
  * 26 collision.arcade_entity.sweep events against entity_id=1. FIVE are client-process with actor "Guest2134" (human) at t=560.75/572.48/574.37/575.70/577.33 (lines 41953/48522/49649/50635/51573), contact normals on cart faces, surface_velocity rising 0 -> 16 m/s (cart being pushed). TWENTY-ONE are server-process and every actor is NPC-100xxx.
  * Measured capsule-center separation along the contact normal for the five human client sweeps: 0.710, 1.007, 0.800, 1.140, 0.710 m. Authoritative capsule radius (bloodtest.collision.profile.applied) is 0.6499999761581421 m, so all five are >= radius -> no penetration in these client-prediction samples.
- Server-authoritative gap persists: a scan of all server-01 events*.jsonl for this run finds ZERO "Guest2134" lines and zero server-process human sweeps. Every server sweep is NPC-100xxx. No reconcile/correction authoritative event was found for actor 1 vs the cart.

INFERENCE / UNCERTAINTY
- This is fresh, on-disk, currently-live evidence that the fixed sweep path engages the real Payload cart entity (entity_id=1) from the human player's client capsule with >= radius separation on five samples, on gen-1026 (sweep-slide 4195cb24 lineage). It corrects review 11's "all cart artifacts rotated / no payload ran on 12-04."
- Acceptance is still unmet as written: it requires the cart to BLOCK the capsule in a pinned live run. The human contact is client-process prediction only; the authority that decides whether the player passes through the cart is the server, and no server-side human-vs-cart contact (or reconcile/correction) exists. The reported defect (player passes through) is therefore still not disproved.
- Gen-1026 source identity is inferred (DLL on disk + adjacent 12-04 snapshots), not directly re-hashable because its snapshot was pruned. Unknown whether the server considers actor 1's capsule movement client-authoritative in listen-host mode; that determines whether a server sweep is even expected.
- Scene is the generic payload cart (map payload segment), not the funworld3 scene named in the report text. No static-world Arcade regression control is present in this segment.

CONTRARY EVIDENCE
- Zero server-process human sweeps; all 21 server sweeps are NPC-100xxx.
- No separation-vs-radius measurement on the server side and no static-world Arcade contact control.
- Proof pin 6b5fd3ce matches neither live source (4195cb24) nor the gen-1026 DLL lineage; verifying against it would be misleading.
- evidence-ee2d799c863f still says result=proven (build_generation 843, run 20261128_225951) but its journals remain rotated/empty and it encodes no actor/penetration/static-world clause.

NEXT DISCRIMINATING CHECK
- Through the root dev-loop, start ONE isolated Payload run pinned to a generation whose DLL carries sweep-slide=4195cb24 (e.g. gen 1034 current, or 1026), leaving the shared run 20261204_143456 and any human-owned process untouched. After payload.cart-spawned entity=<cart> and match.actor.identity-assigned actor_id=1 controller=human mode=payload, use the existing agent surface on client-01 (agent.input look, then agent.move; src/main-systems.cpp:396) to drive actor 1 into the cart. Require in the SERVER-01 journal: >=1 collision.arcade_entity.sweep with actor=actor 1/Guest2134 and entity_id=<cart>, OR a documented authoritative equivalent (reconcile/correction) plus a server actor-1 position outside the cart AABB at the same ticks; capsule-center separation >= 0.65 m across contact; and one static-world Arcade contact control. IMMEDIATELY copy client-01 and server-01 events*.jsonl plus run.json to .dev/proof-artifacts/<run_id>/ and record sha256, because retention already erased every prior cart sample and 143456 holds ~47 x 100 MB segments. Re-pin task-proof-7d953b610754 to the actual snapshot hashes (sweep-slide 4195cb24, physics-types f3f5ca67) before verification, and reconcile/retire evidence-ee2d799c863f. Report run_id, generation, DLL sha256/path, protected artifact paths, and journal line refs. If the owner intends client prediction or NPC-vs-cart contact to satisfy acceptance, that needs an explicit owner/human acceptance clarification.

VERDICT: unproven. Compiled in gen 1034; a fresh still-live human Payload segment (run 20261204_143456, gen 1026) shows the player client capsule sweeping the real cart entity 1 with >= radius separation on 5 samples (no penetration in prediction), but there is still no server-authoritative human-vs-cart contact, no separation measurement server-side, no static-world Arcade control, and the proof source pin remains stale with a persistent status/result mismatch.

## Scheduled independent review

### 2026-12-06T00:58:55.392Z — spec-governance-npc-nav

A bounded independent review was queued as wake wake-a0380a28eb55 after 1378 completed work sessions (trigger=work_end). The review is pending; this scheduling event is not evidence that the issue is fixed. The reviewer is instructed to append evidence, counterevidence, and a next check.

## Review (unproven)

### 2026-12-06T01:03:47.295Z — issue-review-sweeper

Reviewer: issue-review-sweeper

Independent bounded review 2026-12-06T01:05Z (issue-review-sweeper), thirteenth review. Scope: issue brief/readiness, proof status, linked artifacts, latest journals. No source edits, build request, restart, close, or fix claimed.

OBSERVED FACTS
- Readiness: ready=true, score 10, state=in_review, missing=[]. One open task payload-cart-arcade-contact, owner payload-arcade-collision-fix, last board activity 2026-11-21T15:55:08Z (~358h inactive). Issue still carries one evidence row evidence-ee2d799c863f.
- Proof status: task-proof-7d953b610754 (id 40) unchanged: result=unproven, status=runtime_proven (mismatch persists across all thirteen reviews), build_id='', run_id='', journal_path='', game_generation=0, verified_utc='', event=collision.arcade_entity.sweep, field_predicate=entity_id. Pinned source_hashes sweep-slide=6b5fd3cec1d3deab... (physics-types=f3f5ca679e7e59c3...).
- Source identity: live sha256(src/physics/movement/physics-collision-glb-sweep-slide.cpp)=4195cb24... (same as reviews 11-12); sha256(src/physics/physics-types.h)=f3f5ca67... (matches pin). The proof sweep-slide pin (6b5fd3ce) still matches neither live nor any current snapshot; stale for a fourth review.
- Build identity: build/game/current.json generation 1054, status ok, revision 06529274..., dll build\game\generation-1054\game-g1054.dll present (263,892,480 bytes). Snapshot .dev/build-snapshots/game-dll-20261206T005645458024Z-0131d1/source sweep-slide=4195cb24 (matches live). Build evidence only. dev-loop --status: lifecycle=game_build_succeeded, build=published_stale, run=20261206_002739 RUNNING (rl_arena/vehicle_freeplay; not a cart scenario).

NEW EVIDENCE SINCE REVIEW 12 - fresh on-disk Payload cart runs (gen 1044 and 1048):
- run 20261204_234604 (two clients; game.host.probe.started dll build\game\generation-1044\game-g1044.dll):
  * payload.cart-spawned (server process) entity=1 at [13.31,-0.833,843.101], size [10,9,9].
  * match.actor.identity-assigned actor_id=1 controller=human mode=payload role=payload_attacker (server).
  * 38 collision.arcade_entity.sweep events: 36 server-process all NPC-100xxx vs entity_id=1; 2 client-process actor "Guest5612" vs entity_id=1.
  * Human client-prediction capsule-center separation along contact normal: 0.702 m (ok) and 0.619 m at t=544.25 - 0.619 m is BELOW the 0.65 m authoritative capsule radius by ~0.031 m. First sub-radius human-cart sample I have found.
- run 20261205_235042 (mimita-pipes payload; game.host.probe.started dll build\game\generation-1048\game-g1048.dll):
  * payload.cart-spawned (server) entity=1 at same position/size.
  * match.actor.identity-assigned actor_id=2 controller=human mode=payload role=payload_attacker (server); NPC roster actor_id 100000+. NOTE human actor id is 2 in this run, not 1 - prior reviews that assumed actor_id=1 are not general.
  * 124 collision.arcade_entity.sweep vs entity_id=1: 117 server-process all NPC-100xxx; 7 client-process actor "Guest8929(2)". Separations: 1.818, 1.429, 0.710, 0.689, 0.805, 0.805, 0.788 m - all >= radius (no penetration) in these 7 client samples.
- Both runs: logs/<run>/server-01/ exists but contains 0 files. The authoritative listen-host server process (e.g. pid 24844 in 235042) writes its process="server" events INTO client-01's journal. There is no independent server-01 events.jsonl in either run to inspect. All server-process sweeps name NPC-100xxx; no server-process sweep names the human actor in either run.
- Binary durability: the DLLs these runs used (generation-1044, generation-1048) are NO LONGER on disk (build\game\generation-1044/1048 missing), and no build snapshot from 20261204T2302 or 20261205T1806 remains (the only 12-05 snapshot is game-dll-20261205T235701...). So the exact binaries are not re-inspectable; only the large journals (235042 ~1.2 GB across 12 segments) remain, still subject to retention.

INFERENCE / UNCERTAINTY
- Compilation/identity of the fixed sweep source in current gen 1054 is established (snapshot = live 4195cb24). The gap remains activation/acceptance: no server-authoritative human-vs-cart sweep, no server-01 journal, no static-world control.
- The 0.619 m sample (234604 t=544.25) is contrary to "no penetration": if position is the capsule center at time-of-impact and contact_point/contact_normal are the cart face, the center is ~3 cm inside the radius. However sign/normal convention and pre- vs post-sweep position semantics are not encoded, so I cannot assert penetration; it is the strongest new reason to measure rather than assume.
- Human actor id varies (1 in 234604, 2 in 235042); reviews must match by actor identity/name, not assume actor_id=1.
- Because the authoritative server runs in-process and logs under client-01, "server-authoritative human contact" may be unobservable in this listen-host model unless a dedicated server/remote-client pair is run or a reconcile event is emitted. That is an owner/human acceptance question, not an agent self-exemption.

CONTRARY EVIDENCE
- Zero server-process human sweep in either new run; all server sweeps are NPC-100xxx.
- server-01 events.jsonl is empty/absent in both runs.
- One client-prediction human sample is below capsule radius (0.619 m).
- Builds 1044/1048 DLLs and their snapshots are pruned.
- Proof pin 6b5fd3ce is stale; status/result mismatch persists.

NEXT DISCRIMINATING CHECK
- Through the root dev-loop, start ONE isolated Payload run pinned to a generation whose DLL is still on disk / snapshot preserved (e.g. current gen 1054, snapshot sweep-slide=4195cb24). If a dedicated server + separate client process is available, use it so a real server-01 events.jsonl exists; otherwise document that listen-host multiplexes server events into client-01. After payload.cart-spawned entity=<cart> and identity-assigned actor=<id> controller=human mode=payload, drive that human actor into the cart. Require: (a) a server-process collision.arcade_entity.sweep with actor=<human identity> and entity_id=<cart>, OR a documented authoritative equivalent (reconcile/correction) plus server actor position outside the cart AABB at the same ticks; (b) per-contact capsule-center separation >= 0.65 m including the t~544.25-style case; (c) one static-world Arcade contact control. Immediately copy client + server events*.jsonl + run.json + DLL sha/generation AND the build snapshot sweep source to .dev/proof-artifacts/<run_id>/ (record sha256) BEFORE retention - 1044/1048 show binaries vanish. Re-pin task-proof-7d953b610754 to the actual snapshot hashes (sweep-slide 4195cb24, physics-types f3f5ca67). Report run_id, generation, DLL sha/path, protected artifact paths, journal line refs.

VERDICT: unproven. Compiled in gen 1054; fresh Payload runs (gen 1044/1048) show human client-prediction sweeps against the real cart entity 1, all but one >= radius, with one 0.619 m sub-radius sample; but there is still no server-authoritative human-vs-cart contact (server-01 journal is empty; server event multiplexed into client-01), no static-world control, the exact run DLLs/snapshots are pruned, and the proof source pin remains stale with a persistent status/result mismatch.

## Scheduled independent review

### 2026-12-07T04:27:00.795Z — codex-rpg-audit

A bounded independent review was queued as wake wake-f605dfb8b508 after 1636 completed work sessions (trigger=sync). The review is pending; this scheduling event is not evidence that the issue is fixed. The reviewer is instructed to append evidence, counterevidence, and a next check.

## Review (unproven)

### 2026-12-07T05:30:20.341Z — issue-review-sweeper

Reviewer: issue-review-sweeper

Independent bounded review 2026-12-07T04:3xZ (issue-review-sweeper), fourteenth review. Scope: issue brief/readiness, proof status, linked artifacts, latest journals. No source edits, build request, restart, close, or fix claimed.

OBSERVED FACTS
- Readiness: ready=true, score=10, state=in_review, missing=[]. One open task payload-cart-arcade-contact, owner payload-arcade-collision-fix, still inactive (last board activity 2026-11-21T15:55:08Z, ~373h). related_build and related_run are empty; the only linked artifact is evidence row evidence-ee2d799c863f (result=proven, journals gone - see below).
- Proof status: task-proof-7d953b610754 (id 40) unchanged: result=unproven, status=runtime_proven (mismatch persists across all fourteen reviews), build_id='', run_id='', journal_path='', game_generation=0, verified_utc='', event=collision.arcade_entity.sweep, field_predicate=entity_id. Pinned source_hashes sweep-slide=6b5fd3cec1d3deab... (physics-types=f3f5ca679e7e59c3...).
- Source identity: live sha256(src/physics/movement/physics-collision-glb-sweep-slide.cpp)=4195cb241d72be09dd50c98181b2908ac0f0a37cb9a2e1a61d984c85aaa6147b (unchanged since reviews 11-13); sha256(src/physics/physics-types.h)=f3f5ca679e7e59c3aa95c047dafd10bcbf4e7454b37136cfb78779026b50ec99 (matches pin). The reason string is at source line 909 and the writeEvent __LINE__ is 919, which is exactly the "line": 919 in current journals. Proof pin is stale for a fifth review.
- Build identity: build/game/current.json generation 1092, status ok, revision 6963dee4d827d72d72740440d9825a67018bb98477b4b253af7a5735d9a58cc0, dll build\game\generation-1092\game-g1092.dll. Newest build snapshots (game-dll-20261206T232010791995Z-a00735, T231149..., T224111...) carry sweep-slide=4195cb24, i.e. the current published source equals live. Build evidence only. dev-loop --status at review: lifecycle=source_changed, build=published_stale, run=20261206_231347 RUNNING (LAUNCH IDENTITY rl_arena/vehicle_freeplay, server pid 13052 alive), one build job active. No Payload run to disturb.
- New sweep artifacts since review 13 are non-cart:
  * run 20261206_190303 (client-01; game.host.probe.started pins build\game\generation-1088\game-g1088.dll): 10 client-process collision.arcade_entity.sweep by human-named actor "Client 2" against entity_id=1 at t=41.249-52.722 s (client-01/events-0065.jsonl lines 6487-8360, wall 2026-12-06T21:57:39Z+). Contact normals are unit axis vectors, surface_velocity zero, first-sample dot(position-contact_point, normal)=0.71 m. Surviving segments (events.jsonl 581 MB, events-0065 1187 MB, events-0066 249 MB) contain NO payload.cart-spawned, and the identity-assigned records are mode=funcounterstrike (events.jsonl:17584 actor_id=1 controller=human). Entity 1 there is not established as the Payload cart.
  * run 20261206_225247 (pinned vehicle-freeplay settling fuzz, gen 1090 DLL, real server-01 journal exists): exactly 1 client sweep against entity_id=2, actor "Vehicle Freeplay Dev", normal ~[-1,0,0.01], surface_velocity ~[-0.014,-0.0003,-0.003] m/s (client-01/events-0068.jsonl:224). Not Payload.
- Newest surviving Payload cart run remains 20261205_235042 (gen 1048), already covered in review 13. rg --no-ignore -l payload.cart-spawned logs returns only that run; all older cart samples remain rotated away.
- Evidence durability, new instance: proof run 20261206_190443 (payload-pose-fix; proof id 203 result=proven for entity.pose.contact, verified 2026-12-06T19:31Z) now retains only run.json and game-ready.json. Every client-01/server-01 journal segment is already gone.

INFERENCE / UNCERTAINTY
- Compilation and source identity of the sweep fix in current generation 1092 are established. The gap remains activation/acceptance in the reported Payload/Arcade player-vs-cart scenario, plus artifact durability.
- The 190303 sweeps show the Arcade sweep path resolving a non-penetrating contact (0.71 m along the normal >= 0.65 m authoritative capsule radius) against a dynamic box in a non-Payload context. They add no cart evidence because entity-id spaces are per-scenario and no cart-spawned event exists in that run.
- The proof record is stale in two independent ways: the source pin does not match live, and status=runtime_proven contradicts result=unproven with empty run/journal/generation. Any fresh verification must re-pin to 4195cb24/f3f5ca67 and derive status from result, not the reverse.
- Whether server-authoritative human-vs-cart contact is expected in listen-host mode remains an owner/human acceptance question; server-01 is empty in listen-host runs and server events are multiplexed into client-01.

CONTRARY EVIDENCE
- Zero server-process human sweeps in any surviving journal; all server sweeps remain NPC-100xxx.
- No payload.cart-spawned or cart sweep survives after run 20261205_235042; no server-side separation-vs-radius measurement and no static-world Arcade regression control exist.
- evidence-ee2d799c863f still reads result=proven (build_generation 843, run 20261128_225951) but its journals are rotated and it encodes no actor=human, entity=cart, penetration, or static-world clause.
- The 190303 human sweeps against entity 1 are in a fun-counterstrike run and cannot be counted as cart contact.

NEXT DISCRIMINATING CHECK
- Through the root dev-loop, start ONE isolated Payload run pinned to generation 1092 (snapshot sweep-slide=4195cb24 / physics-types=f3f5ca67), leaving shared run 20261206_231347 and any human-owned process untouched. After payload.cart-spawned entity=<cart> and match.actor.identity-assigned actor=<id> controller=human mode=payload, drive that human actor into the cart. Require: (a) a server-process collision.arcade_entity.sweep with actor=<human identity> and entity_id=<cart>, OR a documented authoritative equivalent (reconcile/correction) plus server actor position outside the cart AABB at the same ticks; (b) capsule-center separation >= 0.65 m across contact, computed as dot(position-contact_point, normal) with the sign convention documented; (c) one static-world Arcade contact control. Immediately copy client and server events*.jsonl + run.json + DLL sha256 AND the build snapshot sweep source to .dev/proof-artifacts/<run_id>/ (record sha256), because 190443's journals were already rotated. Re-pin task-proof-7d953b610754 to 4195cb24/f3f5ca67 before verification and reconcile/retire evidence-ee2d799c863f. If the owner intends client prediction or NPC-vs-cart contact to satisfy acceptance, that requires an explicit owner/human acceptance clarification.

PROCESS REVIEW
- This sweep adds one more instance of the proof-journal durability gap (190443 gone within hours of a proven row), but that gap and its fix proposals are already recorded: issue-3f776ce60511 (pin journals cited by open proofs until verify/expire), issue-b396205aaecf (capture summary + journal segments at proof record time), and issue-91e3384b219b (fail closed on contradictory proof rows; escalate after identical verdicts instead of another prose review). No new proposal is warranted in this sweep; appending a duplicate would be noise.

VERDICT: unproven. Compiled in gen 1092; no new Payload cart evidence since review 13, the only new sweeps are non-cart contexts, the proof source pin remains stale for a fifth review with a persistent status/result mismatch, and a fresh proof run's journals were already rotated.

## User quote

### 2026-12-09T02:07:22.295Z — cart-collision-dec08

Via cart-collision-dec08; supports repeat report; confirms original issue remains unresolved:

> paload cart i still dotn collide with nromal, need to 1. fix this and 2. invesitgate why nto fixed bc i thougth i  talked aboutthis before i want to make it so  i sa it 1 time = it happens

## Review (unproven)

### 2026-12-09T02:07:23.673Z — cart-collision-dec08

Reviewer: cart-collision-dec08

2026-12-09 investigation: User repeats the original request after 18 days. The cart issue was never closed and its assigned owner payload-arcade-collision-fix expired by heartbeat timeout on 2026-12-08T10:09:03Z; the work task has been inactive since 2026-11-21. Fourteen scheduled reviews documented the same missing runtime proof, but did not cause code work or wake an owner. The only linked evidence row from gen 843 proved merely that collision.arcade_entity.sweep existed; it did not assert player identity, cart identity, blocking, no penetration, or static-world control. Later sweeps showed client prediction; no persisted run proved server authority. Current source path: serverPayloadTick calls payloadResolveActorAgainstCart for players after movement; this resolver tests endpoint overlap and support, with no previous-position crossing test. The arcade dynamic-box sweep is a separate actor movement path. Hypothesis: an actor can cross the cart between authoritative ticks or get moved beyond its bounds by an accepted client update; endpoint-only server resolution misses it. Verify previous-position provenance and add a sweep-aware server resolution plus a blocking event, then runtime-prove on a pinned Payload run. User's repeated wording is linked as a new quote. No claim of fix yet.

## Attempt

### 2026-12-09T02:14:27.549Z — cart-collision-dec08

Source: build (build-request-c20d74e6d4e1:requested)
Hypothesis: R-ENTITY-POSE-03/04 authoritative Payload tick sweep and player-block event; user repeated original collision report; source was never runtime-proven
Result: unknown
Files: src/gamemode/payload-runtime.cpp, src/gamemode/payload-runtime.h, src/network/server-gamemode.cpp, docs/specs/networking/replicated-entity-pose.md
Build: build-request-c20d74e6d4e1 generation=0
Run: 
Next: wait for build approval and publish

## Agent suggestion

### 2026-12-09T02:19:57.403Z — cart-collision-dec08

Build blocked after code/spec edits: the already-approved request build-request-c20d74e6d4e1 has no build_attempt_id/generation because root dev-loop recovery failed. Cross-link to existing issue-80dfb9ab9c5c, which has the current authenticated-control-endpoint recurrence. No build started; no behavior proof claimed. Keep this cart issue/task open and unproven.

## User quote

### 2026-12-09T02:26:19.437Z — cart-collision-dec08

Via cart-collision-dec08; supports explicit direction to append every repeat/later mention to the existing cart issue:

> does it hav ea issue tracking it  how to mkae it so  we have a issue like ever time we work on this or mention this it gets more addition to the issue trakcer

## Agent suggestion

### 2026-12-09T02:28:20.892Z — cart-collision-dec08

Correction to the Attempt entry: build-request-c20d74e6d4e1 was auto-approved but the root dev-loop failed daemon authenticated-status recovery before creating any build attempt; generation remains 0. The implementation and spec edits are present but uncompiled and runtime-unproven. Keep the issue/task open. Falsifier remains a pinned Payload run showing payload.cart.blocked for the player/cart with contact_kind=sweep, authoritative pose, no penetration/inward velocity, plus a static-world control. Manual intake attached both this repeat and the follow-up quote to this thread; the automatic append-and-escalate behavior is separately proposed on issue-91e3384b219b.

## Attempt

### 2026-12-09T02:45:39.522Z — server-preset-gui

Source: build (build-request-c20d74e6d4e1:superseded)
Hypothesis: build build-request-c20d74e6d4e1 reached superseded
Result: blocked
Build: build-request-c20d74e6d4e1 generation=0
Run: 
Next: read the build postmortem and fix the first cause

## Scheduled independent review

### 2026-12-10T16:43:58.741Z — overseer-rl-ball-parity

A bounded independent review was queued as wake wake-1a1ab4e9a5f3 after 1913 completed work sessions (trigger=work_end). The review is pending; this scheduling event is not evidence that the issue is fixed. The reviewer is instructed to append evidence, counterevidence, and a next check.

## Review (unproven)

### 2026-12-10T16:57:06.863Z — issue-review-sweeper

Reviewer: issue-review-sweeper

Independent bounded review 2026-12-10T16:56Z (issue-review-sweeper), fifteenth review. Scope: issue brief/readiness, proof status, linked artifacts, latest journals, current source/build identity. No source edits, build request, restart, close, or fix claimed.

OBSERVED FACTS
- Readiness: ready=true, score 10, state=in_review, missing=[]. One open task payload-cart-arcade-contact, owner="" (last_expired_owner payload-arcade-collision-fix, heartbeat_timeout ended 2026-12-08T10:09:03Z; owner_claimed_utc 2026-12-09T02:07:22Z by cart-collision-dec08 but no live claim in brief; task updated 2026-12-09T02:28:21Z, brief last_activity 2026-12-09T02:45:39Z, ~38h idle at review). related_build/related_run empty; only linked evidence row is evidence-ee2d799c863f.
- Prior-mention count: brief user_context_recurrence linked_user_message_count=3 (ctx-18a8d9075b25 and ctx-053ba3a053b9, both 2026-11-21, both carry the "cant collide with payload in the arcade collision mode" report; ctx-375bf6388325, 2026-12-09, is a meta quote about issue tracking additions, not a new collision report). Confirmed collision-requirement mentions = 2 distinct user messages; the third linked message is tracking-meta. Count scope is issue-wide per the brief.
- Proof status unchanged, now with an additional staleness: task-proof-7d953b610754 (id 40) result=unproven, status=runtime_proven (mismatch persists, fifteenth review), build_id='', run_id='', journal_path='', game_generation=0, verified_utc='', event=collision.arcade_entity.sweep, field_predicate=entity_id. Its paths are ONLY src/physics/movement/physics-collision-glb-sweep-slide.cpp and src/physics/physics-types.h - they do not include the current authoritative resolver files (see below). Pinned hashes: sweep-slide=6b5fd3cec1d3deab..., physics-types=f3f5ca679e7e59c3... Live hashes: sweep-slide=4195cb241d72be09dd50c98181b2908ac0f0a37cb9a2e1a61d984c85aaa6147b (pin stale), physics-types=f3f5ca679e7e59c3aa95c047dafd10bcbf4e7454b37136cfb78779026b50ec99 (matches).
- Current source (static inspection, new detail since review 14): payloadResolveActorAgainstCart at src/gamemode/payload-runtime.cpp:278 now takes previousActorPos. When endpoint overlap fails it slab-tests the full previous-to-current segment in cart-local space (lines ~361-434): start must be outside the expanded box (leaving is allowed), resolves to first contact + epsilon, sets penetration=0 for sweep. Endpoint overlap branch remains strict (lines ~437-458). Server caller for players at src/network/server-gamemode.cpp:4649 passes &player.actorCollisionPreviousPos when hasActorCollisionPreviousPos, else nullptr, and emits payload.cart.blocked (line 4679, 1 Hz global rate limit) with actor_id, entity_id, contact_kind=support|overlap|sweep, start_local_m, end_local_m, resolved_local_m, clearance_m, pose_source=authoritative, penetration_m. NPC caller (line 4711) passes &npc.previousPosition and emits no blocked event; only the aggregate entity.pose.contact (line 4743, pose_source=authoritative), whose max_separation_m field actually carries maxCartPenetrationM (naming caveat - not a separation measurement).
- Spec contract: docs/specs/networking/replicated-entity-pose.md R-ENTITY-POSE-04 (lines 250-272, table last reviewed 2026-12-09, Pending includes issue-87d8c9c7ffb1) requires exactly this segment test for Payload players, payload.cart.blocked as the good event with nonnegative clearance, and payload.cart.tunnel as a bad event. rg over src finds NO emission site for payload.cart.tunnel (spec only), so absence of tunnel in a journal proves nothing by itself.
- Previous-position provenance (partially verified): simulatePlayer sets actorCollisionPreviousPos=pos at entry (src/network/server-players.cpp:1234); spawn/respawn/beginAuthoritativeTransform also set previous=current/new (server-players.cpp:854,1398; server-packets.cpp:3327). I did NOT verify same-tick ordering of simulatePlayers vs the DUEL_PHASE_ACTIVE serverPayloadTick (server-gamemode.cpp:11553), nor whether an accepted-client-transform path overwrites previousPos with the new position before the payload tick. Whether the player sweep branch actually receives a nonzero segment is therefore inference, not observed.
- Build identity: build/game/current.json generation 1177, status ok, generated 2026-12-10T16:29:05Z, revision a145fd45fad633dfe116cb5fe316f411c66765cc6a38d57c11c5721b229a9e5c, source_root .dev/build-snapshots/game-dll-20261210T162237305856Z-a318c1/source, snapshot_lags_live_tree=true. Snapshot hashes match live for payload-runtime.cpp=53e6f6a87fad..., payload-runtime.h=4393b97c3004..., sweep-slide=4195cb241d72...; snapshot server-gamemode.cpp=9b3a61d2... differs from live a3292c78... only by an unrelated uncommitted 24-line R-REWARD-SHARE audit diff in serverGamemodeRecordKill (verified via git diff - not cart code). Gen1177 DLL exists on disk and contains the byte strings "payload.cart.blocked" and "collision.arcade_entity.sweep" (and not "payload.cart.tunnel"). Build evidence only. dev-loop --status at review: lifecycle=source_changed, build=published_stale, shared run 20261210_154414_01 RUNNING (rl_arena/vehicle_freeplay, server pid 19732, client pid 27020) - not a Payload scenario, left untouched. The same status output carried a contradictory "game-build status=failed generation=1177 codegen check failed" line vs current.json status ok; generation identity above rests on the snapshot/DLL files, not that line.
- Dec09 build strand (new since review 14): build-request-c20d74e6d4e1 (cart-collision-dec08, paths payload-runtime.cpp/.h, server-gamemode.cpp, replicated-entity-pose.md, why R-ENTITY-POSE-03/04 authoritative sweep) status=superseded 2026-12-09T02:45:39Z, wait_reason=stale_no_update, generation=0; attempt 517 result=blocked, next_step="read the build postmortem and fix the first cause", evidence_path="". No successor build row exists in the brief as of this review.
- Journals: rg --no-ignore -l "payload\.cart-spawned" logs => 0 files in all surviving logs; "payload\.cart\.blocked" => 0 files in all logs searched; "entity\.pose\.contact" => 0 files under logs/2026-12-08..10. Positive control: "collision\.arcade_entity\.sweep" is found in Dec09 runs (e.g. logs/2026-12-09/20261209_235702, whose run.json is vehicle-freeplay/rl_arena on gen1150 - non-Payload). logs/2026-12-05/20261205_235042 (newest cart run cited in reviews 13-14) no longer exists (Test-Path False) - rotated. No Dec09/Dec10 run.json mentions payload (rg -i payload --glob run.json: none). Brain_check build_resource_gaps at sync were three Dec10 build-attempt telemetry gaps (unrelated builds) - reviewed, not cart acceptance evidence; cart-relevant gap remains the missing pinned Payload run.
- evidence-ee2d799c863f unchanged: result=proven, gen843, run 20261128_225951, journals Test-Path False/empty, encodes no actor=human, entity=cart, penetration, sweep-kind, or static-world clause.

INFERENCE / UNCERTAINTY
- Static code now matches the R-ENTITY-POSE-04 segment contract on inspection and is compiled into gen1177 (snapshot + DLL strings). The remaining gap is purely runtime activation: no journal shows payload.cart.blocked of any kind, no cross-through falsifier attempt is recorded, no static-world control exists. Code/DLL presence must not be upgraded to proof.
- The discriminating question has narrowed: does contact_kind=sweep ever fire for a player, i.e. does previousActorPos hold the pre-move position when serverPayloadTick runs? Overlap/support events alone would not answer it.
- Whether the earlier sub-radius client sample (review 13, 0.619 m) is fixed by the authoritative resolver is unknown; no server-side sample exists to compare.

CONTRARY EVIDENCE
- Zero payload.cart.blocked and zero payload.cart-spawned survivors in all logs (positive-control search works).
- Proof task paths exclude payload-runtime/server-gamemode entirely; status/result mismatch persists for a fifteenth review.
- Dec09 owner investigation produced a build request that superseded with no successor, no live owner, and no pinned run (see PROCESS REVIEW).

NEXT DISCRIMINATING CHECK
- Through the root dev-loop only, start ONE isolated Payload run pinned to gen1177 (snapshot payload-runtime.cpp=53e6f6a8..., .h=4393b97c..., sweep-slide=4195cb24...; ignore the unrelated live reward-audit edit - do not build solely for it), leaving shared run 20261210_154414_01 and any human-owned process untouched. Identify the human actor from match.actor.identity-assigned (do not assume id 1) after payload.cart-spawned entity=<cart>.
- (a) Slow walk into the cart side: require >=1 payload.cart.blocked with actor_id=<human>, entity_id=<cart>, clearance_m>=0, resolved_local_m outside the expanded box. Record contact_kind.
- (b) Falsifier segment (the discriminating part): drive the human across the cart's thin dimension fast enough in one tick that endpoint-only overlap would cross through (run-up/dash per existing agent surface). Require contact_kind=sweep, start_local_m outside the expanded box, resolved_local_m at the entry face, clearance_m>=0, penetration_m=0, and server-observed position on following ticks NOT beyond the far face. If start/end locals show a crossing segment but only overlap/support (or no event) appears, the previous-position ordering/sweep branch is broken - report that as the first divergence.
- (c) One static-world Arcade contact control (acceptance clause).
- Immediately preserve client+server events*.jsonl, run.json, DLL sha256/generation, and the snapshot source files to .dev/proof-artifacts/<run_id>/ with sha256 recorded (retention has now zeroed every cart journal). Re-pin the proof task to the actual resolver paths/hashes (payload-runtime.cpp/.h, server-gamemode snapshot, sweep-slide) before verification, derive status from result, and reconcile/retire evidence-ee2d799c863f. Report run_id, generation, DLL sha/path, protected paths, journal line refs.

PROCESS REVIEW
- New instance since review 14: the Dec09 superseded build request (above) stranded with an unactionable "read the postmortem" next step (request never built, generation 0, no postmortem path), no successor request, and no live owner >38h later. One specific proposal with measurable target and smallest experiment was appended to issue-91e3384b219b (superseded-request wake + disposition within 2 sweeps; audit next 10 superseded requests first, target stranded rate <10% over 20). Journal-rotation and contradictory-proof-row proposals from earlier sweeps were not re-appended (already recorded; see reviews 13-14 process notes).

VERDICT: unproven. The authoritative segment resolver now exists in source and in gen1177, but there is still no pinned runtime journal showing a human player blocked by the cart (sweep kind unobserved, previous-position ordering unverified), no penetration/clearance measurement on the server, no static-world control, the proof task still points at the wrong/stale paths with a status/result mismatch, the Dec09 build superseded without successor, and every prior cart journal has rotated away.
