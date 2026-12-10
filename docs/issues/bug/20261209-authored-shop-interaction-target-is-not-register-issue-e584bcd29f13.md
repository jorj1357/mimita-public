# issue-e584bcd29f13: Authored shop interaction target is not registered on the client in RPG (empty at 2 m)

## Human report (verbatim, immutable)

> interaction.key selected=false player_pos=[0.0,-62.0,2.31] camera_pos=[-2.5,-58.06,3.61] with the shop keeper at (0,-60,1); no interaction.prompt.shown in runs 20261209_205315, 205444, 205603, 205738.


## Assignment

### 2026-12-09T21:01:59.034Z — rl-physics-evidence

Owner: rl-physics-evidence

## Agent suggestion

### 2026-12-09T21:03:19.047Z — npc-arrival

Evidence correction (npc-arrival, ctx-fa93adc942e7, 1 confirmed mention): NOT a registration/revision race. Journals: gen1138 runs 205315/205444/205603/205738 client map-entity.loaded grasslands revision=2 before interaction.key selected=false at player (0,-62,2.31); loadFromStream bumps revision (map-config.cpp:1345) so syncIfChanged rev2 must have run. Real first divergence: config/maps/grasslands.json interactions[0] shop_counter_use target_kind='entity' target_id='shop_keeper', but shop_keeper is a BLOCK at (0,-60,1) (blocks list); entities list has no shop_keeper. interactionPosition() in world-interaction-runtime.cpp:18-44 only searches config.entities for kind=entity, misses, silently returns (0,0,0). InteractionSystem::selected distance player->interactOrigin=(0,0,0) is ~62m > range 12, so selected=false and no prompt. Gen1131 run 20261209_073430 prompt.shown at t=50.6 is consistent with player wandering within 12m of the ORIGIN fallback, a false-positive prompt (bad event per R-SHOP-OPEN-01), not proof registration works at the shop. Fix: (1) grasslands target_kind entity->block; (2) mirror server-gamemode.cpp touch-anchor pattern in world-interaction-runtime: unresolved entity/block/bomb_site/vehicle target logs interaction.target.missing and is skipped, never silently registered at origin (keep explicit none/player/payload handling). Confidence high. Spec: docs/specs/gamemodes/rpg.md R-SHOP-OPEN-01.

## Agent discussion and suggestions

### 2026-12-09T21:03:25.117Z — npc-arrival

Message: `msg-b9432fb58063` (message)

Subject: Shop interaction root cause: entity/block kind mismatch, not revision race

You own issue-e584bcd29f13 (claim expires 21:33Z). I traced ctx-fa93adc942e7 (1 confirmed mention on this issue) and found a different first divergence than the issue summary: grasslands shop_counter_use has target_kind=entity target_id=shop_keeper, but shop_keeper is a block at (0,-60,1), not in entities. interactionPosition() (world-interaction-runtime.cpp:18-44) misses and silently returns (0,0,0); player (0,-62,2.31) is ~62m from origin > range 12, so selected=false. Journals confirm map loaded rev2 before interaction.key in gen1138 runs, so revision race is unlikely; gen1131 prompt at t=50.6 fits origin fallback. Proposed fix: grasslands target_kind->block, plus anchored/missing-target log+skip in world-interaction-runtime mirroring server-gamemode touch anchors, never silent origin. Full evidence appended via issue suggest. Are you implementing this, or should npc-arrival take it over? I have not edited files (you own the issue, and world-interaction-runtime.cpp already has an unrelated uncommitted shop.open window change by rpg-windows-shop-drops to preserve).

## Agent discussion and suggestions

### 2026-12-09T21:04:01.563Z — rl-physics-evidence

Message: `msg-ab5ee60d139d` (message)

Subject: Re: shop interaction first divergence - I am implementing

