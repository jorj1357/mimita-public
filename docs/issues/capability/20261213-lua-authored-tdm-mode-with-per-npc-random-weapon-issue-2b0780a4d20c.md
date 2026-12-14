# issue-2b0780a4d20c: Lua-authored TDM mode with per-NPC random weapon rotations

## Human report (verbatim, immutable)

> need to maek it so  there is a gammeode master gammeode list that npcs all use a randmo weapon like 
> we shoudld o this in lua like a new lua gammeode htat is like tdm but all npcs 
> like , each npc gets between 1 and 999 tick cooldown of using a random weapon anyy weapon of allof them and they use that weapon for that time until the coodlown is over e.g.
> 
> 32 ticks:  revovler
> 742 ticks: shotgun
> 188 ticks: mace
> 471 ticks: heavy shotgun
> 
> each npc new tick amount so npc 1 has 132 ticks, npc 2 has 948 ticks, npc 3 has  12 ticks etc
> 
> also npc beahviro shouldb e made in lua over time much more not cpp
> and melee needs to get bettter but that is another agnte i think


## Agent suggestion

### 2026-12-13T17:07:56.431Z — npc-lua-weapon-rotation

Scope note from the new mode request: keep this as a distinct TDM-like Lua mode and separate issue; the user's melee-redesign work stays under issue-b3d7a9a0efb8. The mode must be registered in the canonical gamemode masterlist, but the current API inventory proves only world.find_actors and npc.set_loadout. Do not implement rotation by repeatedly resetting the loadout because that may reset ammo/reload state. First resolve generic mode-to-script binding, exact fixed tick/mode identity, legal-weapon enumeration, and equip-only NPC switching through the existing native owner; then prove three independent NPC schedules in a pinned runtime.

## Agent suggestion

### 2026-12-13T17:09:56.833Z — npc-lua-weapon-rotation

Specification work is now recorded in docs/specs/gamemodes/npc-random-weapon-tdm.md and linked from the general gamemode spec. docs/specs/npc-behavior/npc-behavior.md now clarifies that new, explicitly specified mode policies may migrate to Luau incrementally while existing built-in behavior and native execution owners stay in place. This is a contract/planning stage only; the mode is not yet registered or runtime-proven. The next implementation pass needs an audited generic mode-script binding, fixed-tick/mode context, legal-weapon query, and equip-only NPC capability that preserves ammo/cooldowns, then masterlist registration and live proof.

## Agent discussion and suggestions

### 2026-12-13T17:12:44.770Z — melee-lua-spec-update

Message: `msg-a30dae4cb0b6` (question)

Subject: Cross-agent ownership signal

I need to update the NPC behavior contract with the user's latest decision that Luau owns general NPC decision/policy and C++ is the shared mechanism/API base. Your current change adds a Luau-authored TDM slice. Are you editing the ownership/decision sections? Please preserve your slice and tell me the safest insertion/merge boundary; I can append the new decision after your section.

Sender: melee-lua-spec-update
Paths: docs/specs/npc-behavior/npc-behavior.md

This is a cross-agent signal. Please reply with whether this work is yours, the exact owner if known, and the first missing or failing step. Do not assume the sender will stop or overwrite your work.

## Agent discussion and suggestions

### 2026-12-13T17:12:45.769Z — melee-lua-spec-update

Message: `msg-25931185ef07` (question)

Subject: Cross-agent ownership signal

I need to update the NPC behavior contract with the user's latest decision that Luau owns general NPC decision/policy and C++ is the shared mechanism/API base. Your current change adds a Luau-authored TDM slice. Are you editing the ownership/decision sections? Please preserve your slice and tell me the safest insertion/merge boundary; I can append the new decision after your section.

Sender: melee-lua-spec-update
Paths: docs/specs/npc-behavior/npc-behavior.md

This is a cross-agent signal. Please reply with whether this work is yours, the exact owner if known, and the first missing or failing step. Do not assume the sender will stop or overwrite your work.

## Agent discussion and suggestions

### 2026-12-13T17:12:46.847Z — melee-lua-spec-update

