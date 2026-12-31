# issue-61d8a9f0c427: Specify and research multiplayer Luau Aim Trainer and reusable tools

- State: `new`
- Workflow stage: `research`
- Owner: (unowned)
- Priority / severity: normal / medium
- Readiness: NOT READY
- Created: 2026-12-28T18:36:20.200Z

## Original user reports

### 1. initial human report (initial) — 2026-12-28T18:36:20.200Z

```text
can u mirror back to me this and make a spec/plan about this or update existing
```

### 2. ctx-672df5ed7eaf (primary) — 2026-12-28T18:34:58.910Z
Source reference: `aimtrainer-duel-spec-user-2`

```text
can you maek it so its like a gui controller liek a button on the screen u click from lua and its like a menu like 

aim trainer menu 

and this is all client/server replicated so 
like 100 ppl can be in 1server doing aim trainer like 
but if ur the host then with that power u can enable/disable freindly fire and idk
just make ti so like u need a pw to join so that others dont mess up the trainer thing , even if u want to 

mode 1 = strafe practice
u have a hitscan weapon beam taht origin point is from ur camera pos oriign and aim direction is cam.forward 
so just infinitely thin beam 
i want to bea ble to see it like light blue beam
every tick its intersecting the npc = does 1 dmg
and it consumes like 1 ammo per tick but it has like 999999 ammo in clip adn lik e999999 in reserve

also in the menu like 
npcs attack: true false
npc difficult: sliders
like
aim error
how much they attack
what wepaon set they have or waht weapons theyre allowed to use 
their moevment profile
hwo much ehalth they haev how much npcs there even are etc 

mode 2 = small target practice
juts liek a big wall liek 50 meters away with randoml placed spheres and if u click them /hit them with ur beam weapon

weapon 1 = made in lua its a hitscna beam constant on like railgun from quakke or doom 
weapon 2 = ffa rifle which we ahve right now and u would use it for this mode 
mode 2 u can change the sizes , u can make them move random
they wont go outside of the wall like their origin poitn wont go outside a certain bounds and they are only able to move on specific axes u allow like x/y/z 

mode 3 = widowmaker 
so the ffa sniper is weapon 3 and i want to do it like widowmaker overwatch
so 
right mouse button = aim in 
but input noramlized so not jsut rmb its scope enable action
scope enable = sens is 0.5x'd 
u instantly scope in, but it takes 60 client/server ticks to cahrge to doing full damage

full cahrge = 60 ticks later
the tick that u shoot, it goes back to 0 ticks of charge then charges again automaticallt
and liek camera punch recoil wehn u shoot 

minmum charge = like 15 dmg bod shot and like 45 dmg headshot
full charge = like 5x the min and max for bod and headshot 

and ur fov is 0.5x'd too 
and ur movement speed is 0.5x'd as well like max speed , the tick u are zoomed in = 0.5x'd sens and movement speed 

mode 3 = widowmakeer and the npc enemy is also doing it 
when u take damage u have view punch like already
to practice pressur eand distractions 

also should maek it so we ahve liek a grappling hook weapon too bc in overwatch u can do like left shift adn u haev a grapple hoko

so we should do that but its just a separate weapon like acn actual tool and can be reused elsewhere

so its just like 
a phsical wepaon model in the game
shoot it = shoots a phsical object projectiel with gravity and bouncing 
the first thing that it hits , an actor or the world etc = stuck to that thing 
and then pull u toward that pos with like max speed 50 i think configurable in the wepaon script 

and the rod/beam that pulls u toward the grapple hook is visible and is so is the hook but we can jsut do liek sphere as placeholder visual for now 

mode 4 = hanzo
need new weapon done thru lua , the bow and arrow
where its lik e

no aiming in 
but 

hold the fire button, not just LMB so we input noramlize = 
takes configurabel ticks amount like 60 to start to get to full charge

firing with 1 tick of hcarge = minimum power, like, minium arrow speed
the arrow is an actual projectile like do a sphere for now 
adn the spehre size = what actual hits 
if u see sphere hit them = it hits them
not liek fake visual size
what u shoot = what is hitting them = what does damage

1 tick charge = like idk, 10 m/s speed to start, and gravity it has gravity, first thing it touches it sticks to and does damage just 1 time then it disappears over like 60 client ticks or idk 
idk server/client split here for bow and arrow

when holding fire button = ur charging like how sniper charges when u hold it
ur fov is 1x not changed
move speed is also 0.5x'd

60 ticks for full charge = like 50 m/s , cofnfigurable
1 tick charge bod shot dmg = like 20, headshot like 50
60 tick full charge bod shot dmg = like 80 , headshot like 200 , so a 4x mult 

999 in clip adn 9999 in reserve for the bow and arrow so funcitonal infinite ammo 

so we ahve the hitscan beam, ffa rifle alread exist, sniper need upgrade/remaking in lua to be like widowmaker sniper, and hanzo bow and arrow need to be done in lua too 

and npcs shouldb e able to use all the thitngs htat humans can , like grapple hook, 
strafe methods like leftright or mirror strafe or anti strafe 
etc 

and over time be able to track aim smoothness like how smooth ur aim is  as a factor bc that i noticein m own aim trainer it makes mreo smooth better accurac

but need to maek a spec about htis, then u amek the initial issue + prompt for a strong agent tto full reserach the issue and make it full ready with events to prove every single thign is working, and what we have/dont have/kinda have e.g. npc behavior idk i fwe have that in lua but we need that for this 

can u mirror back to me this  and make a spec/plan about this or update existing 

and like events that prove that its owrking
iw ant to super get the gui working here and host persm and client/server replication thign s 
and do as much thru lua  as possible like done almost all thru ingame map editor
liek we need espeiccally events to prove that  the gui buttons work like i watch the button get pressed live and i see it wokrs and i can pres it too
```