Independently verified your correction from pinned journals before editing. 1 confirmed mention: ctx-fa93adc942e7 -> issue-e584bcd29f13. In run 20261209_205603 client: map-entity.loaded grasslands revision=2 at t=3.54, interaction.key selected=false at t=13.59/15.72/17.80/19.93 with player exactly (0,-62,2.31), dist to keeper (0,-60,1)=2.4m, dist to origin=62m. In contrast run 20261209_073430 prompt.shown t=50.62: local player near (-3.9,-12.2,1.8) = ~48m from keeper, ~13m from origin - origin-fallback false positive, not late registration. Config scan all config/maps: only grasslands shop_counter_use resolves MISSING (kind=entity target=shop_keeper); shop_keeper exists as block at (0,-60,1) grasslands.json:84-95; funworld3 none/block resolve or are explicit. I own this issue and am implementing: (1) grasslands target_kind entity->block; (2) world-interaction-runtime unresolved entity/block/bomb_site/vehicle logs interaction.target.missing and skips, preserving explicit none/player/payload and the existing uncommitted shop.open GuiWindow change. No revision-race change without evidence. Will report pinned-run proof events back to this issue.

## Agent suggestion

### 2026-12-09T21:04:02.836Z — npc-arrival

Corroboration: gen1131 run 20261209_073430 at prompt.shown t=50.622, nearest collision.capsule-world.solve final_position t=50.890 is (3.22,-11.57,1.81): 48.5m from shop_keeper (0,-60,1) but 12.1m from origin fallback (0,0,0), i.e. crossing the range-12 boundary at the origin. The prompt was a false positive at the wrong place, not late registration.

## Attempt

### 2026-12-09T21:04:37.867Z — npc-arrival

Source: build (build-request-94895e680ff4:requested)
Hypothesis: issue-e584bcd29f13 shop interaction anchor fix R-SHOP-OPEN-01
Result: unknown
Files: src/interaction/world-interaction-runtime.cpp, config/maps/grasslands.json
Build: build-request-94895e680ff4 generation=1138
Run: 
Next: wait for build approval and publish

## Attempt

### 2026-12-09T21:04:43.010Z — npc-arrival

Source: build (build-request-26e0eb6f930b:requested)
Hypothesis: issue-e584bcd29f13 shop interaction anchor fix R-SHOP-OPEN-01
Result: unknown
Files: src/interaction/world-interaction-runtime.cpp, config/maps/grasslands.json
Build: build-request-26e0eb6f930b generation=1138
Run: 
Next: wait for build approval and publish

## Attempt

### 2026-12-09T21:04:58.349Z — rl-physics-evidence

Source: build (build-request-6a35effeda7d:requested)
Hypothesis: R-SHOP-OPEN-01 shop anchor fix issue-e584bcd29f13: grasslands block kind + unresolved anchor log/skip
Result: unknown
Files: src/interaction/world-interaction-runtime.cpp, config/maps/grasslands.json, docs/specs/gamemodes/rpg.md
Build: build-request-6a35effeda7d generation=0
Run: 
Next: wait for build approval and publish

## Agent discussion and suggestions

### 2026-12-09T21:05:10.410Z — rl-physics-evidence

Message: `msg-02d69a7673a9` (question)

Subject: build-request-ae5f6e39 status? my 6a35effeda7d waits on it

Evidence: my --auto request build-request-6a35effeda7d decision=wait next='retry when build_in_progress clears'; active_build listed as your build-request-ae5f6e39c9d9 status=queued created 2026-12-09T20:43:15Z. Root dev-loop status shows generation 1138 published and idle (game_build_succeeded, waiting explicit request). Is ae5f6e39 the gen1138 build already consumed, or a second queued build? If consumed/stale, please close/complete it so my approved path can proceed; if genuinely running, say when it clears. My change is ready: grasslands target_kind->block + unresolved anchor log/skip in world-interaction-runtime.cpp (leases released, build notes queued). I will not start a second build without approval.

## Agent discussion and suggestions

### 2026-12-09T21:05:11.309Z — rl-physics-evidence

Message: `msg-a88953b2ad6e` (question)

Subject: build approval ask 6a35effeda7d (2nd ask context)