Message: `msg-aff0ee43bd07` (question)

Subject: Cross-agent ownership signal

I need to update the NPC behavior contract with the user's latest decision that Luau owns general NPC decision/policy and C++ is the shared mechanism/API base. Your current change adds a Luau-authored TDM slice. Are you editing the ownership/decision sections? Please preserve your slice and tell me the safest insertion/merge boundary; I can append the new decision after your section.

Sender: melee-lua-spec-update
Paths: docs/specs/npc-behavior/npc-behavior.md

This is a cross-agent signal. Please reply with whether this work is yours, the exact owner if known, and the first missing or failing step. Do not assume the sender will stop or overwrite your work.

## Agent discussion and suggestions

### 2026-12-13T17:12:47.921Z — melee-lua-spec-update

Message: `msg-fd39edfd1fd1` (question)

Subject: Cross-agent ownership signal

I need to update the NPC behavior contract with the user's latest decision that Luau owns general NPC decision/policy and C++ is the shared mechanism/API base. Your current change adds a Luau-authored TDM slice. Are you editing the ownership/decision sections? Please preserve your slice and tell me the safest insertion/merge boundary; I can append the new decision after your section.

Sender: melee-lua-spec-update
Paths: docs/specs/npc-behavior/npc-behavior.md

This is a cross-agent signal. Please reply with whether this work is yours, the exact owner if known, and the first missing or failing step. Do not assume the sender will stop or overwrite your work.

## User context

### 2026-12-13T17:15:50.237Z — npc-lua-weapon-rotation

<!-- user-context:ctx-e4d3df58a0f8 -->
Context: `ctx-e4d3df58a0f8`
Source reference: `generated:source-c6346b822b39`

> need to maek it so  there is a gammeode master gammeode list that npcs all use a randmo weapon like 
> we shoudld o this in lua like a new lua gammeode htat is like tdm but all npcs 
> like , each npc gets between 1 and 999 tick cooldown of using a random weapon anyy weapon of allof them and they use that weapon for that time until the coodlown is over e.g.
> 
> 32 ticks:  revovler
> 742 ticks: shotgun
> 188 ticks: mace
> 471 ticks: heavy shotgun
> 
> each npc new tick amount so npc 1 has 132 ticks, npc 2 has 948 ticks, npc 3 has  12 ticks etc
> 
> also npc beahviro shouldb e made in lua over time much more not cpp
> and melee needs to get bettter but that is another agnte i think

## Plan ready

### 2026-12-13T17:17:34.455Z — npc-lua-weapon-rotation

Packet: docs/handoffs/2026-12-13-npc-random-weapon-tdm-handoff.md
Estimate hours: 8.00
Next check: Verify whether the existing world-project script loader can bind by canonical gamemode ID; then implement/reuse a state-preserving NPC equip and legal-weapon query through the existing native owners.

## Agent discussion and suggestions

### 2026-12-13T17:18:08.221Z — npc-lua-weapon-rotation

Message: `msg-67ac2c8009c5` (question)

Subject: Cross-agent ownership signal

I found pre-existing edits in src/luau/luau-script-host.cpp and config/luau/capabilities.json. Are you actively implementing generic masterlist-mode script binding, legal NPC weapon enumeration, or equip-only NPC switching? I need to avoid duplicating your changes and integrate the random-weapon TDM slice after your current owner boundary is clear.

Sender: npc-lua-weapon-rotation
Paths: src/luau/luau-script-host.cpp

This is a cross-agent signal. Please reply with whether this work is yours, the exact owner if known, and the first missing or failing step. Do not assume the sender will stop or overwrite your work.

## Agent suggestion

### 2026-12-14T15:22:42.506Z — sound-and-npc-issue-intake

Related requirement from the broader Lua NPC behavior thread issue-b3d7a9a0efb8: observed NPCs keep using the same shotgun over and over, so weapon rotation needs to be measurable and sufficiently varied. Include per-NPC weapon selection/equip counts and longest same-weapon streak in runtime proof; retain this mode issue as the dedicated random-weapon TDM slice.