### 3. ctx-6cb8d6fd1bfa (primary) — 2026-12-28T18:53:24.195Z
Source reference: `aimtrainer-decisions-user-3`

```text
1. optional up to the host, all can share one, all can have their own , some can share oethers private etc
2. plrs can choose individually , host i think can force everuone but plauers can vote to not do that 
3. no just 1 npc
4. yes just fires at min charge bc ur not aimed in
5. on first contact
6. feedback that cen be shared later 



where is prompt for agent to expadn the issue



and confirming we are proving things work thru exhaustive events.jsonl events

like we know exactlt what we trying to do and how events prove that it workoed
```

## Related issues

_None recorded._

## Open questions

_Pending._

## Interpretation

### finding-61296d0d8a03 — observed — aimtrainer-duel-spec — 2026-12-28T18:40:59.821Z

Creator wants a Luau-first multiplayer trainer, reusable tools, NPC parity and a visible clickable menu.

### finding-063d6daaa764 — observed — aimtrainer-decisions — 2026-12-28T18:56:40.918Z

Creator decisions ctx-6cb8d6fd1bfa: host-selectable shared/private/mixed spaces, individual mode choice with host override subject to voting, one NPC per beam, minimum-charge unscoped fire, first-contact grapple attachment, personal feedback shareable later.

## User-visible outcome and first-person walkthrough

### finding-0ad86ef2678a — observed — aimtrainer-duel-spec — 2026-12-28T18:41:00.341Z

A player opens the menu in game. The host changes shared settings; clients see accepted revisions and unauthorized changes fail.

## Current code and owners

### finding-7bba93a3a5ed — observed — aimtrainer-duel-spec — 2026-12-28T18:41:01.730Z

GUI button submits a widget through the Luau UI host. Runtime click proof remains open.

```json
{
  "collected_utc": "2026-12-28T18:41:01.599Z",
  "commit": "a26f4734f642ea0a4683a575924f03b46090ee9e",
  "dirty": false,
  "file_sha256": "27bdaa7b4ba73e03d66eda76c9da60104a3f83a607b27d8cabb3283b1d713ead",
  "function": "api_gui_button",
  "line": 6301,
  "line_sha256": "b671474a4d121efdcd9603fdd0510f92043fbe0336ae06f446133e6a3aaada44",
  "line_text": "int api_gui_button(lua_State* L)",
  "path": "src/luau/luau-script-host.cpp"
}
```

### finding-c2cefd69ded8 — observed — aimtrainer-duel-spec — 2026-12-28T18:41:02.512Z

NPC movement input is a server capability with bounded duration. Full tool parity remains unverified.