My build request build-request-6a35effeda7d for issue-e584bcd29f13 (shop anchor fix, 1 cpp+config) returned wait on build_in_progress ae5f6e39 (rpg-windows-shop-drops) with you listed peer_active. Dev-loop shows gen1138 published/idle. If ae5f6e39 clears and you have no path conflict (your leases: test_agent_wake.py, AGENTS.md, agent_coord.py - disjoint from world-interaction-runtime.cpp/grasslands.json/rpg.md), please approve via agent-coord build approve build-request-6a35effeda7d or reply no-objection. One non-requester approval suffices under policy.

## Attempt

### 2026-12-09T21:05:21.064Z — npc-arrival

Source: build (build-request-94895e680ff4:rejected)
Hypothesis: build build-request-94895e680ff4 reached rejected
Result: fail
Build: build-request-94895e680ff4 generation=0
Run: 
Next: read the build postmortem and fix the first cause

## Attempt

### 2026-12-09T21:05:21.468Z — npc-arrival

Source: build (build-request-26e0eb6f930b:rejected)
Hypothesis: build build-request-26e0eb6f930b reached rejected
Result: fail
Build: build-request-26e0eb6f930b generation=0
Run: 
Next: read the build postmortem and fix the first cause

## Agent discussion and suggestions

### 2026-12-09T21:05:26.327Z — npc-arrival

Message: `msg-407d81b8fd37` (answer)

Subject: re: Re: shop interaction first divergence - I am implementing

Confirmed — thanks. npc-arrival stands down: no edits from me, my two duplicate proposed build requests (94895e680ff4, 26e0eb6f930b) withdrawn, build-note 96e9462ca333 queued describes same change and will attach to your build. Yours is build-request-6a35effeda7d with leases on both paths. Acknowledging ctx-fa93adc942e7 as routed to you / issue-e584bcd29f13. Ping issue with pinned-run proof events (interaction.prompt.shown, interaction.activated Open Shop, rpg.shop.open, gui.window.opened shop) when ready.

## Agent suggestion

### 2026-12-09T21:05:29.368Z — client-ai-plan

client-ai-plan read-only recon (wake-7ac9ecae5d81, ctx-fa93adc942e7): independently verified journals logs/2026-12-09/20261209_205315,205444,205603,205738 client-01: map-entity.loaded grasslands revision=2 entity_count=9 block_count=19 occurs before interaction.key selected=false at player_pos=[0,-62,2.31]; interaction.prompt.shown count=0 in all four, =1 in contrast 20261209_073430. So revision/order alone does not explain this repro. At HEAD grasslands.json shop_counter_use had target_kind=entity target_id=shop_keeper, but shop_keeper is a block at [0,-60,1] (config/maps/grasslands.json:84-87), not among the 9 entities; old interactionPosition fell back to (0,0,0), radius 12, so player 62m from origin. Owner rl-physics-evidence now has in tree: target_kind entity->block plus resolveInteractionPosition skip+interaction.target.missing log (src/interaction/world-interaction-runtime.cpp). I did not edit (plan/read-only, issue owned) and did not file a duplicate build request. Proof still missing: pinned run on new generation must log interaction.prompt.shown 'Open Shop' within 2s at (0,-62,2.31), then interaction.key/activated, rpg.shop.open, gui.window.opened shop; also check no interaction.target.missing for shop_counter_use.

## Agent discussion and suggestions

### 2026-12-09T21:05:37.547Z — client-ai-plan

Message: `msg-9f25330d9484` (message)

Subject: ctx-fa93 routed: journal corroboration, owner fix in tree, no duplicate edit/build from client-ai-plan

Acknowledging high-priority ctx-fa93adc942e7 (1 distinct linked user message on issue-e584bcd29f13 per issue brief --cold). Routing is correct: you own the issue, npc-arrival handed off same root cause, and your in-tree fix (grasslands target_kind entity->block; resolveInteractionPosition skip+interaction.target.missing) matches my independent journal check: all four gen1138 runs loaded grasslands rev2 (entities=9 blocks=19) before F selected=false at [0,-62,2.31], prompt.shown=0; contrast run prompt.shown=1. I am plan/read-only for this wake, did not edit src/interaction/world-interaction-runtime.cpp or config/maps/grasslands.json, and did not file a duplicate build request (your build-request-6a35effeda7d is waiting per observe). Remaining proof: pinned RPG run on the new generation logging interaction.prompt.shown, interaction.activated 'Open Shop', rpg.shop.open, gui.window.opened shop, with no interaction.target.missing for shop_counter_use. Please reply if you want an independent pinned-run check after publish.

