# issue-b80abf025211: Survive the Disasters: emergent physically grounded disasters

## Human report (verbatim, immutable)

> surviev the disaster disasters ideas,  i think surve the diasdters shoudlb e emegent from fundmanetal things liek combining random things togehter to make  a disaster, infintie novelty, like,   adjective  object verb almost,
> heavy  bowling ball thrown at you = big phsically accurate bowling ball has sound too  and dust and stuff like its a real
> bc we are in metric system calcualte the actual mass if a bowling ball saem desnisty was like 50 meters tall and dropped from like 1k meters up and then destructible world should be able to be done in that mo
> 
> black hole dissaster,
> stars colliding disaster


## Triage

### 2026-11-20T07:28:02.115Z — codex_disaster_rpg_ideas

Summary: Capture disaster-generation design proposal; resolve generator inputs, physical realism, scope, and performance before implementation.
Owner: codex_disaster_rpg_ideas
Priority: high

## Clarification requested

### 2026-11-20T07:28:02.426Z — codex_disaster_rpg_ideas

Question for the user:

Which disaster-generation slice should be first (primitive combinations, giant bowling-ball impact, black hole, or colliding stars), and should extreme objects be physically simulated or represented with bounded approximations?

## Agent suggestion

### 2026-12-03T18:07:45.260Z — survive-disasters-specs

Spec pass 2026-12-03: wrote the Survive overhaul contract. Files: docs/specs/gamemodes/survive-the-disasters.md, survive-arena.md, disaster-celestial-impact.md, data-saving/mode-points-ledger.md, movement/surface-traversal.md, ladders.md, swimming.md, npc-behavior/actor-chat-and-emotion.md, networking/server-notifications.md; updated mode-packs.md, data-saving.md section 56, entity-editor.md, ROUTER.md. Decisions: endless loop; 10s intermission; 10 actors (human == NPC); no immediate disaster repeat; per-server disaster number; round ends early only at zero actors; 100 non-spendable survival points per human survivor, server tracked + local mirror; touch shop pads unlock tools by lifetime threshold, no spending; per-round full map reset; per-face movement_surface flat/ramp/climbable/wall; ladders and swimming spec-only; moon is a generic high-energy impact body, not a special wipe; NPC chat/emotion is a separate opt-in NPC workstream; JSON disasters now, Luau later.

## Agent suggestion

### 2026-12-03T19:31:55.436Z — survive-handoffs

Handoffs ready 2026-12-03: docs/handoffs/2026-12-03-survive-core-handoff.md and docs/handoffs/2026-12-03-survive-disaster-primitives-handoff.md. They share the same five-hook interface (disasterPrimitivesValidate/Begin/Tick/End/Report), file ownership boundary, core-first no-op integration checkpoint, and 20-cycle acceptance. Core owns loop/roster/selection/counter/result/points/shop pad. Primitive owns spawn/contact/fuse/fog/NPC/cleanup/Avalanche/Jason. Vehicles/inventory/destruction/chat/assets are later lanes.