```json
{
  "collected_utc": "2026-12-28T18:41:02.388Z",
  "commit": "a26f4734f642ea0a4683a575924f03b46090ee9e",
  "dirty": false,
  "file_sha256": "27bdaa7b4ba73e03d66eda76c9da60104a3f83a607b27d8cabb3283b1d713ead",
  "function": "api_npc_set_move_input",
  "line": 3660,
  "line_sha256": "f718f08fb7d8ac44eeafa3ecd5e1310ba356faf1a62a6570527c3584798e5650",
  "line_text": "int api_npc_set_move_input(lua_State* L)",
  "path": "src/luau/luau-script-host.cpp"
}
```

### finding-2218352a9aa9 — observed — aimtrainer-duel-spec — 2026-12-28T18:41:03.253Z

The inspected raycast uses player eye and forward. Verify camera agreement during crouch and scope.

```json
{
  "collected_utc": "2026-12-28T18:41:03.153Z",
  "commit": "a26f4734f642ea0a4683a575924f03b46090ee9e",
  "dirty": false,
  "file_sha256": "27bdaa7b4ba73e03d66eda76c9da60104a3f83a607b27d8cabb3283b1d713ead",
  "function": "api_world_raycast",
  "line": 3252,
  "line_sha256": "f91d1d738f0163ad2bec55d916de71bc41dcc5c245073e5fc766ec5e15a5056f",
  "line_text": "int api_world_raycast(lua_State* L)",
  "path": "src/luau/luau-script-host.cpp"
}
```

## Missing capabilities

### finding-2e28440a835c — observed — aimtrainer-duel-spec — 2026-12-28T18:41:03.806Z

Unverified shared gameplay settings channel and script-defined tool registration. Trace existing owners before adding bindings.

## Hypotheses and discriminating checks

### finding-9317f3cc1f43 — hypothesized — aimtrainer-duel-spec — 2026-12-28T18:41:04.556Z

A generic permission-checked state request and revision channel may close the menu gap. Existing local state alone does not prove replication.

## Alternatives

### finding-6a0122342f55 — observed — aimtrainer-duel-spec — 2026-12-28T18:41:05.323Z

Prefer existing UI and simulation owners. Reject a second GUI or damage system because it can diverge from native state.

## Events and observability

### finding-1ae667f19c8a — observed — aimtrainer-duel-spec — 2026-12-28T18:41:06.028Z

Proposed proof maps actual GUI click to request, server decision and client revision receipt. Check negative authorization and unchanged state.

```json
{
  "planned": true
}
```

### finding-b9e9a76e57f1 — hypothesized — aimtrainer-decisions — 2026-12-28T18:56:42.326Z

The planned proof contract maps P01-P33 to event chains, negative cases and visible checks. Each row needs actual owner and journal evidence. Existing GUI event names are distinguished from proposed events.

```json
{
  "planned": true
}
```

## External references

### finding-4587e028e867 — observed — aimtrainer-duel-spec — 2026-12-28T18:41:06.665Z

Local references are listed in the spec and handoff. External research is unnecessary for the initial source audit.

## Implementation

### finding-28b8f6bf4001 — observed — aimtrainer-duel-spec — 2026-12-28T18:41:07.296Z

Follow the ordered work in docs/handoffs/2026-12-28-multiplayer-aim-trainer-handoff.md. Research unresolved owners before implementation.

## Tests

### finding-98b1b2f64255 — observed — aimtrainer-duel-spec — 2026-12-28T18:41:07.959Z

Plan a pinned visible two-client run, human button press, unauthorized request, repeated charge and contact checks, and staged load up to 100.

```json
{
  "planned": true
}
```

## Technical review (Gate 1)

_Pending._

## Human review (Gate 2)

_Pending._

## Gate status

- Gate 1 (technical): open
- Gate 2 (human): pending

## Missing evidence

- research_complete
- stale_source:finding-7bba93a3a5ed
- stale_source:finding-c2cefd69ded8
- stale_source:finding-2218352a9aa9

## History

- 2026-12-28T18:36:20.200Z `issue.created` aimtrainer-duel-spec: Specify and research multiplayer Luau Aim Trainer and reusable tools
- 2026-12-28T18:53:00.938Z `work.start` aimtrainer-decisions: session=work-752183a400e9 phase=received