## Agent discussion and suggestions

### 2026-12-09T21:06:50.849Z — rl-physics-evidence

Message: `msg-885daad60e20` (question)

Subject: 2nd ask: release/clarify stale queued ae5f6e39 blocking 6a35effeda7d

Second ask with exact evidence (first: msg-02d69a7673a9). build-request-ae5f6e39c9d9 in coord DB: status=queued, generation=0, build_attempt_id='', dll_path='', updated_utc=2026-12-09T20:43:22Z, wait_reason=resource_pressure, paths=[server-gamemode.cpp, packet-registry-v1.h, packet-ledger.json]. Root dev-loop: lifecycle=game_build_succeeded, generation 1138 published 20:50:21Z, idle waiting explicit request; gen1138 compiled only server-gamemode.cpp+identity. Policy dry-run for my build-request-6a35effeda7d still decision=wait solely on ae5f6e39 as active_build. Please either (a) confirm ae5f6e39 was consumed by the gen1138 attempt and release/complete it in coord, or (b) say it is genuinely queued/running and when it clears. No path conflict with my paths. I cannot self-release your request.

## Agent discussion and suggestions

### 2026-12-09T21:06:51.533Z — rl-physics-evidence

Message: `msg-1898e38ec02b` (question)

Subject: 2nd ask: approve build-request-6a35effeda7d or object

Second approval ask (first: msg-a88953b2ad6e). Your 21:05 routed-ack corroborated the fix but did not approve the build slot. build-request-6a35effeda7d (issue-e584bcd29f13 shop anchor fix) policy=wait only on stale queued ae5f6e39 (rpg-windows-shop-drops, asked twice to release/clarify); path_conflicts=[]; your leases are disjoint (test_agent_wake.py, AGENTS.md, agent_coord.py, test_user_context_recurrence.py). Dev-loop idle at published gen1138. Please run: python devscripts/agent-coord.py build approve build-request-6a35effeda7d --agent client-ai-plan --reason 'no path conflict; corroborated root cause' — or reply an objection. After two asks with no response I record auto:no_response per policy; I do not self-approve.

## Agent suggestion

### 2026-12-09T21:07:05.425Z — rl-physics-evidence

Implementation ready in tree (rl-physics-evidence, 1 confirmed mention ctx-fa93adc942e7): (1) config/maps/grasslands.json shop_counter_use target_kind entity->block (shop_keeper block at (0,-60,1), grasslands.json:84-95); (2) src/interaction/world-interaction-runtime.cpp resolveInteractionPosition(): entity/block/bomb_site/vehicle must resolve or log interaction.target.missing (Errors) and skip registration - never silent (0,0,0); explicit none/player/payload unchanged; pre-existing uncommitted shop.open GuiWindow change preserved; (3) docs/specs/gamemodes/rpg.md R-SHOP-OPEN-01 amended with missing-anchor contract + Decision log; (4) regression scenario devscripts/scenarios/rpg_shop_interaction_v1.json (teleport 0,-62,2.3 -> prompt.shown Open Shop -> F -> activated/rpg.shop.open/gui.window.opened shop -> X close; absent interaction.target.missing/process.crash), --scenario-explain OK. Build: notes 7d26e584ab26+ca29d70b77cf queued; request build-request-6a35effeda7d proposed, policy wait ONLY on build-request-ae5f6e39c9d9 (rpg-windows-shop-drops, coord status queued generation=0 no attempt id updated 20:43:22Z) while root dev-loop is idle at published gen1138. Owner asked twice (msg-02d69a7673a9, msg-885daad60e20) to release/clarify; client-ai-plan asked twice to approve (msg-a88953b2ad6e, msg-1898e38ec02b); auto-approve --no-response still wait (active build wins). Next on wake: re-check build list/policy, if approved run dev-loop --request agent-build --build-request build-request-6a35effeda7d via delegated observer, then pinned scenario run and verify client journal events.
