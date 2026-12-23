# issue-201c8e510864: Luau GUI authoring with inspectable objects and proven interaction-to-shop flow

## Human report (verbatim, immutable)

> can u make a  issue and then a handoff promtp for antoher agent to expand the issue about being able to make gui totally thru lua like 
> 
> like u can make shop gui and stuff and u can go into gui things  etc 
> all thru lua
> 
> and the end goal is like
> for exmaple rpg mode
> 
> i want to be able to walk up to a shop keeper, interact button doenst have to be F 
> need to expand or make a separate issue about the interact function like makign sure it 1000% works and proving it works with events and stuff bc in aimtrainer it suposed to have prompts for me to interact with to switch scnearios but the dont pop up
> 
> so need to total prove the interact function works adn it doenst hardcode pressing F 
> 
> adn then use that  with this 
> 
> so i go up to a shop keeper and a gui opens
> if i walk awa from the shop keeper like more than 5 meters or 10 meters then it auto clsoes and puts a temproar gui messge like "(gui name) closed bc u went more than N meters away"
> 
> if i click buttons in it then those clicks are bound to things in lua and can do things 
> liek click buy on a speicfic item 
> it asks server if i ahve enouhg gold to get that item, if i do, subtract the price of it  from the gold i ahve and clone it into my inventory
> need matbe a seaprate issue about inventory? tracking data in the inventor so that regardelss of w
> log in 2026 and get 1mil gold , log out , dont log back in  until uear 3026, log back in and i still have 1mil gold 
> and all other items i have 
> that is the goal  dependable understadnable storage like taht 
> 
> but here just need like 
> 
> make a frame => can have things iniside it, 
> each gui object is an object and can be viewed in object explorere in the map editor in the game


## User context

### 2026-12-22T19:27:20.949Z — opencode

<!-- user-context:ctx-02c82d7de407 -->
Context: `ctx-02c82d7de407`
Source reference: `ses_d60c70b20ffeny0FxbLEu595Kr:msg_29f38f5ff001qK4iXKUM37tgbz`

```text
You are a subagent spawned by another session.
Read-only investigation in C:\mimita-v9. Do not edit or start processes. Task: Slice 13 RPG milestone (persistent inspectable GUI objects, creator HUD level/gold/health/round time, validated client-button->server request, project-scoped shop/items, encounter->reward->shop->purchase->inventory->HUD persistence/isolation). Read issues issue-201c8e510864, issue-f671d8d149fd, specs docs/specs/gamemodes/rpg.md, docs/specs/gui/guiv2.md, docs/specs/creators/npc-dialogue-and-shop.md, docs/specs/modding/luau-scripting.md, docs/handoffs/2026-12-22-luau-gui-authoring-handoff.md if exists. Inspect existing code in src/rpg/*, src/luau/luau-app-ui.cpp, src/network/server-gamemode.cpp, server-players.cpp, src/gui/*, config/rpg* etc. Identify existing working pieces and minimal concrete implementation path/proof for Slice 13. Return concise report with exact file paths/functions/lines. No edits.
```
