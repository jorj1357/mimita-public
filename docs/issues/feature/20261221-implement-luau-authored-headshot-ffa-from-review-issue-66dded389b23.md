# issue-66dded389b23: Implement Luau-authored headshot FFA from reviewed draft

## Human report (verbatim, immutable)

> liek cna u make  aissue about it that another agent can look at  and do 
> like u are planning read agent quick plan  and other agnet is longer  code code agent


## Agent suggestion

### 2026-12-21T02:07:23.779Z — codex-headshot-plan

Handoff for the next agents. Planning/read-only pass: read the draft and current registry, list existing reusable owners and missing capabilities, resolve or flag the draft's open decisions, and append an ordered task breakdown. Implementation pass: claim the ready tasks after review, implement the mode-scoped Luau integration through existing engine owners, and preserve other modes. Verification pass: use the root dev-loop to pin a live run, validate score eligibility and duplicate handling, avatar equivalence, live reload and restoration on exit. Record build identity, script hash, journals and visual review. Detailed equipment mechanics remain with the existing reviewed engine owners.

## User context

### 2026-12-21T04:33:52.243Z — ffatest-handoff

<!-- user-context:ctx-33b684b31f0e -->
Context: `ctx-33b684b31f0e`
Source reference: `chat-ffatest-full-requirements-20261220`

> can u turn this into an issue so that  an agnet can code  this entire thing using ingame  code with lua 
> 
> and if its missing osmehting itll catch it  in the issue  
> 
> liek
> 
> the end goal here is 
> give the issue to an agnet, and then, i can  see like 
> in my creations, "ffatest" and its me vs another npc
> our bodies  are using the boy/girl compettiive avatar set
> normal animations
> but its forced first person 
> in first perrson u dont see ur bod parts u see nothign of ur body at all except for ur weapon
> make thie wepaon in the engine like its just the view model
> and the actual behavior is like a 
> 
> first weapon is tf2 sniper, aim in + charge for 60 server ticks = at 100% damage
> 
> headshot multilier 5x
> so 
> 1 tick charge = like 5 dmg
> 30 tick charge = like 15 dmg 
> 60 tick charge = like 65 dmg 
> 
> and its hitscan its a infinite thin beam
> u have to hit the actual bod parts of the other players
> 
> u get 9999 reserve ammo, and then 999 in clip
> but 
> there is like a 60 tick fire delay all editable in lua live 
> so u shoot and there is a delay 
> reloading not the delay its the fire delay u worried about
> 
> input normalization makes it so holidng RMB = aimed in, fov is 0.5x'd 
> reuse ur existing crosshair
> 
> and the actual hitscan beam comes from the camera's position like the camera's posiiton is the head's posiiton 
> so its thats how it works 
> u see it = u shooting at it 
> 
> npc can do this too 
> 
> u can crouch , wasd move, but thats all 
> 
> when aimed in = move speed 0.5x
> with like accel/decel so not instant snap to and from but settign accel to 999 measn instant snap for later itll be  basically like csgo aiming kinda 
> 
> taht is the awp
> 
> the rifle version would be 
> 
> 30 in clip 9999 in reserve
> like 0.03sec fire delay? like 5 ticks btwn shots idk
> every client tick u shoot, gain like + some recoil value accumlation, linear
> same every single time, and it affects where u shoot like the camera goes up = u shoot up too
> butu gain the same exact amount every single shot and its like up and to the left so to aim spray u would move ur mouse down to the right 
> crouching makes recoil 0.6x'd but  movement speed is 0.5x'd 
> 
> and the game flow is ffa so each actor on its own team 
> first team to like 20 points wins
> 
> phase 1 = intermission everuon loading in, liek 5 sec
> Phase 2 = countdown, 3 2 1 go reuse this
> phase 3 = active, 5 min timer, if no one gets to the score here its 20  no one gets to 20 kills before 5 min is up then round is a draw, go to phase 4
> if soemoen gets 20 kills then round winner  and go to phase 4 
> Phase 4 = results, 5 sec total configuarble, show the username/id whatever of  who was at the top 
> 
> make the visual firing effects super editable s u can see who shot  who from where not just instant 
> 
> this should be like csgo headshot only ffa modes 
> 
> and i want to focus on like  hitscan has to actual hit the head of them for it to be a hit  so 
> all bod parts can do damage but force to be headshot onl here so  disable them being able to take damage
> 
> npcs shoudl beable to do this too like vs each other 
> so if no huamn then npcs will strafe back and forth, crouch randomly, jump randomly etc
> jumping = keep all momentum and then land and then u have ur normal friction/decel
> 0 air friction
> and u can bhop chain togehter but u have to do it like  cs 1.6 u have to jump right when   u hit ground  like tight tolerance and not a lot of speed gain
> 
> in air ur accuracy is the exact same no inair inaccuracy to allow more varied movement 
> 
> npcs should fight each other and have configrable aim difficulty and stuff 
> 
> etc
> 
> can u putthis all in the spec, make a issue based on the spec, and hten write a prompt for a code agent to  inspect or cofnirm the issue's insepction of the repo and what wer have right now vs what we need and the end goal is i can pla this  and its all done thru lua  in my creations > ffatest

## Agent suggestion

### 2026-12-21T04:38:13.504Z — ffatest-handoff

Expanded target from ctx-33b684b31f0e. The completion destination is My Creations > ffatest, playable against an NPC and with NPC versus NPC. Full requirements and numeric values are in docs/specs/gamemodes/headshot-ffa-luau.md. The copyable coding-agent prompt is docs/workflows/ffatest-code-agent-prompt.md. Audit the current repo first and attach a supported/partial/missing/unverified capability matrix with file and symbol evidence. Record gaps as ordered tasks, specify any missing generic native capabilities, then implement the Luau creation and prove it through real dev-loop runs. Keep live tuning in Luau and preserve other modes. Flag the rifle cadence and charge-curve ambiguities for review. Do not mark done on a build alone.

## User context

### 2026-12-21T05:12:27.338Z — opencode

<!-- user-context:ctx-638b9da27118 -->
Context: `ctx-638b9da27118`
Source reference: `ses_d68fc1aacffeWU9L0y8WPrm0YS:msg_29703e54f001DHOO8fi3x5qa8a`

> # Code agent prompt for ffatest
> 
> Copy the following into the coding agent's task.
> 
> ---
> 
> Implement and verify the playable MiMITA creation My Creations > ffatest.
> Own issue issue-66dded389b23. Read
> docs/specs/gamemodes/headshot-ffa-luau.md for the target contract and user
> values. Follow AGENTS.md, docs/ROUTER.md and the root dev-loop authority.
> 
> Start with a read-only repository audit. Do not infer support from an API name.
> For each R-HEADSHOT rule, trace the in-game editor or creation entry through
> the registered Luau capability, native consumer, server/client state and
> observable event. Inspect the existing world-project templates, Luau registry,
> mode and round lifecycle, avatar assets, camera/viewmodel, movement, hit-volume,
> equipment, NPC and effects owners. Cite exact files and symbols. Compare
> requested behavior with current code. Mark each item supported, partial,
> missing or unverified. Distinguish source findings from live proof.
> 
> Record the matrix and ordered tasks on the issue. For every gap state the
> first missing step, owner, proposed change, dependencies and acceptance proof.
> Check the open decisions in the spec. Ask for material decisions only. Preserve
> the user's values and flag the conflicting rifle cadence and charge curve.
> If a required generic capability is missing, specify and review its contract
> before implementing the smallest native change through the existing owner.
> Do not silently substitute a hardcoded native mode for Luau authoring.
> 
> Implement the creation, its Luau scripts and editable settings through the
> existing creation workflow. Reuse engine capabilities where possible. Keep
> server authority, clean up overrides on exit, and preserve other modes.
> Support live editing of mode settings and NPC policy. Coordinate shared edits
> and request any required builds only through the root dev-loop. Do not launch
> a compiler directly or interrupt another agent's processes.
> 
> Prove the actual experience through the dev-loop. Open My Creations > ffatest,
> play against an NPC, then run NPC versus NPC. Verify the avatar set, remote
> animations, first-person viewmodel only, existing crosshair, head-only damage
> and score, movement policy, both presets and live edits. Verify phase flow,
> score-limit win, timeout draw and results. Capture pinned client/server
> journals, build identity, script revision, run IDs and visual evidence.
> Check invalid reload and exit cleanup. Record observed results and gaps.
> A build alone does not complete the issue. Obtain human visual review for
> presentation and keep the issue open if runtime proof is missing.
> 
> Return the capability matrix, changed paths, build and run IDs, evidence links,
> remaining decisions and the exact steps to open ffatest in game.

## Agent suggestion

### 2026-12-21T05:28:20.062Z — opencode-ffatest-plan

Read-only capability audit for ffatest (opencode-ffatest-plan, 2026-12-21). Source findings only; no live run, build, or runtime proof was performed in this pass. Working tree contains unrelated in-progress edits (payload objective, editor bridge, updater, footsteps); do not overwrite them.

SUMMARY
The engine has strong native owners for match phases, FFA scoring, visible hit volumes, hitscan/body-part damage, weapon definitions, recoil, first-person camera, avatar policy, movement presets, NPC behavior, and shot visuals. However, there is no generic way for a Luau-authored world creation to register/select a mode, own its phase/score/results HUD, or set mode-scoped avatar/camera/movement/weapon/hit/NPC/effect policies. Play Local hardcodes sandbox and no startup NPCs. Current Luau capabilities reach only a subset of those owners, and several relevant owners (charge, aim/crouch speed modifiers, crouch recoil scaling, replicated scripted shot effects, per-creation weapon policy) are missing or partial. Implementing ffatest by adding native config/gamemodes/ffatest.json would be a hardcoded native mode and is not an acceptable substitute for Luau authoring.

CAPABILITY MATRIX

R-01 Match flow
- Native shared lifecycle/phases/countdown/results/score-limit/timeout/FFA per-actor kills/HUD: SUPPORTED NATIVELY, not Luau-authorable. Evidence: src/network/server-gamemode.cpp (serverGamemodeTick, checkMatchWinConditions, broadcastDuelState, endObjectiveRound), config/gamemodes/ffa.json, config/gui/gamemode-meta-gui.json (ffa layout), src/network/community-match-client.cpp (phase/winner HUD).
- Luau mode registration/selection/phase control: MISSING. Evidence: src/mapeditor/map-editor.cpp MapEditor::playTest hardcodes settings.gameMode = "sandbox" and startup NPC count 0; world-project manifests (src/worldproject/world-project-types.h) have no mode field; config/luau/capabilities.json has no mode registration/start/phase API; src/network/server-gamemode.cpp notifyLuauRoundPhase returns unless surviveDurationMode(d); src/vehicles/vehicle-script-capabilities.cpp commitMode mirrors HUD only when matchMode == "vehicle_match".
- Per-actor FFA score/winner/draw/results projection for Luau: MISSING/PARTIAL. score.get/set and team.set/roster are blue/orange/spectator only (vehicle-script-capabilities.cpp); no per-actor score or draw/leader fields; ui.announce only emits vehicle.ui.announce journal event and does not reach a client HUD consumer.
- Deterministic simultaneous winner, empty-session, disconnect and respawn policy: UNVERIFIED/MISSING for the target mode; native FFA has some behavior but no reviewed ffatest policy.

R-02 Avatar and first-person view
- Competitive avatar assets and animations: PARTIAL. Assets exist (assets/avatars/abusiveboy, abusivegirl3, etc.; animation profiles/registry), and native mode/role avatar allow/deny policy exists (GamemodeAvatarPolicy in src/gamemode/gamemode.h; serverResolveActorSpawnProfile and isAvatarAllowedByPolicy in src/network/server-gamemode.cpp / server-avatar-network.cpp). But competitive_no_headless allows 13 avatars including headless; no curated boy/girl pair with proven equivalent dimensions/hit volumes; sizeScale is client-supplied (src/network/server-packets.cpp) and not normalized by mode.
- Remote third-person body animation: SOURCE SUPPORTED, UNVERIFIED for ffatest. Existing avatar animation registry/render path; no ffatest run.
- Forced first person + viewmodel only + no local body parts + existing crosshair: PARTIAL/MISSING. Native force_first_person exists (Gamemode::forceFirstPerson, CommunityMatchClient::forceFirstPerson, engine-tick-camera.cpp); weapon viewmodel exists (WeaponSystem::render, WeaponViewModel); crosshair exists (engine-tick-ui-game-hud.cpp, CrosshairConfig). But src/render/render-player.cpp sets hideHead = isLocal && !cam.thirdPerson, and src/entities/player-render.cpp only skips the head part; local torso/arms/legs remain rendered. No Luau capability sets avatar/camera/first-person policy.
- Restore camera/movement/avatar on exit/disconnect/script failure: PARTIAL. Native mode/role resolution has restore paths, but Luau has no scoped override transaction; environment.set mutates MapConfigRegistry and world.set_spawn leaves ServerGameOverrides set after script stop (closeRuntime only releases holds/triggers/interactions).

R-03 Head-only eligibility
- Authoritative visible hit volumes/body-part classification for native hitscan: SUPPORTED NATIVELY. Evidence: src/network/server-attack.cpp (body-part boxes, traceHitscan, computeHitscanDamage), src/combat/weapon-execution.cpp (allowedBodyParts returns 0 for disallowed parts), src/network/server-damage.cpp (applyActorDamage classifies/records body_part), docs/specs/networking/visible-hit-volumes.md.
- Luau head classification/eligibility: MISSING. world.raycast approximates actors with a chest sphere at pos.z+0.9 radius 0.55 and returns only kind/id/point/normal/distance (api_world_raycast in src/luau/luau-script-host.cpp); it does not use visible hit volumes or return a body region. world.get_aim_point uses pos.z+1.5. combat.on_hit is a read-only feed drained after damage; actor.apply_damage applies damage (source Environment, no attacker credit) and cannot reject/zero body damage.
- Camera/head origin and server-confirmed shot: PARTIAL/UNVERIFIED. First-person camera eye height is PLAYER_HEIGHT*0.52*crouchScale in engine-tick-camera.cpp; Luau playerEye is pos.z+1.5. Native server attack validates client aim/muzzle origin with tolerance, not a Luau camera/head origin contract. No generic scripted-shot capability returns confirmed region/eligibility/damage/score joined by event ID.
- World obstruction/self-hit/duplicate rejection: native authority supports it for native weapons; not exposed/proven for Luau.

R-04 Equipment presets and live settings
- Native weapon definitions/ammo/fire delay/head multiplier/recoil/spread/hitscan: SUPPORTED NATIVELY. Evidence: config/weapons/*/config.json, src/combat/weapon-json-config.cpp, weapon-data.cpp, WeaponRegistry, WeaponRecoilDefinition; actor-preset weapon_overrides support damage, headshot_multiplier, fire_delay, magazine_size, reserve_ammo, recoil, spread, hitscan, allowed_body_parts (src/combat/actor-preset-weapons.cpp, src/gamemode/match-roles.cpp).
- Luau grant/equip/state: PARTIAL. player.grant_weapon accepts only existing WeaponRegistry IDs and optional initial ammo; player.equip_weapon/player.weapon_state are read/select only. No Luau API creates or overrides a mode-scoped weapon definition or live fire cadence/charge/head multiplier/allowed body parts/ADS/movement values.
- Live per-creation AWP/rifle presets: MISSING. config/weapons hot reload is global (WeaponData::reloadBuiltinWeaponsIfChanged in weapon-json-config.cpp), not creation-scoped. MapConfig weapon_overrides are parsed/stored but have no runtime consumer (search shows only map-config/map-editor-projects).
- AWP charge: MISSING NATIVELY. WeaponFireMode::Charge and chargeAmount exist (src/combat/weapon-types.h, weapon-runtime.cpp) and fire_mode "charge" is parsed (weapon-json-config.cpp), but no charge accumulation/damage-curve/reset/use in firing code.
- Recoil feedback up/left, deterministic, crouch 0.6x, recovery/accumulation: PARTIAL. Native weapon recoil fields/camera.addWeaponRecoil/viewmodel recoil exist (weapon-fire-effects.cpp, engine-tick-camera.cpp, weapon-viewmodel.cpp); no crouch scaling or Luau live override.
- Aim FOV 0.5 and aim/crouch movement speed scales: PARTIAL. Native mode camera.aim_fov exists (GamemodeAimFov, engine-tick-camera.cpp) but is native JSON only; MovementConfig has no aim/crouch speed multiplier fields.
- Reject invalid settings/keep last valid revision: script compile/validation last-valid reload exists (LuauScriptHost::reloadRuntime), but no validated transactional mode-settings layer for these values.

R-05 Movement
- Shared movement kernel with ground/air speed, accel/decel, air friction, jump, auto-bhop/speed cap, dash/down-dash/freeze toggles: SUPPORTED NATIVELY (src/physics/movement/movement-types.h, movement-step.cpp, config/movement/*.json, MovementJsonConfig::loadPresetInto/applyRuntimeConfig). Native gamemode/role movement_preset selection exists (Gamemode::movementPreset, RoleMovementCache, CommunityMatchClient).
- Aim/crouch speed modifiers, landing-window bhop gain cap, configurable accel/decel exposed to Luau: MISSING/PARTIAL. No Luau movement-policy capability; no aim/crouch speed multiplier fields; jump_buffer/coyote exist but are not the requested tight landing-window chained-jump contract; no mode-scoped live cleanup.
- Shared movement for NPCs: SUPPORTED via npc.set_move_input -> npcSetScriptMoveInput -> shared physicsMainUpdate in src/npc/npc.cpp; note script movement input sets attack=false and native aim/fire policy remains separate.

R-06 NPC participation
- Spawn/remove/heal NPC and movement input: SUPPORTED. actor.spawn/remove/heal, npc.set_move_input/clear_move_input, npc.set_loadout; api_actor_spawn calls NpcSystem::spawnNpc + finalizeServerNpcSpawn; movement uses shared kernel.
- Live configurable aim difficulty, reaction timing, strafe/crouch/jump policy and reproducible seed: PARTIAL/MISSING. npc.set_behavior selects a named BehaviorProfileRegistry profile and applies native difficulty; profiles carry reaction/aim/strafe/crouch/jump techniques, but no Luau API sets individual values live per creation. actor.spawn accepts initial difficulty only. npc.rngState is native and no decision seed is exposed.
- Script-commanded NPC aim/attack or generic action request: MISSING/PARTIAL. Native NPC brain/combat owns targeting and firing (npc.cpp tryFire); script movement input does not command attacks. NPC vs NPC under sandbox/Play Local is unverified; native npc_targeting exists but Play Local does not configure it.

R-07 Presentation and live authoring
- Creation discovery/My Creations/Play Local: PARTIAL. WorldProjectStore/project catalog/My Creations supports map/game projects; creator_template command instantiates config/world-projects/templates/*; Play Local launches a sandbox listen server with no startup NPCs. GUI Create has no template selector (gCreateTemplate fixed Empty). No ffatest project exists in AppData WorldProjects.
- Script persistence/live reload/last valid/invalid rejection: SUPPORTED at script host level. WorldProjectStore working scripts, LuauCodeEditor openProjectDocument, LuauScriptHost::reloadRuntime per-script compile/validation, luau.script.reloaded, code_editor.live_reload.rejected, previous VM/state preserved.
- Editable settings/NPC policy in creation: PARTIAL. Script constants/project files (project.file_read/write, state.*) and live reload work; no dedicated mode settings schema/UI or validated mode-policy API.
- Editable/replicated firing visual effects with origin/endpoint/actor attribution: PARTIAL/MISSING. Native ShotEventPacket already carries shooter/target/origin/hit/beamEnd/weapon and clients render tracers (server-attack.cpp, weapon-viewmodel/effect-part); effect.spawn is client-only/local and there is no server-to-client script event or Luau API to emit/configure replicated shot visuals. sound.broadcast is audio-only; camera.shake/ui.damage_number are local.
- Diagnostics/capability denial: SUPPORTED at host level (luau.api.denied, creative.capability.denied, luau.script.failed/log); ffatest-specific diagnostics do not exist yet.

ORDERED TASKS (implementation phase; dependencies in parentheses)
1. Resolve open decisions and write the generic capability contracts into docs/specs/gamemodes/headshot-ffa-luau.md (and relevant owner specs) before code. No hardcoded native ffatest mode.
2. Add generic Luau-authored creation mode host over the shared gamemode lifecycle: creation mode declaration/activation, phase timers/callbacks, per-actor FFA scores, deterministic win/draw/results, replicated phase/score/leaderboard HUD, duplicate-transition rejection, and automatic scope cleanup on reload/stop/project change/disconnect. Reuse server-gamemode.cpp, community-match-client.cpp, match-leaderboard.cpp, mode.commit/read; no changes to existing modes.
3. Add mode-scoped avatar/camera presentation policy: curated boy/girl allowlist with dimension/hit-volume validation, forced first person, hide all local body parts while keeping remote animated bodies and the existing equipment viewmodel/crosshair, restore on exit/disconnect/script failure. Reuse GamemodeAvatarPolicy, CommunityMatchClient::forceFirstPerson, render-player.cpp/player-render.cpp, WeaponSystem/WeaponViewModel, CrosshairConfig; fix local full-body hiding and scoped restore.
4. Add mode-scoped movement policy through the shared movement owner: WASD/crouch/jump only, disable dash/down-dash/freeze, zero air friction, jump momentum preservation, landing-window chained jump with capped gain, configurable accel/decel and aim/crouch speed modifiers, human+shared NPC kernel, live edits and cleanup. Reuse movement-step.cpp/MovementConfig/MovementJsonConfig/RoleMovementCache.
5. Add mode-scoped weapon/equipment and hit authority through the existing weapon/damage owners: live AWP/rifle presets (ammo, cadence, charge curve/reset/unscoped policy, aim FOV, head multiplier, allowed body parts=head, deterministic recoil + crouch scaling, recovery), server-confirmed hitscan from camera/head origin against visible hit volumes, body hits zero damage/score, occlusion/self/duplicate rejection, confirmed event IDs joining region/eligibility/damage/score, transactional validation and last-valid retention.
6. Add Luau NPC policy/action surface: target selection, movement/crouch/jump/strafe, aim difficulty/reaction, seeded decisions, and script-requested aim/attack through shared validated weapon/action owners; prove human-vs-NPC and NPC-vs-NPC with decision/input/outcome IDs.
7. Add editable replicated firing presentation (origin/endpoint/actor attribution) through the existing effects/tracer/shot-event owner, scoped to the creation; add the ffatest world-project template/project, Luau scripts/settings, live-edit validation and diagnostics through the existing creation workflow (creator_template / code editor / My Creations).
8. Prove via root dev-loop only: build note + approved build request, pinned client/server journals, build/generation/SHA, script hash, run IDs, screenshots/visual evidence; verify My Creations > ffatest, human vs NPC, NPC vs NPC, avatars/animations, first-person viewmodel/crosshair, head-only damage/score, movement policy, both presets, live edits, phase flow, score-limit win, timeout draw, results, invalid reload, and exit cleanup. Obtain human visual review; keep issue open if runtime proof is missing.

PROPOSED GENERIC CONTRACTS TO REVIEW (not implemented; no API names approved yet)
- A mode declaration/activation contract so a world project's server Luau can select a creation-owned mode at launch (instead of Play Local hardcoding sandbox), with shared runtime owning phase timing, score/results, and replicated HUD; Luau supplies rules and receives phase events. Extend existing game.round/on_round_phase and mode.commit/read rather than adding a second lifecycle.
- A transactional mode-scoped policy surface (owner-validated, revisioned, atomically rejected on invalid values, auto-restored on script stop/reload/project change/disconnect) for: avatar/camera/first-person policy; movement modifiers/abilities; weapon profile/charge/recoil/ammo/aim FOV; hit eligibility (head-only); NPC policy; and replicated shot presentation.
- A scripted shot/eligibility operation through the weapon/damage owner that uses the authoritative visible hit volumes and camera/head origin, returns confirmed region/eligibility/damage/score event IDs, and does not trust client claims. Current actor.apply_damage/combat.on_hit are not sufficient.
- A generic server-to-client presentation event (or reuse of ShotEventPacket) so server Luau can emit editable shot origin/endpoint/actor attribution to all clients; client-only effect.spawn cannot prove remote shots.

OPEN DECISIONS NEEDING CONFIRMATION (material only)
1. Rifle cadence: 0.03 s (~2 ticks at 60 Hz) vs 5 ticks (0.0833 s). The user quote contains both; recommend choosing one default and exposing it live. AWP 60-tick delay: confirm it is a cooldown after an accepted shot (as the user clarified) rather than a trigger delay.
2. AWP charge curve: confirm piecewise linear through (1 tick, 5), (30, 15), (60, 65) base damage before the 5x head multiplier, or another interpolation; confirm charge reset timing (release/shot/reload) and whether unscoped shots are allowed (and their damage).
3. Exact competitive boy/girl asset IDs and whether dimensions/sizeScale must be normalized to equal gameplay dimensions/hit volumes (e.g. abusiveboy + abusivegirl3?).
4. Simultaneous threshold winners (tie -> draw?), empty-session result, disconnect handling, and respawn timing policy.
5. Movement/recoil tuning defaults (landing window, bhop gain cap, accel/decel, recoil recovery/accumulation) after measurement; these can be live settings with review after first measurement.

CURRENT STEPS TO OPEN ffatest IN GAME
No ffatest creation exists yet. Current creation path: main menu > My Creations lists local world projects; Play Local launches a sandbox listen server and no startup NPCs. Terminal helpers: creator template <project-id> [template-id], creator open <project-id>, creator play_local <project-id>. After implementation, create/instantiate the ffatest project through the creation workflow/template, then open My Creations > ffatest > Play Local (or creator play_local ffatest), and verify the script loads from the project working/scripts directory.

## User context

### 2026-12-21T21:04:59.761Z — opencode

<!-- user-context:ctx-c961cbea0832 -->
Context: `ctx-c961cbea0832`
Source reference: `ses_d65b8dabdffeKpqu5i1mSHG00A:msg_29a6c00d80018J0qUCoCdX7pZb`

```text
Implement the complete playable MiMITA creation “ffatest”.

Read:
- AGENTS.md
- docs/ROUTER.md
- docs/specs/gamemodes/headshot-ffa-luau.md
- docs/workflows/ffatest-code-agent-prompt.md
- Issue issue-66dded389b23

Use the new shared issue workflow. Record original user reports, research findings, code paths, functions, evidence events, tests, and open decisions.

Goal:
My Creations > ffatest > Play launches a repeating headshot-only FFA match.

Requirements:
- Competitive boy/girl avatars with normal remote animations.
- Forced first person, showing only the equipment viewmodel locally.
- Rifle and sniper presets configurable live through Luau.
- Server-authoritative head-only scoring.
- Configurable Luau NPC movement and decisions.
- Support human versus NPC and NPC versus NPC.
- Five-second intermission, countdown, five-minute round.
- First to 20 eliminations wins. Timeout without a winner is a draw.
- Show results, reset scores, respawn actors and repeat.
- Support eight actors total for the requested expanded test.

Before implementing:
1. Audit existing APIs and their actual native consumers.
2. Record supported, partial, missing and unverified capabilities.
3. Reuse existing owners. Specify missing generic capabilities before adding them.
4. Resolve or clearly flag conflicting settings in the spec.

Implement through the existing in-game creation and Luau workflow.

Verify through the root dev-loop:
- Creation appears in My Creations and opens in Edit and Play.
- Visible avatar and first-person behavior.
- Server-confirmed scoring and rejection of ineligible hits.
- NPC versus NPC and human versus NPC.
- Live settings reload and invalid-script recovery.
- Win, draw, results and repeating rounds.
- Cleanup when exiting the mode.

Record exact build IDs, run IDs, script hashes, journal paths, test results and visual evidence.

Gate 1 requires technical proof.
Gate 2 requires human review.

Continue through implementation and verification. Preserve unrelated changes and report any remaining gaps honestly.

can u make this prompt better for a handoff fora  new agnet  so taht the agent will full understadn waht ffatest mode is and make teh issue bettter with this new workflow then implement
```

## Context

### 2026-12-21T21:12:36.756Z — ffatest-impl

expected_behavior: My Creations > ffatest opens in Edit and Play and launches a repeating Luau-authored headshot-only FFA: competitive boy/girl avatars with normal remote animations, forced first person with equipment viewmodel only locally, live Luau rifle/sniper presets, server-confirmed head-only scoring, configurable Luau NPC decisions/movement, human-vs-NPC and NPC-vs-NPC, 5s intermission, 3-2-1 countdown, 5m active, first to 20 wins, timeout draw, 5s results, reset/respawn/repeat, eight actors total, clean exit cleanup.
acceptance: Pinned root dev-loop build and runs prove creation discovery, avatar/first-person presentation, head-only scoring and ineligible rejection, rifle/sniper presets and live settings reload, invalid-script last-valid recovery, NPC-vs-NPC and human-vs-NPC, win/draw/results/repeating rounds, eight-actor expanded test, and cleanup on exit; Gate 1 technical_review passes and Gate 2 human visual review is recorded separately.
paths: ['docs/specs/gamemodes/headshot-ffa-luau.md', 'docs/workflows/ffatest-code-agent-prompt.md', 'src/luau/luau-script-host.cpp', 'src/network/server-gamemode.cpp', 'src/network/server-attack.cpp', 'src/network/server-damage.cpp', 'src/combat/weapon-execution.cpp', 'src/combat/weapon-json-config.cpp', 'src/combat/actor-preset-weapons.cpp', 'src/render/render-player.cpp', 'src/entities/player-render.cpp', 'src/engine/engine-tick-camera.cpp', 'src/physics/movement/movement-step.cpp', 'src/mapeditor/map-editor-commands.cpp', 'src/mapeditor/map-editor.cpp', 'src/worldproject/world-project-store.cpp', 'config/luau/capabilities.json', 'config/world-projects/templates']
risk: Large cross-owner feature spanning mode lifecycle, creation/Luau workflow, avatar/camera, movement, weapons, hit authority, NPC, HUD and effects. Preserve other modes and unrelated working-tree edits; do not hardcode a native ffatest substitute or trust client score claims.
proof_expectation: Root dev-loop approved build plus pinned client/server journals, build/generation/SHA, script hashes, run IDs, screenshots/visual evidence, and mutation/negative checks for head-only scoring and duplicate rejection; Gate 1 technical evidence then Gate 2 human acceptance.

## Stage

### 2026-12-21T21:12:36.837Z — ffatest-impl

Workflow stage: research

## User context

### 2026-12-21T21:12:36.925Z — ffatest-impl

<!-- user-context:ctx-ed59b37555b8 -->
Context: `ctx-ed59b37555b8`
Source reference: `ses_d65b8dabdffeKpqu5i1mSHG00A:msg_29a6f15bd001WKPLr1B42yD26O`

```text
yes can u do that all
```

## Attempt

### 2026-12-21T21:20:30.038Z — ffatest-impl

Source: build (build-request-5a0835774b23:requested)
Hypothesis: Implement playable ffatest creation through creation-owned mode JSON, template, weapon presets and Luau NPC script
Result: unknown
Files: src/gamemode/gamemode.h, src/gamemode/gamemode.cpp, src/network/server.cpp, src/game/server-policy-module.cpp, src/network/server-gamemode.cpp, src/mapeditor/map-editor-commands.cpp, config/weaponsets.json, config/weapons/ffatest_sniper/config.json, config/weapons/ffatest_rifle/config.json, config/actor-presets/ffatest.json, config/movement/movement-ffatest.json, config/world-projects/templates/ffatest
Build: build-request-5a0835774b23 generation=0
Run: 
Next: wait for build approval and publish

## Research finding (interpretation)

### 2026-12-21T21:21:14.415Z — ffatest-impl

Finding: `finding-6232e7a6db75` (observed)

ffatest is a creation in My Creations authored through the in-game Luau creation workflow, not a hardcoded native mode. Native engine owners provide reusable validated simulation/rendering; Luau owns mode rules, live presets and NPC decisions. The match is a repeating headshot-only FFA with forced first person, competitive boy/girl avatars, server-confirmed head-only scoring, sniper/rifle presets, 5s intermission, 3-2-1 countdown, 5m active, first to 20 wins, timeout draw, 5s results, reset/respawn/repeat and eight actors total.

## Research finding (user_experience)

### 2026-12-21T21:21:14.877Z — ffatest-impl

Finding: `finding-70b77d4324be` (observed)

First-person walkthrough: I open My Creations, see ffatest, press Play, and spawn in a competitive arena with a sniper/rifle viewmodel and existing crosshair. I cannot see my own body parts locally, while other clients see my animated competitive avatar. I aim, fire, and only confirmed head hits score; body hits do nothing. NPCs fight me and each other using Luau-configured movement and difficulty. A 5s intermission loads everyone, a 3-2-1 countdown starts a 5-minute round, first to 20 wins or timeout draws, results show the leader/stable IDs for 5s, then scores reset, actors respawn and the next round begins. I can edit settings and NPC behavior live, invalid scripts preserve the last valid version, and leaving the mode restores camera, movement, weapons, avatars, HUD and effects.

Data: {
  "expanded_test": "8 actors total; human vs NPC and NPC vs NPC",
  "walkthrough": [
    "open My Creations",
    "select ffatest",
    "Edit",
    "Play",
    "observe avatars/first person/viewmodel",
    "play headshot-only FFA",
    "edit live settings/script",
    "invalid reload preserves last valid",
    "exit cleanup"
  ]
}

## Research finding (related_issue)

### 2026-12-21T21:21:15.305Z — ffatest-impl

Finding: `finding-748a95e5d467` (observed)

Related editor Play/Pause and Luau NPC ownership work should be reused rather than duplicated.

Data: {
  "issue_id": "issue-1fde7fee00b1",
  "relation": "related",
  "reuse": "Editor Play/Pause/object insertion workflow and scenario patterns."
}

## Research finding (related_issue)

### 2026-12-21T21:21:15.761Z — ffatest-impl

Finding: `finding-163e432bfc65` (observed)

Payload/Luau NPC ownership and live-edit work is the reusable owner pattern for configurable NPC behavior.

Data: {
  "issue_id": "issue-676d43d88c5a",
  "relation": "related",
  "reuse": "Luau-owned NPC navigation/decisions and live reload patterns."
}

## Research finding (current_code)

### 2026-12-21T21:21:16.410Z — ffatest-impl

Finding: `finding-03205c1261e5` (observed)

MapEditor::playTest starts the local listen server with hardcoded sandbox mode and no startup NPCs; creation play path must resolve the creation-owned mode instead.

Data: {
  "call_chain": "My Creations/creator play_local -> MapEditor::playTest -> startListenServer",
  "cause_status": "observed",
  "collected_utc": "2026-12-21T21:21:16.303Z",
  "commit": "6809fa4fc87ab7f18f75cea391ff07f54fb018ed",
  "dirty": true,
  "file_sha256": "67d64edf3a23cad19d38dfd5e54a17b224355c749eade88f52cb85e2a987a2e0",
  "function": "MapEditor::playTest",
  "line": 8902,
  "line_sha256": "f65751b4460093280b0ffcd449a92b009b0faf3a92b595a7fde608bfbbda0b87",
  "line_text": "bool MapEditor::playTest()",
  "path": "src/mapeditor/map-editor.cpp",
  "purpose": "local Play Test/Play Local launch path"
}

## Research finding (current_code)

### 2026-12-21T21:21:17.283Z — ffatest-impl

Finding: `finding-a99e8573f815` (observed)

creator_template reads template.json scripts and map but previously did not copy a creation-owned mode.json; the new template path copies it into working/mode.json.

Data: {
  "call_chain": "creator template -> creatorTemplateCommand -> WorldProjectStore.writeWorkingScripts/writeWorking",
  "cause_status": "observed",
  "collected_utc": "2026-12-21T21:21:17.139Z",
  "commit": "6809fa4fc87ab7f18f75cea391ff07f54fb018ed",
  "dirty": true,
  "file_sha256": "f4ce2f005826dadd87c70393de4c097d6737b780a595c2b32b0210fa0a440fb7",
  "function": "creatorTemplateCommand",
  "line": 70,
  "line_sha256": "a27a3444a91f6e44e15934acd8e4b087ca755d66e75291ebeef98580abf0f4e6",
  "line_text": "void creatorTemplateCommand(const std::vector<std::string>& args)",
  "path": "src/mapeditor/map-editor-commands.cpp",
  "purpose": "template instantiation into WorldProjectStore working directory"
}

## Research finding (current_code)

### 2026-12-21T21:21:18.318Z — ffatest-impl

Finding: `finding-43618481d8d2` (observed)

WorldProjectStore owns project creation/version persistence and working files used by My Creations and the code editor.

Data: {
  "call_chain": "creatorProjectCreate -> WorldProjectStore::createFromMap -> saveVersion",
  "cause_status": "observed",
  "collected_utc": "2026-12-21T21:21:18.213Z",
  "commit": "6809fa4fc87ab7f18f75cea391ff07f54fb018ed",
  "dirty": false,
  "file_sha256": "d97696b77c9a6184afb106bbad706318ac876cb1eaccae5bb510ea4d2039780d",
  "function": "WorldProjectStore::createFromMap",
  "line": 654,
  "line_sha256": "7c47fd3d5fabca38cddd4e8f1b1176a742bf5dd44dfcfd9e9787f5b733dfa353",
  "line_text": "bool WorldProjectStore::createFromMap(const std::string& projectId,",
  "path": "src/worldproject/world-project-store.cpp",
  "purpose": "creation discovery and persisted project state"
}

## Research finding (current_code)

### 2026-12-21T21:21:19.505Z — ffatest-impl

Finding: `finding-77253b6962ff` (observed)

Server policy startup loads gamemodes and now loads a creation-owned mode.json beside the startup map path into GamemodeRegistry.

Data: {
  "call_chain": "startListenServer -> HostRuntime::serverPolicyStartup -> GamemodeRegistry::loadDirectory/loadCreationModeFile",
  "cause_status": "observed",
  "collected_utc": "2026-12-21T21:21:19.378Z",
  "commit": "6809fa4fc87ab7f18f75cea391ff07f54fb018ed",
  "dirty": true,
  "file_sha256": "4d2ead9752596d1f5aeb8d5c3bd5c2cbc0b27f1717c379893dee8f8be299bf47",
  "function": "serverPolicyStartup",
  "line": 120,
  "line_sha256": "34e9ff0a5182b39d80f435d173575e9511bd18a844f473e662584b31bb86540d",
  "line_text": "int serverPolicyStartup(const mimita::host::ServerStartupV1* request,",
  "path": "src/game/server-policy-module.cpp",
  "purpose": "game-generation mode/config startup"
}

## Research finding (current_code)

### 2026-12-21T21:21:20.830Z — ffatest-impl

Finding: `finding-7f441a443cb7` (observed)

serverCommunityStartMatch resolves community mode ids through CommunityServerConfig; new fallback allows a creation-owned mode id present in GamemodeRegistry.

Data: {
  "call_chain": "serverPolicyConfigure -> serverCommunitySetMode -> serverCommunityStartMatch",
  "cause_status": "observed",
  "collected_utc": "2026-12-21T21:21:20.725Z",
  "commit": "6809fa4fc87ab7f18f75cea391ff07f54fb018ed",
  "dirty": true,
  "file_sha256": "3ddfa1fa61504b4f420a6cfc9ff87acdf63b18b9036e612016e17f7f3e925a4b",
  "function": "serverCommunityStartMatch",
  "line": 1384,
  "line_sha256": "853eac075cf2891ef3689f6baf54e5fe14c097aa0ca42e44c013cf231aa2106f",
  "line_text": "void serverCommunityStartMatch(bool skipIntermission, const std::string& requestedMode)",
  "path": "src/network/server-gamemode.cpp",
  "purpose": "resolve mode/gamemode id and start match"
}

## Research finding (current_code)

### 2026-12-21T21:21:22.452Z — ffatest-impl

Finding: `finding-268de3d4deff` (observed)

Luau actor.spawn, npc.set_behavior, npc.set_loadout and npc.set_move_input are the existing reusable NPC owners for Luau-controlled NPC participation.

Data: {
  "call_chain": "ffatest main.luau on_tick -> actor.spawn -> NpcSystem/finalizeServerNpcSpawn",
  "cause_status": "observed",
  "collected_utc": "2026-12-21T21:21:22.338Z",
  "commit": "6809fa4fc87ab7f18f75cea391ff07f54fb018ed",
  "dirty": true,
  "file_sha256": "9cd5acbbe23a52e36d9e1407d38d305bb55f82c58e25ecf5ac32e34a2683e694",
  "function": "api_actor_spawn",
  "line": 2216,
  "line_sha256": "296440c7b227389a1b4db309584f358d52d1915abc20df0f11e0ab119c33218e",
  "line_text": "int api_actor_spawn(lua_State* L)",
  "path": "src/luau/luau-script-host.cpp",
  "purpose": "spawn server-authoritative NPCs with behavior/loadout/position"
}

## Research finding (current_code)

### 2026-12-21T21:21:24.241Z — ffatest-impl

Finding: `finding-e7013ddc2be2` (observed)

Luau player.grant_weapon/equip_weapon grant the creation weapon presets to human players through the existing weapon owner.

Data: {
  "call_chain": "ffatest main.luau -> player.grant_weapon/equip_weapon -> ServerPlayer weaponRuntimes",
  "cause_status": "observed",
  "collected_utc": "2026-12-21T21:21:24.139Z",
  "commit": "6809fa4fc87ab7f18f75cea391ff07f54fb018ed",
  "dirty": true,
  "file_sha256": "9cd5acbbe23a52e36d9e1407d38d305bb55f82c58e25ecf5ac32e34a2683e694",
  "function": "api_player_grant_weapon",
  "line": 4123,
  "line_sha256": "ede47b4ba8477631309f44aa9880ad23fae3d8e096a8fa325ee1947e5644e582",
  "line_text": "int api_player_grant_weapon(lua_State* L)",
  "path": "src/luau/luau-script-host.cpp",
  "purpose": "server-authoritative weapon grant/equip"
}

## Research finding (current_code)

### 2026-12-21T21:21:27.405Z — ffatest-impl

Finding: `finding-5f8861979d8a` (observed)

Head-only damage is enforceable through existing WeaponDefinition.allowedBodyParts: computeHitscanDamage returns zero for disallowed body parts.

Data: {
  "call_chain": "server attack hitscan -> computeHitscanDamage -> allowedBodyParts/head multiplier",
  "cause_status": "observed",
  "collected_utc": "2026-12-21T21:21:27.259Z",
  "commit": "6809fa4fc87ab7f18f75cea391ff07f54fb018ed",
  "dirty": false,
  "file_sha256": "d2b9abbcb5d2ab79ca56a1fbdad8ffeb085bf56a017956761e9db3e4264f7907",
  "function": "computeHitscanDamage",
  "line": 188,
  "line_sha256": "906877cb9be800ce1a0999cc6ae8c1920fbe65eff5b7571cd497f5a6139cc081",
  "line_text": "int computeHitscanDamage(const WeaponDefinition& def, const std::string& bodyPart,",
  "path": "src/combat/weapon-execution.cpp",
  "purpose": "authoritative hitscan region eligibility and damage"
}

## Research finding (current_code)

### 2026-12-21T21:21:29.629Z — ffatest-impl

Finding: `finding-9599c68675b4` (observed)

Actor preset weapon overrides apply allowed_body_parts and per-weapon damage/cadence/ammo/head multiplier through the existing weapon registry overlay.

Data: {
  "call_chain": "serverResetActorPreset/actor preset -> ActorPresetWeapons::apply -> WeaponRegistry active definitions",
  "cause_status": "observed",
  "collected_utc": "2026-12-21T21:21:29.520Z",
  "commit": "6809fa4fc87ab7f18f75cea391ff07f54fb018ed",
  "dirty": false,
  "file_sha256": "63823d93bc65d3554acf172a49c23c2ef23a2ee3f16c984f9f9cb29c4b78bb20",
  "function": "applyOverride",
  "line": 124,
  "line_sha256": "020cdb13569d54ac914bcb87f6c32af246bf56178c8cb6054fad892f98888eb1",
  "line_text": "void applyOverride(WeaponDefinition& weapon,",
  "path": "src/combat/actor-preset-weapons.cpp",
  "purpose": "mode/actor preset weapon policy merge"
}

## Research finding (current_code)

### 2026-12-21T21:21:32.913Z — ffatest-impl

Finding: `finding-a1fe8540f428` (observed)

Local first person currently sets hideHead only; player-render skips only the head part, leaving other local body parts visible.

Data: {
  "call_chain": "render-player hideHead -> Player::render -> player-render part draw loop",
  "cause_status": "observed",
  "collected_utc": "2026-12-21T21:21:32.637Z",
  "commit": "6809fa4fc87ab7f18f75cea391ff07f54fb018ed",
  "dirty": false,
  "file_sha256": "9dcb199c1a6351a2c137535b87c2b2172b26eccae5010ac08b1573ee78214787",
  "function": "renderPlayers",
  "line": 822,
  "line_sha256": "41cd94416e251c99fd7e111a34d7686059da5972e7ef22b427c9ce5f3d27fba2",
  "line_text": "const bool hideHead = isLocal && !cam.thirdPerson;",
  "path": "src/render/render-player.cpp",
  "purpose": "local first-person body hiding policy"
}

## Research finding (current_code)

### 2026-12-21T21:21:36.532Z — ffatest-impl

Finding: `finding-4a680560def5` (observed)

player-render only skips the part named head when hideHead is set; full local-body hiding remains a missing/partial presentation capability.

Data: {
  "call_chain": "Player::renderCurrentPose -> hideHead skip only head part",
  "cause_status": "observed",
  "collected_utc": "2026-12-21T21:21:36.410Z",
  "commit": "6809fa4fc87ab7f18f75cea391ff07f54fb018ed",
  "dirty": false,
  "file_sha256": "6773c7eb210f6b9cc0925fb0bc34ccde4a2e565f6402baa862a24f578fc8965a",
  "function": "renderCurrentPose",
  "line": 652,
  "line_sha256": "c608b8b8ec72050c432600075ae71d4bc8b138acb0018d0c00a1278a12190baf",
  "line_text": "if (!moduleDrawPlan && hideHead && part.name == \"head\")",
  "path": "src/entities/player-render.cpp",
  "purpose": "part-level local first-person visibility"
}

## Research finding (missing_capability)

### 2026-12-21T21:21:40.388Z — ffatest-impl

Finding: `finding-fcf85a71683c` (observed)

Generic Luau creation mode registration/selection is missing; Play Local previously hardcoded sandbox. Implemented creation-owned working mode.json loading in the existing registry, but live Luau editing of mode.json/game rules is still partial.

## Research finding (missing_capability)

### 2026-12-21T21:21:43.374Z — ffatest-impl

Finding: `finding-7578e810ba5a` (observed)

Full local body hiding in forced first person is missing/partial: current render path hides only the head, not all local body parts. Equipment viewmodel/crosshair already exist natively.

## Research finding (missing_capability)

### 2026-12-21T21:21:46.227Z — ffatest-impl

Finding: `finding-3cae2de07935` (observed)

AWP charge accumulation/damage curve/reset, aim/crouch movement modifiers, crouch recoil 0.6 scaling, script-commanded NPC aim/attack and replicated scripted shot visual authoring are still missing or partial; current slice uses existing hitscan/FFA/weapon/actor-preset/movement owners.

## Research finding (missing_capability)

### 2026-12-21T21:21:48.805Z — ffatest-impl

Finding: `finding-b087d2fcb41d` (observed)

Per-creation live settings reload for mode/weapon policy is partial; script live reload and last-valid script retention exist at Luau host level, while mode.json/weapon preset changes require reload/restart in this slice.

## Research finding (hypothesis)

### 2026-12-21T21:21:51.766Z — ffatest-impl

Finding: `finding-0d5f6018fc15` (observed)

Creation-owned mode loading should make Play Local resolve mode ffatest and use native FFA lifecycle settings (20 kills, 5m, timeout stalemate, 5s intermission/results) without a hardcoded native ffatest mode file.

Data: {
  "claim_status": "hypothesized",
  "discriminating_check": "Create ffatest from template, run creator play_local ffatest, inspect server.policy.configure/gamemode.match.configured for mode=ffatest and journal phase transitions."
}

## Research finding (hypothesis)

### 2026-12-21T21:21:54.595Z — ffatest-impl

Finding: `finding-0f17503dc0c5` (observed)

Head-only scoring via actor preset allowed_body_parts=[head] should reject body hits with zero damage while allowing confirmed head hits to damage/eliminate and score through native FFA.

Data: {
  "claim_status": "hypothesized",
  "discriminating_check": "Run a pinned scripted shot test: body hit produces no health loss/score; head hit produces confirmed damage/kill and score increment; duplicate confirmation does not double score."
}

## Research finding (hypothesis)

### 2026-12-21T21:21:57.277Z — ffatest-impl

Finding: `finding-4859e4a023c1` (observed)

The Luau script spawning up to eight actors and assigning ffatest_sniper/ffatest_rifle loadouts should produce human-vs-NPC and NPC-vs-NPC activity under native NPC targeting.

Data: {
  "claim_status": "hypothesized",
  "discriminating_check": "Run with 1 human + 7 NPCs and with 8 NPCs; inspect luau.actor.spawn, luau.npc.loadout, npc.move-input.outcome, npc.target/attack and kill events."
}

## Research finding (alternative)

### 2026-12-21T21:22:00.639Z — ffatest-impl

Finding: `finding-b34dd3036f20` (observed)

Use creation-owned working mode.json plus existing native FFA/weapon/actor-preset/movement owners; reject a permanent hardcoded config/gamemodes/ffatest.json or a second mode lifecycle.

Data: {
  "chosen": "creation-owned mode.json loaded into existing GamemodeRegistry + template Luau policy + existing FFA/weapon/actor-preset owners",
  "dependencies": [
    "issue-1fde7fee00b1",
    "issue-676d43d88c5a"
  ],
  "ownership": "coordination/creation template + gamemode registry + server policy + weapon/actor preset + Luau script owners",
  "rejected": [
    "permanent hardcoded native ffatest mode config",
    "parallel Luau-only scoring/lifecycle that duplicates server authority"
  ],
  "risk": "medium: mode resolution/startup ordering and preset overlay interactions",
  "rollback": "remove template/mode loader/fallback and revert preset/weapon data; existing modes unchanged"
}

## Research finding (event)

### 2026-12-21T21:22:03.783Z — ffatest-impl

Finding: `finding-0a4d5b54fafc` (observed)

Native FFA/community match lifecycle should emit gamemode.match.configured, network.mode.start, phase/timer/score/winner/draw/results events for ffatest with mode=ffatest.

Data: {
  "collected_utc": "2026-12-21T21:22:03.649Z",
  "commit": "6809fa4fc87ab7f18f75cea391ff07f54fb018ed",
  "debug_control": "root dev-loop isolated run journals and structured scenario assertions",
  "dirty": true,
  "event_name": "gamemode.match.configured / network.mode.start / gamemode.match.*",
  "expected": "mode=ffatest, goal=20, time_limit=300, timeout outcome stalemate, intermission 5, results 5, phase transitions and winner/draw reason joined by match/duel id",
  "file_sha256": "3ddfa1fa61504b4f420a6cfc9ff87acdf63b18b9036e612016e17f7f3e925a4b",
  "function": "serverCommunityStartMatch",
  "line": 1456,
  "line_sha256": "85c0085de06fc63d4ad8fceebc8179f477fa1989a59ead0c76b65570644c5ba5",
  "line_text": "// started without needing the server console.",
  "path": "src/network/server-gamemode.cpp",
  "reuse": "existing gamemode/network events",
  "run_identity": "run_id, build_id, generation, server/client journal",
  "unexpected": "mode=sandbox fallback, wrong goal/time/outcome, duplicate score/results transition, score after results"
}

## Research finding (event)

### 2026-12-21T21:22:07.341Z — ffatest-impl

Finding: `finding-770bf0f7ed8e` (observed)

Luau script evidence should record actor.spawn/loadout/move-input and weapon grant/equip events, while shot/hit evidence reuses native server attack/damage/score events.

Data: {
  "collected_utc": "2026-12-21T21:22:07.217Z",
  "commit": "6809fa4fc87ab7f18f75cea391ff07f54fb018ed",
  "debug_control": "script log.warn and structured events in server journal",
  "dirty": true,
  "event_name": "luau.actor.spawn / luau.npc.loadout / luau.player.weapon_grant / server attack confirmed hit events",
  "expected": "8 actors spawned, loadouts ffatest_sniper/ffatest_rifle, human granted/equipped, confirmed head hit region=head with score, body hit damage=0/score=0",
  "file_sha256": "9cd5acbbe23a52e36d9e1407d38d305bb55f82c58e25ecf5ac32e34a2683e694",
  "function": "api_actor_spawn",
  "line": 2216,
  "line_sha256": "296440c7b227389a1b4db309584f358d52d1915abc20df0f11e0ab119c33218e",
  "line_text": "int api_actor_spawn(lua_State* L)",
  "path": "src/luau/luau-script-host.cpp",
  "reuse": "existing Luau/native events; missing observability: charge/recoil/aim-speed and replicated scripted shot visuals",
  "run_identity": "run_id, script hash, generation, tick",
  "unexpected": "missing actor spawn, unknown weapon/role rejection, body damage/score, duplicate kill score"
}

## Research finding (external_reference)

### 2026-12-21T21:22:10.531Z — ffatest-impl

Finding: `finding-03fad6721968` (observed)

No external reference is needed; the existing local repository owners and draft spec answer the capability questions.

Data: {
  "not_needed_reason": "Local engine/spec/source inspection is sufficient; no external dependency selected."
}

## Research finding (implementation)

### 2026-12-21T21:22:13.524Z — ffatest-impl

Finding: `finding-aac58d5963f0` (observed)

Implemented a first playable creation slice: creation-owned working mode.json loading, ffatest template/map/mode/script, ffatest actor preset and weapon presets, weapon set 34, movement preset, and Luau NPC roster/preset grants. Remaining work: full local-body hiding, AWP charge, aim/crouch/recoil policy, live mode policy edits, replicated scripted shot visuals, and runtime proof.

Data: {
  "dependencies": [
    "issue-1fde7fee00b1",
    "issue-676d43d88c5a"
  ],
  "owner": "gamemode/server-policy/creation-template/weapon/actor-preset/Luau script owners",
  "progress": "source slice implemented; awaiting build and runtime proof",
  "risk": "medium",
  "rollback": "revert new template/mode loader/fallback/preset data; preserve unrelated edits"
}

## Research finding (test)

### 2026-12-21T21:22:16.932Z — ffatest-impl

Finding: `finding-5ae62f0f450b` (observed)

Template creation and Play Local mode resolution should be checked with a pinned run: creator template ffatest ffatest, creator open/play_local, inspect world-project.template.applied, map-editor.playtest.started, server.policy.configure/gamemode.match.configured and phase/score events.

Data: {
  "affected_behavior": "creation discovery, Play Local, mode loading",
  "collected_utc": "2026-12-21T21:22:16.821Z",
  "commit": "6809fa4fc87ab7f18f75cea391ff07f54fb018ed",
  "dirty": true,
  "evidence_level": "runtime scenario with server/client journals and visible screenshot",
  "expected": "template creation writes map/mode/scripts and Play starts mode ffatest with expected FFA settings",
  "file_sha256": "6c733fceec5d055a47a49f2f747bce7fc61eeb1110b3bae80ebf4028da5055fa",
  "kind": "existing-pattern",
  "line": 27,
  "line_sha256": "541e4fa1fcf121b01b708e855cbc2ced0a48a49da628eb0f4a8f1b241baa9ffd",
  "line_text": "{\"id\": \"connect_rope\", \"command\": \"editor\", \"args\": [\"{\\\"request_id\\\":\\\"req-rope-1\\\",\\\"op\\\":\\\"world.connect\\\",\\\"capabilities\\\":[\\\"editor.world\\\"],\\\"id\\\":\\\"rope_20m\\\",\\\"from\\\":\\\"anchor_sphere\\\",\\\"to\\\":\\\"hanging_sphere\\\",\\\"length\\\":20,\\\"name\\\":\\\"20m Rope\\\"}\"], \"delay_ms_after\": 900},",
  "mutation_check": "remove mode.json and confirm Play falls back to sandbox (negative control)",
  "path": "devscripts/scenarios/creative_agent_bridge_v1.json"
}

## Research finding (test)

### 2026-12-21T21:22:21.260Z — ffatest-impl

Finding: `finding-d087aba9f2ee` (observed)

Head-only scoring test must compare a confirmed body hit (zero damage/score) with a confirmed head hit (damage/elimination/score) and a duplicate confirmation (no double score).

Data: {
  "affected_behavior": "head-only eligibility and score authority",
  "collected_utc": "2026-12-21T21:22:21.127Z",
  "commit": "6809fa4fc87ab7f18f75cea391ff07f54fb018ed",
  "dirty": false,
  "evidence_level": "pinned runtime journal plus headless unit check",
  "expected": "computeHitscanDamage returns 0 for body part with allowed_body_parts=head; head returns configured multiplier damage; server score increments once",
  "file_sha256": "d2b9abbcb5d2ab79ca56a1fbdad8ffeb085bf56a017956761e9db3e4264f7907",
  "function": "hitscanPartMultiplier",
  "kind": "new",
  "line": 188,
  "line_sha256": "906877cb9be800ce1a0999cc6ae8c1920fbe65eff5b7571cd497f5a6139cc081",
  "line_text": "int computeHitscanDamage(const WeaponDefinition& def, const std::string& bodyPart,",
  "mutation_check": "remove allowed_body_parts and assert body hit would damage/score (test detects regression)",
  "path": "src/combat/weapon-execution.cpp"
}

## Research finding (test)

### 2026-12-21T21:22:25.391Z — ffatest-impl

Finding: `finding-1f39128cc0cb` (observed)

Eight-actor/NPC participation test should run 1 human + 7 NPCs and 8 NPCs with Luau script, verifying actor.spawn, loadout, movement input, NPC targeting and at least one NPC-vs-NPC and human-vs-NPC interaction.

Data: {
  "affected_behavior": "Luau NPC participation and expanded test",
  "collected_utc": "2026-12-21T21:22:25.268Z",
  "commit": "6809fa4fc87ab7f18f75cea391ff07f54fb018ed",
  "dirty": true,
  "evidence_level": "pinned runtime journals; visible evidence for presentation",
  "expected": "actor count reaches 8, all NPCs have ffatest loadouts and behavior, movement inputs refresh, native targeting/kill events include both player and NPC targets",
  "file_sha256": "3e4247f38ae1872b6f8e0f7a347def6905218283a7c6ac05ce956bae5ec279cc",
  "kind": "new",
  "line": 1,
  "line_sha256": "baced65956f7091a4286ee1857ee389dfe98244ed677c9021633acd099746094",
  "line_text": "-- @bind world",
  "mutation_check": "lower actor_count to 1 and assert expanded actor count fails",
  "path": "config/world-projects/templates/ffatest/scripts/main.luau"
}

## Research check

### 2026-12-21T21:22:31.405Z — ffatest-impl

Checked 16 source finding(s): valid=16, stale=0, missing=0, moved=0.

## Research complete

### 2026-12-21T21:22:36.849Z — ffatest-impl

Summary: Mapped existing FFA/gamemode, creation template, weapon/actor-preset, hitscan authority, first-person rendering and Luau NPC owners; implemented creation-owned mode loading and ffatest template/script/presets; identified remaining generic gaps for full body hiding, charge/aim/recoil/live-policy/effects and runtime proof.

Structured findings: 30

## User context

### 2026-12-21T21:24:14.798Z — opencode

<!-- user-context:ctx-a60eb464c381 -->
Context: `ctx-a60eb464c381`
Source reference: `ses_d65825fedffetLNHaWiI2JjCCt:msg_29a7da0fc0018odYAfKjeE344H`

```text
You are a subagent spawned by another session.
You are a build-wait observer in C:\mimita-v9. Do NOT edit source, do NOT invoke a compiler/build.py, and do NOT start any build/dev-loop. Observe approved build request build-request-5a0835774b23 (agent ffatest-impl, issue issue-66dded389b23) until it reaches a terminal state (published/failed/rejected/superseded). Poll `python devscripts/dev-loop.py --status --json` and `python devscripts/agent-coord.py --agent ffatest-impl build list --json` at reasonable intervals (20-30s). Inspect `.dev/build-timings/` postmortem for the attempt and `build/game/current.json` / `ready.json`. Return concisely: request id, build attempt id, terminal status, published generation/DLL path/sha if success, wall seconds, first compile/codegen/link error quoted with file/line if failed, and postmortem path. No fixes.
```

## Agent suggestion

### 2026-12-21T21:28:35.470Z — ffatest-impl

Build attempt game-dll-20261221T212406697334Z-1e0f28 failed in 9.7s at codegen: config/hot-reload/packet-ledger.json stale after other agents' dirty source edits; compile/link not reached. Suggestion: regenerate packet ledger and retry approved build.

## Research finding (test)

### 2026-12-21T21:28:49.903Z — ffatest-impl

Finding: `finding-215468ac6407` (observed)

Eight-actor/NPC participation test should run 1 human + 7 NPCs and 8 NPCs with Luau script, verifying actor.spawn, loadout, movement input, NPC targeting and at least one NPC-vs-NPC and human-vs-NPC interaction.

Data: {
  "affected_behavior": "Luau NPC participation and expanded test",
  "collected_utc": "2026-12-21T21:28:49.796Z",
  "commit": "6809fa4fc87ab7f18f75cea391ff07f54fb018ed",
  "dirty": true,
  "evidence_level": "pinned runtime journals; visible evidence for presentation",
  "expected": "actor count reaches 8, all NPCs have ffatest loadouts and behavior, movement inputs refresh, native targeting/kill events include both player and NPC targets",
  "file_sha256": "61ebb6ae42e1c5b93b5269b064f5ab82465bb5d0ab0cb7a220e58b6c1c095b12",
  "kind": "new",
  "line": 1,
  "line_sha256": "baced65956f7091a4286ee1857ee389dfe98244ed677c9021633acd099746094",
  "line_text": "-- @bind world",
  "mutation_check": "lower actor_count to 1 and assert expanded actor count fails",
  "path": "config/world-projects/templates/ffatest/scripts/main.luau"
}

## Research check

### 2026-12-21T21:28:55.943Z — ffatest-impl

Checked 17 source finding(s): valid=16, stale=1, missing=0, moved=0.

- finding-1f39128cc0cb stale: config/world-projects/templates/ffatest/scripts/main.luau:1 — recorded file hash differs from current checkout

## Research check

### 2026-12-21T21:29:07.832Z — ffatest-impl

Checked 17 source finding(s): valid=16, stale=1, missing=0, moved=0.

- finding-1f39128cc0cb stale: config/world-projects/templates/ffatest/scripts/main.luau:1 — recorded file hash differs from current checkout

## Attempt

### 2026-12-21T21:29:56.325Z — ffatest-impl

Source: build (build-request-0e8a2fdb224c:requested)
Hypothesis: Retry playable ffatest creation after packet-ledger regeneration
Result: unknown
Files: src/gamemode/gamemode.h, src/gamemode/gamemode.cpp, src/network/server.cpp, src/game/server-policy-module.cpp, src/network/server-gamemode.cpp, src/mapeditor/map-editor-commands.cpp, config/weaponsets.json, config/weapons/ffatest_sniper/config.json, config/weapons/ffatest_rifle/config.json, config/actor-presets/ffatest.json, config/movement/movement-ffatest.json, config/world-projects/templates/ffatest, config/hot-reload/packet-ledger.json, src/host/generated/packet-registry-v1.h
Build: build-request-0e8a2fdb224c generation=0
Run: 
Next: wait for build approval and publish

## Research check

### 2026-12-21T21:29:57.798Z — ffatest-impl

Checked 16 source finding(s): valid=16, stale=0, missing=0, moved=0.

## User context

### 2026-12-21T21:30:16.028Z — opencode

<!-- user-context:ctx-718b06f18f26 -->
Context: `ctx-718b06f18f26`
Source reference: `ses_d657cdc5fffemFc706KvdGhZSm:msg_29a832476001MleySMXEC2uwh8`

```text
You are a subagent spawned by another session.
You are a build-wait observer in C:\mimita-v9. Do NOT edit source, do NOT invoke a compiler/build.py, and do NOT start any build/dev-loop. Observe approved build request build-request-0e8a2fdb224c (agent ffatest-impl, issue issue-66dded389b23) until it reaches a terminal state (published/failed/rejected/superseded). Poll `python devscripts/dev-loop.py --status --json` and `python devscripts/agent-coord.py --agent ffatest-impl build list --json` at reasonable intervals (20-30s). Inspect `.dev/build-timings/` postmortem for the attempt and `build/game/current.json` / `ready.json`. Return concisely: request id, build attempt id, terminal status, published generation/DLL path/sha if success, wall seconds, first compile/codegen/link error quoted with file/line if failed, and postmortem path. No fixes.
```

## Attempt

### 2026-12-21T22:05:34.137Z — ffatest-impl

Source: build (build-request-cfd12471762f:requested)
Hypothesis: Fix creation-owned ffatest mode loading and generic free_for_all lifecycle routing for runtime proof
Result: unknown
Files: src/gamemode/gamemode.cpp, src/network/server.cpp, src/game/server-policy-module.cpp, src/network/server-gamemode.cpp, config/world-projects/templates/ffatest/mode.json, config/world-projects/templates/ffatest/scripts/main.luau, config/hot-reload/packet-ledger.json, src/host/generated/packet-registry-v1.h
Build: build-request-cfd12471762f generation=0
Run: 
Next: wait for build approval and publish

## User context

### 2026-12-21T22:05:47.147Z — opencode

<!-- user-context:ctx-bed5fe6bf34a -->
Context: `ctx-bed5fe6bf34a`
Source reference: `ses_d655c56cbffejk3Cns2fgmsdkL:msg_29aa3a9d7002d7ph0l6CJfgnEg`

```text
You are a subagent spawned by another session.
You are a build-wait observer in C:\mimita-v9. Do NOT edit source, do NOT invoke a compiler/build.py, and do NOT start any build/dev-loop. Observe approved build request build-request-cfd12471762f (agent ffatest-impl, issue issue-66dded389b23) until it reaches a terminal state (published/failed/rejected/superseded). Poll `python devscripts/dev-loop.py --status --json` and `python devscripts/agent-coord.py --agent ffatest-impl build list --json` at reasonable intervals (20-30s). Inspect `.dev/build-timings/` postmortem for the attempt and `build/game/current.json` / `ready.json`. Return concisely: request id, build attempt id, terminal status, published generation/DLL path/sha if success, wall seconds, first compile/codegen/link error quoted with file/line if failed, and postmortem path. No fixes.
```

## Attempt

### 2026-12-21T22:09:27.030Z — ffatest-impl

Source: build (build-request-b5b040c3c254:requested)
Hypothesis: Resolve creation mode id in hot map editor Play Test for pinned EXE
Result: unknown
Files: src/mapeditor/map-editor.cpp, src/network/server.cpp, config/hot-reload/packet-ledger.json, src/host/generated/packet-registry-v1.h
Build: build-request-b5b040c3c254 generation=0
Run: 
Next: wait for build approval and publish

## User context

### 2026-12-21T22:09:39.082Z — opencode

<!-- user-context:ctx-e6ce57800274 -->
Context: `ctx-e6ce57800274`
Source reference: `ses_d6558cc6fffeZxHwx8kt3bae8c:msg_29aa734080023tgfIayMH3WJX6`

```text
You are a subagent spawned by another session.
You are a build-wait observer in C:\mimita-v9. Do NOT edit source, do NOT invoke a compiler/build.py, and do NOT start any build/dev-loop. Observe approved build request build-request-b5b040c3c254 (agent ffatest-impl, issue issue-66dded389b23) until it reaches a terminal state (published/failed/rejected/superseded). Poll `python devscripts/dev-loop.py --status --json` and `python devscripts/agent-coord.py --agent ffatest-impl build list --json` at reasonable intervals (15-25s). Inspect `.dev/build-timings/` postmortem for the attempt and `build/game/current.json` / `ready.json`. Return concisely: request id, build attempt id, terminal status, published generation/DLL path/sha if success, wall seconds, first compile/codegen/link error quoted with file/line if failed, and postmortem path. No fixes.
```

## Attempt

### 2026-12-21T22:13:19.514Z — ffatest-impl

Source: build (build-request-77384b3eb576:requested)
Hypothesis: Use exact community mode lookup for creation-owned ffatest mode resolution
Result: unknown
Files: src/network/server-gamemode.cpp, src/game/server-policy-module.cpp, config/hot-reload/packet-ledger.json, src/host/generated/packet-registry-v1.h
Build: build-request-77384b3eb576 generation=0
Run: 
Next: wait for build approval and publish

## User context

### 2026-12-21T22:13:31.411Z — opencode

<!-- user-context:ctx-a13eeb73e9cf -->
Context: `ctx-a13eeb73e9cf`
Source reference: `ses_d655540d0ffe535RUXzVJsm59y:msg_29aaabfa2002EIPQ07Yso2yYo3`

```text
You are a subagent spawned by another session.
You are a build-wait observer in C:\mimita-v9. Do NOT edit source, do NOT invoke a compiler/build.py, and do NOT start any build/dev-loop. Observe approved build request build-request-77384b3eb576 (agent ffatest-impl, issue issue-66dded389b23) until it reaches a terminal state (published/failed/rejected/superseded). Poll `python devscripts/dev-loop.py --status --json` and `python devscripts/agent-coord.py --agent ffatest-impl build list --json` at reasonable intervals (15-25s). Inspect `.dev/build-timings/` postmortem for the attempt and `build/game/current.json` / `ready.json`. Return concisely: request id, build attempt id, terminal status, published generation/DLL path/sha if success, wall seconds, first compile/codegen/link error quoted with file/line if failed, and postmortem path. No fixes.
```

## Attempt

### 2026-12-21T22:16:28.930Z — ffatest-impl

Source: build (build-request-9137e115bb29:requested)
Hypothesis: Retry exact community mode lookup build for ffatest
Result: unknown
Files: src/network/server-gamemode.cpp, src/game/server-policy-module.cpp, config/hot-reload/packet-ledger.json, src/host/generated/packet-registry-v1.h
Build: build-request-9137e115bb29 generation=0
Run: 
Next: wait for build approval and publish

## User context

### 2026-12-21T22:16:40.218Z — opencode

<!-- user-context:ctx-98dc571b6a2b -->
Context: `ctx-98dc571b6a2b`
Source reference: `ses_d65525fcfffegsz648zUE5aKpo:msg_29aada0c4001Z7Q2L3qLAUvVkt`

```text
You are a subagent spawned by another session.
You are a build-wait observer in C:\mimita-v9. Do NOT edit source, do NOT invoke a compiler/build.py, and do NOT start any build/dev-loop. Observe approved build request build-request-9137e115bb29 (agent ffatest-impl, issue issue-66dded389b23) until it reaches a terminal state (published/failed/rejected/superseded). Poll `python devscripts/dev-loop.py --status --json` and `python devscripts/agent-coord.py --agent ffatest-impl build list --json` at reasonable intervals (15-25s). Inspect `.dev/build-timings/` postmortem for the attempt and `build/game/current.json` / `ready.json`. Return concisely: request id, build attempt id, terminal status, published generation/DLL path/sha if success, wall seconds, first compile/codegen/link error quoted with file/line if failed, and postmortem path. No fixes.
```

## Attempt

### 2026-12-21T22:21:07.094Z — ffatest-impl

Source: build (build-request-c9f7630e2185:requested)
Hypothesis: Disable creation-mode map rotation and enable first-person hide in ffatest mode JSON
Result: unknown
Files: src/network/server-gamemode.cpp, config/world-projects/templates/ffatest/mode.json, config/hot-reload/packet-ledger.json, src/host/generated/packet-registry-v1.h
Build: build-request-c9f7630e2185 generation=0
Run: 
Next: wait for build approval and publish

## User context

### 2026-12-21T22:21:18.571Z — opencode

<!-- user-context:ctx-cac4ede52268 -->
Context: `ctx-cac4ede52268`
Source reference: `ses_d654e2019ffe6a2SaD6dWSttqM:msg_29ab1e05a001H4FWF6YtMr5Qvp`

```text
You are a subagent spawned by another session.
You are a build-wait observer in C:\mimita-v9. Do NOT edit source, do NOT invoke a compiler/build.py, and do NOT start any build/dev-loop. Observe approved build request build-request-c9f7630e2185 (agent ffatest-impl, issue issue-66dded389b23) until it reaches a terminal state (published/failed/rejected/superseded). Poll `python devscripts/dev-loop.py --status --json` and `python devscripts/agent-coord.py --agent ffatest-impl build list --json` at reasonable intervals (15-25s). Inspect `.dev/build-timings/` postmortem for the attempt and `build/game/current.json` / `ready.json`. Return concisely: request id, build attempt id, terminal status, published generation/DLL path/sha if success, wall seconds, first compile/codegen/link error quoted with file/line if failed, and postmortem path. No fixes.
```

## Attempt

### 2026-12-21T22:31:36.678Z — ffatest-impl

Source: build (build-request-7f7a484bae9c:requested)
Hypothesis: Suppress spawn launch impulse in creation-owned free_for_all mode
Result: unknown
Files: src/network/server-gamemode.cpp, src/network/server-players.cpp, src/network/actor-lifecycle.cpp, config/hot-reload/packet-ledger.json, src/host/generated/packet-registry-v1.h
Build: build-request-7f7a484bae9c generation=0
Run: 
Next: wait for build approval and publish

## User context

### 2026-12-21T22:31:49.543Z — opencode

<!-- user-context:ctx-b547d2481144 -->
Context: `ctx-b547d2481144`
Source reference: `ses_d65447f66ffeer0KytN9Ni2gLh:msg_29abb811200225xFaS2mYmAwOI`

```text
You are a subagent spawned by another session.
You are a build-wait observer in C:\mimita-v9. Do NOT edit source, do NOT invoke a compiler/build.py, and do NOT start any build/dev-loop. Observe approved build request build-request-7f7a484bae9c (agent ffatest-impl, issue issue-66dded389b23) until it reaches a terminal state (published/failed/rejected/superseded). Poll `python devscripts/dev-loop.py --status --json` and `python devscripts/agent-coord.py --agent ffatest-impl build list --json` at reasonable intervals (15-25s). Inspect `.dev/build-timings/` postmortem for the attempt and `build/game/current.json` / `ready.json`. Return concisely: request id, build attempt id, terminal status, published generation/DLL path/sha if success, wall seconds, first compile/codegen/link error quoted with file/line if failed, and postmortem path. No fixes.
```

## Research check

### 2026-12-21T22:33:11.343Z — ffatest-impl

Checked 16 source finding(s): valid=11, stale=5, missing=0, moved=0.

- finding-03205c1261e5 stale: src/mapeditor/map-editor.cpp:8902 — recorded file hash differs from current checkout
- finding-77253b6962ff stale: src/game/server-policy-module.cpp:120 — recorded file hash differs from current checkout
- finding-7f441a443cb7 stale: src/network/server-gamemode.cpp:1384 — recorded file hash differs from current checkout
- finding-0a4d5b54fafc stale: src/network/server-gamemode.cpp:1456 — recorded file hash differs from current checkout
- finding-215468ac6407 stale: config/world-projects/templates/ffatest/scripts/main.luau:1 — recorded file hash differs from current checkout

## Attempt

### 2026-12-21T22:44:01.158Z — ffatest-impl

Source: build (build-request-455811027398:requested)
Hypothesis: ffatest head-only combat proof: custom JSON hitscan weapons now route through generic AttackRequest family and server rejects disallowed body-part claims
Result: unknown
Files: src/network/network-weapons.cpp, src/network/server-attack.cpp
Build: build-request-455811027398 generation=0
Run: 
Next: wait for build approval and publish

## User context

### 2026-12-21T22:44:11.560Z — opencode

<!-- user-context:ctx-52852fba1f3f -->
Context: `ctx-52852fba1f3f`
Source reference: `ses_d65392c96ffeKrdFWSHjfvvnCA:msg_29ac6d3d0002rbx53gcO6cbSUl`

```text
You are a subagent spawned by another session.
You are a build-wait observer in C:\mimita-v9. Do NOT edit source, do NOT invoke a compiler/build.py, and do NOT start any build/dev-loop. Observe approved build request build-request-455811027398 (agent ffatest-impl, issue issue-66dded389b23) until it reaches a terminal state (published/failed/rejected/superseded). Poll `python devscripts/dev-loop.py --status --json` and `python devscripts/agent-coord.py --agent ffatest-impl build list --json` at reasonable intervals (15-25s) using PowerShell commands; filter output to keep it small. Inspect `.dev/build-timings/` postmortem for the attempt and `build/game/current.json` / `ready.json`. Return concisely: request id, build attempt id, terminal status, published generation/DLL path/sha if success, wall seconds, first compile/codegen/link error quoted with file/line if failed, and postmortem path. No fixes.
```

## Attempt

### 2026-12-21T22:50:05.470Z — ffatest-impl

Source: build (build-request-2e3fce87a794:requested)
Hypothesis: ffatest head-only combat proof: add mode-scoped camera/head hitscan origin and crosshair aim for ffatest
Result: unknown
Files: src/config/gameplay-config.h, src/config/gameplay-config.cpp, src/gamemode/gamemode.h, src/gamemode/gamemode.cpp, src/gamemode/gamemode-runtime-resolver.cpp, src/network/community-match-client.cpp, src/combat/weapon-fire-hit.cpp, src/terminal/weapon-commands.cpp, config/world-projects/templates/ffatest/mode.json
Build: build-request-2e3fce87a794 generation=0
Run: 
Next: wait for build approval and publish

## User context

### 2026-12-21T22:50:16.304Z — opencode

<!-- user-context:ctx-bdf02eecec5e -->
Context: `ctx-bdf02eecec5e`
Source reference: `ses_d65339c57ffeTWtCEGgmFHVN68:msg_29acc6450001Cj4nK8DWR7T8pZ`

```text
You are a subagent spawned by another session.
You are a build-wait observer in C:\mimita-v9. Do NOT edit source, do NOT invoke a compiler/build.py, and do NOT start any build/dev-loop. Observe approved build request build-request-2e3fce87a794 (agent ffatest-impl, issue issue-66dded389b23) until it reaches a terminal state (published/failed/rejected/superseded). Poll `python devscripts/dev-loop.py --status --json` and `python devscripts/agent-coord.py --agent ffatest-impl build list --json` at reasonable intervals (15-25s) using PowerShell commands; filter output to keep it small. Inspect `.dev/build-timings/` postmortem for the attempt and `build/game/current.json` / `ready.json`. Return concisely: request id, build attempt id, terminal status, published generation/DLL path/sha if success, wall seconds, first compile/codegen/link error quoted with file/line if failed, and postmortem path. No fixes.
```

## Attempt

### 2026-12-21T23:03:31.776Z — ffatest-impl

Source: build (build-request-b24523b108a7:requested)
Hypothesis: ffatest head-only combat proof diagnostics: expose claimed body part/damage/allowed parts and server claim decisions
Result: unknown
Files: src/terminal/weapon-commands.cpp, src/network/server-attack.cpp
Build: build-request-b24523b108a7 generation=0
Run: 
Next: wait for build approval and publish

## User context

### 2026-12-21T23:03:42.236Z — opencode

<!-- user-context:ctx-40b798b60044 -->
Context: `ctx-40b798b60044`
Source reference: `ses_d65274fe7ffek6Tcdnz4Vfroae:msg_29ad8b095001Lcp3m4GTqY46rv`

```text
You are a subagent spawned by another session.
You are a build-wait observer in C:\mimita-v9. Do NOT edit source, do NOT invoke a compiler/build.py, and do NOT start any build/dev-loop. Observe approved build request build-request-b24523b108a7 (agent ffatest-impl, issue issue-66dded389b23) until it reaches a terminal state (published/failed/rejected/superseded). Poll `python devscripts/dev-loop.py --status --json` and `python devscripts/agent-coord.py --agent ffatest-impl build list --json` at reasonable intervals (15-25s) using PowerShell commands; filter output to keep it small. Inspect `.dev/build-timings/` postmortem for the attempt and `build/game/current.json` / `ready.json`. Return concisely: request id, build attempt id, terminal status, published generation/DLL path/sha if success, wall seconds, first compile/codegen/link error quoted with file/line if failed, and postmortem path. No fixes.
```

## Attempt

### 2026-12-21T23:08:18.922Z — ffatest-impl

Source: build (build-request-0e957676943a:requested)
Hypothesis: ffatest headshot proof: remote NPC part-box diagnostic to identify actual head hit volume
Result: unknown
Files: src/combat/weapon-fire-damage.cpp
Build: build-request-0e957676943a generation=0
Run: 
Next: wait for build approval and publish

## User context

### 2026-12-21T23:08:29.359Z — opencode

<!-- user-context:ctx-c0b03282381b -->
Context: `ctx-c0b03282381b`
Source reference: `ses_d6522ee83ffetgYUTs6DUyi94U:msg_29add1201001zU3Wmj5sLFnqCv`

```text
You are a subagent spawned by another session.
You are a build-wait observer in C:\mimita-v9. Do NOT edit source, do NOT invoke a compiler/build.py, and do NOT start any build/dev-loop. Observe approved build request build-request-0e957676943a (agent ffatest-impl, issue issue-66dded389b23) until it reaches a terminal state (published/failed/rejected/superseded). Poll `python devscripts/dev-loop.py --status --json` and `python devscripts/agent-coord.py --agent ffatest-impl build list --json` at reasonable intervals (15-25s) using PowerShell commands; filter output to keep it small. Inspect `.dev/build-timings/` postmortem for the attempt and `build/game/current.json` / `ready.json`. Return concisely: request id, build attempt id, terminal status, published generation/DLL path/sha if success, wall seconds, first compile/codegen/link error quoted with file/line if failed, and postmortem path. No fixes.
```

## Attempt

### 2026-12-21T23:12:19.513Z — ffatest-impl

Source: build (build-request-96d1cbe42ae8:requested)
Hypothesis: ffatest head-only combat proof: accepted claim updates authoritative actor part to head; zero-damage shots no longer send legacy 1-damage claims
Result: unknown
Files: src/network/server-attack.cpp, src/terminal/weapon-commands.cpp, src/combat/weapon-fire-damage.cpp
Build: build-request-96d1cbe42ae8 generation=0
Run: 
Next: wait for build approval and publish

## User context

### 2026-12-21T23:12:30.723Z — opencode

<!-- user-context:ctx-abd890066309 -->
Context: `ctx-abd890066309`
Source reference: `ses_d651f3fc2ffewOSqck3rtvqUcx:msg_29ae0c0b5002PoYWQrsIV8Kg1u`

```text
You are a subagent spawned by another session.
You are a build-wait observer in C:\mimita-v9. Do NOT edit source, do NOT invoke a compiler/build.py, and do NOT start any build/dev-loop. Observe approved build request build-request-96d1cbe42ae8 (agent ffatest-impl, issue issue-66dded389b23) until it reaches a terminal state (published/failed/rejected/superseded). Poll `python devscripts/dev-loop.py --status --json` and `python devscripts/agent-coord.py --agent ffatest-impl build list --json` at reasonable intervals (15-25s) using PowerShell commands; filter output to keep it small. Inspect `.dev/build-timings/` postmortem for the attempt and `build/game/current.json` / `ready.json`. Return concisely: request id, build attempt id, terminal status, published generation/DLL path/sha if success, wall seconds, first compile/codegen/link error quoted with file/line if failed, and postmortem path. No fixes.
```

## Attempt

### 2026-12-21T23:15:14.044Z — ffatest-impl

Source: build (build-request-bf1457cb2f8b:requested)
Hypothesis: ffatest combat proof: populate remote NPC hit result damage for correct legacy claim target/primary damage
Result: unknown
Files: src/combat/weapon-fire-damage.cpp
Build: build-request-bf1457cb2f8b generation=0
Run: 
Next: wait for build approval and publish

## User context

### 2026-12-21T23:15:25.488Z — opencode

<!-- user-context:ctx-f44fdc3e3662 -->
Context: `ctx-f44fdc3e3662`
Source reference: `ses_d651c9505ffefp8uZ1qPjbUD5L:msg_29ae36b7d002fXAyM7GLkfQUcJ`

```text
You are a subagent spawned by another session.
You are a build-wait observer in C:\mimita-v9. Do NOT edit source, do NOT invoke a compiler/build.py, and do NOT start any build/dev-loop. Observe approved build request build-request-bf1457cb2f8b (agent ffatest-impl, issue issue-66dded389b23) until it reaches a terminal state (published/failed/rejected/superseded). Poll `python devscripts/dev-loop.py --status --json` and `python devscripts/agent-coord.py --agent ffatest-impl build list --json` at reasonable intervals (15-25s) using PowerShell commands; filter output to keep it small. Inspect `.dev/build-timings/` postmortem for the attempt and `build/game/current.json` / `ready.json`. Return concisely: request id, build attempt id, terminal status, published generation/DLL path/sha if success, wall seconds, first compile/codegen/link error quoted with file/line if failed, and postmortem path. No fixes.
```

## Research finding (current_code)

### 2026-12-21T23:22:59.687Z — ffatest-impl

Finding: `finding-81de0ccf41a3` (observed)

MapEditor::playTest resolves the creation-owned working mode.json id into the listen-server launch settings; resident startListenServer does not parse mode.json, so mode selection is resolved in the hot Play Test path before crossing the boundary.

Data: {
  "call_chain": "My Creations/creator play_local -> MapEditor::playTest -> creationModeIdForWorkingMap -> startListenServer(settings.gameMode)",
  "cause_status": "observed",
  "collected_utc": "2026-12-21T23:22:59.371Z",
  "commit": "6809fa4fc87ab7f18f75cea391ff07f54fb018ed",
  "dirty": true,
  "file_sha256": "dfc7bf1eb5fbb9eda55393919195597b20feb7a174f180a198b052c770a5f9e2",
  "function": "MapEditor::playTest",
  "line": 8970,
  "line_sha256": "f7bdc7c1ff4926c3047eb7f4aadf12b8eca6a2488070e6be4259511946ef7d34",
  "line_text": "settings.gameMode = creationModeIdForWorkingMap(working, \"sandbox\");",
  "path": "src/mapeditor/map-editor.cpp",
  "purpose": "local Play Test/Play Local launch path"
}

## Research finding (current_code)

### 2026-12-21T23:23:01.758Z — ffatest-impl

Finding: `finding-afb4d64ba1a7` (observed)

Server policy startup scans sibling mode.json candidates beside the startup map path and working map path, loads the creation-owned mode into GamemodeRegistry, and emits gamemode.creation-mode.loaded or invalid.

Data: {
  "call_chain": "startListenServer -> HostRuntime::serverPolicyStartup -> GamemodeRegistry::loadCreationModeFile",
  "cause_status": "observed",
  "collected_utc": "2026-12-21T23:22:59.371Z",
  "commit": "6809fa4fc87ab7f18f75cea391ff07f54fb018ed",
  "dirty": true,
  "file_sha256": "5c222abdae0433e859c63678bef4c8eea3532c2095e266b2bad3f3729443a828",
  "function": "serverPolicyStartup",
  "line": 164,
  "line_sha256": "f92e8ea8c4ed247c5e3a8b3d3b86da19ca8949f4274afedea47c1c051ebec34d",
  "line_text": "GamemodeRegistry::instance().loadCreationModeFile(",
  "path": "src/game/server-policy-module.cpp",
  "purpose": "game-generation mode/config startup"
}

## Research finding (current_code)

### 2026-12-21T23:23:03.912Z — ffatest-impl

Finding: `finding-a96f17d6cc9d` (observed)

serverCommunityStartMatch requires an exact CommunityServerConfig mode match and falls back to a creation-owned mode id present in GamemodeRegistry; the UI fallback modeById result is rejected when it does not exactly match the requested id.

Data: {
  "call_chain": "serverPolicyConfigure -> serverCommunitySetMode -> serverCommunityStartMatch -> exact CommunityServerConfig match / GamemodeRegistry::has",
  "cause_status": "observed",
  "collected_utc": "2026-12-21T23:22:59.371Z",
  "commit": "6809fa4fc87ab7f18f75cea391ff07f54fb018ed",
  "dirty": true,
  "file_sha256": "85b0539686e55bf9753f299ae977223d176d4c4882eebb0f1499468cf10ab47b",
  "function": "serverCommunityStartMatch",
  "line": 1400,
  "line_sha256": "853eac075cf2891ef3689f6baf54e5fe14c097aa0ca42e44c013cf231aa2106f",
  "line_text": "void serverCommunityStartMatch(bool skipIntermission, const std::string& requestedMode)",
  "path": "src/network/server-gamemode.cpp",
  "purpose": "resolve mode/gamemode id and start match"
}

## Research finding (event)

### 2026-12-21T23:23:06.040Z — ffatest-impl

Finding: `finding-22e5662d10ac` (observed)

Native FFA/community match lifecycle emits gamemode.match.configured, network.mode.start, match.countdown.start/complete, gamemode.time_limit.start, kill.reward, gamemode.match.stalemate and results/repeat phase transitions for creation mode ffatest; verified on run 20261221_231746 and lifecycle runs 20261221_232008/20261221_232050.

Data: {
  "collected_utc": "2026-12-21T23:22:59.371Z",
  "commit": "6809fa4fc87ab7f18f75cea391ff07f54fb018ed",
  "debug_control": "root dev-loop isolated run journals and structured scenario assertions",
  "dirty": true,
  "event_name": "gamemode.match.configured / network.mode.start / match.countdown.start / match.countdown.complete / gamemode.time_limit.start / gamemode.match.stalemate",
  "expected": "mode=ffatest, goal=20, time_limit=300, timeout outcome stalemate, intermission 5, results 5, phase transitions and winner/draw reason joined by match/duel id",
  "file_sha256": "85b0539686e55bf9753f299ae977223d176d4c4882eebb0f1499468cf10ab47b",
  "function": "serverCommunityStartMatch",
  "line": 1485,
  "line_sha256": "e940a0163b9b53f302b6a4af93eb1f58ab1ed782d25bc9fab0a179dc7f4345f3",
  "line_text": "\"gamemode.match.configured\", resolvedGamemodeId,",
  "path": "src/network/server-gamemode.cpp",
  "reuse": "existing gamemode/network events",
  "run_identity": "run_id, build_id, generation, server/client journal",
  "unexpected": "mode=sandbox fallback, wrong goal/time/outcome, duplicate score/results transition, score after results"
}

## Research finding (test)

### 2026-12-21T23:23:08.061Z — ffatest-impl

Finding: `finding-2cafeaced8e1` (observed)

Eight-actor/NPC participation test now has runtime evidence on generation 1459 run 20261221_231746: template ffatest spawns 7 Luau NPCs plus the human (8 actors), grants both weapon presets with zero rejections, refreshes movement inputs, and selects allowed avatars; combat and lifecycle runs prove human-vs-NPC head kill, win/repeat and timeout draw/repeat.

Data: {
  "affected_behavior": "Luau NPC participation and expanded test",
  "collected_utc": "2026-12-21T23:22:59.371Z",
  "commit": "6809fa4fc87ab7f18f75cea391ff07f54fb018ed",
  "dirty": true,
  "evidence_level": "pinned runtime journals; visible screenshots",
  "expected": "actor count reaches 8, all NPCs have ffatest loadouts and behavior, movement inputs refresh, native targeting/kill events include both player and NPC targets",
  "file_sha256": "e5fb74b066e82a27ec7c5196598e37addce3487e8d9e5eb2f84c5ea905568424",
  "kind": "new",
  "line": 1,
  "line_sha256": "baced65956f7091a4286ee1857ee389dfe98244ed677c9021633acd099746094",
  "line_text": "-- @bind world",
  "mutation_check": "lower actor_count to 1 and assert expanded actor count fails",
  "path": "config/world-projects/templates/ffatest/scripts/main.luau"
}

## Attempt

### 2026-12-21T23:23:43.286Z — ffatest-impl

Source: regression (ffatest-regression-gen1459)
Hypothesis: ffatest scenario suite passes on generation 1459 after shared hitscan claim/origin fixes: creation/mode/NPC/phases, torso rejection + head kill, win/results/repeat, timeout draw/repeat
Result: pass
Files: src/network/network-weapons.cpp, src/network/server-attack.cpp, src/config/gameplay-config.h, src/config/gameplay-config.cpp, src/gamemode/gamemode.h, src/gamemode/gamemode.cpp, src/gamemode/gamemode-runtime-resolver.cpp, src/network/community-match-client.cpp, src/combat/weapon-fire-hit.cpp, src/combat/weapon-fire-damage.cpp, src/terminal/weapon-commands.cpp, config/world-projects/templates/ffatest/mode.json, config/gamemodes/masterlist/gamemode-masterlist.json
Build: build-request-bf1457cb2f8b generation=1459
Run: 20261221_231704
Evidence: logs/2026-12-21/20261221_231704/scenario-results/ffatest_combat_v1-scenario-ffatest_combat_v1-3393829e.json
Next: record Gate 1 technical review and leave Gate 2 human visual acceptance pending
Lesson: ffatest needs mode-scoped camera-origin crosshair hitscan; shared hitscan claim validation must classify claimed body part from the target boxes and zero-damage shots must not emit 1-damage legacy claims

## Research finding (implementation)

### 2026-12-21T23:24:19.555Z — ffatest-impl

Finding: `finding-5559eede88cd` (observed)

Implemented and runtime-proved the first playable ffatest slice on generation 1459: creation-owned working mode.json loading (ffatest id, crosshair aim with camera/head origin), generic win_condition free_for_all lifecycle, 8 actors (1 human + 7 Luau NPCs) with allowed abusiveboy/abusivegirl3 avatars, weapon set 38 (ffatest_sniper/ffatest_rifle), head-only damage via damage_policy.allowed_body_parts=[head], authoritative hitscan claim classification, zero-damage shot claim gating, and FFA win/results/repeat plus timeout-stalemate/repeat proof. Remaining gaps are explicit in the spec and Gate 2 human visual review is pending.

Data: {
  "collected_utc": "2026-12-21T23:24:19.328Z",
  "dependencies": [
    "issue-1fde7fee00b1",
    "issue-676d43d88c5a"
  ],
  "owner": "gamemode/server-policy/creation-template/weapon/actor-preset/Luau/claim owners",
  "progress": "playable creation slice implemented and runtime-proved on generation 1459; Gate 2 pending",
  "remaining_gaps": [
    "full local body hiding in first person",
    "camera-attached equipment viewmodel presentation",
    "AWP charge curve",
    "aim/crouch speed modifiers and crouch recoil scaling",
    "script-commanded NPC aim/attack",
    "replicated scripted shot visuals",
    "live mode/weapon policy reload",
    "rifle cadence decision",
    "avatar-pair hit volume normalization",
    "native FFA simultaneous/disconnect/respawn policy decisions",
    "Gate 2 human visual review"
  ],
  "risk": "medium",
  "rollback": "revert creation-mode loader/template/preset data and generic aim.origin/claim fixes; preserve unrelated edits"
}

## Research finding (technical_review)

### 2026-12-21T23:24:21.880Z — ffatest-impl

Finding: `finding-cea9fd00451d` (pass)

Gate 1 technical review: pass for the scoped generation-1459 slice. Evidence: four verified integration runs (ffatest_v1 18/18, combat 9/9, win lifecycle 7/7, timeout lifecycle 5/5) with pinned journals, DLL SHA-256 and screenshots. Coverage: creation/mode load, 8 actors/7 Luau NPCs, phases, camera-origin aim, torso rejection, head-only damage/kill, win/results/repeat and timeout stalemate/results/repeat. Duplication: reused GamemodeRegistry, win_condition free_for_all, ActorPresetWeapons allowed_body_parts, shared AttackRequest/hitscan authority; added only generic aim.origin policy and claim classification/gating fixes. Regressions: shared muzzle-origin default preserved; ffatest regression suite passed; unrelated mode suites were not run. Efficiency: incremental builds 22-32s, one 349s build due to gamemode.h 57-source header fanout; diagnostics removed from hot paths. Residual gaps are listed in the implementation finding and spec; Gate 2 human visual review remains pending.

Data: {
  "checks": {
    "coverage": "pass",
    "duplication": "pass",
    "efficiency": "pass",
    "evidence": "pass",
    "regressions": "pass"
  },
  "dll_sha256": "4d5ce55e10e0514588c0fbac95ac414e27012f8f58ea3e2dff9f8329d4201464",
  "evidence_runs": [
    "20261221_231746",
    "20261221_231704",
    "20261221_232008",
    "20261221_232050"
  ],
  "generation": 1459,
  "residual_gaps": [
    "full local body hiding",
    "camera-attached viewmodel presentation",
    "AWP charge",
    "aim/crouch speed modifiers",
    "crouch recoil scaling",
    "script-commanded NPC aim/attack",
    "replicated scripted shot visuals",
    "live mode/weapon policy reload",
    "rifle cadence decision",
    "avatar hit volume normalization",
    "FFA simultaneous/disconnect/respawn policy",
    "Gate 2 human review"
  ],
  "reviewed_utc": "2026-12-21T23:24:19.328Z",
  "verdict": "pass"
}

## Research finding (test)

### 2026-12-21T23:24:30.710Z — ffatest-impl

Finding: `finding-8583418f2270` (observed)

Pinned runtime scenarios prove the slice on generation 1459: ffatest_v1 run 20261221_231746 (18/18), ffatest_combat_v1 run 20261221_231704 (9/9), ffatest_lifecycle_win_v1 run 20261221_232008 (7/7), ffatest_lifecycle_timeout_v1 run 20261221_232050 (5/5). Evidence includes client/server journals, scenario result JSON, build postmortems and screenshots.

Data: {
  "affected_behavior": "ffatest creation/mode/NPC/phase lifecycle, head-only scoring, win/results/repeat, timeout draw/repeat",
  "collected_utc": "2026-12-21T23:24:30.408Z",
  "commit": "6809fa4fc87ab7f18f75cea391ff07f54fb018ed",
  "dirty": true,
  "evidence_level": "pinned runtime journals and scenario assertions on generation 1459",
  "evidence_paths": [
    "logs/2026-12-21/20261221_231746/scenario-results/ffatest_v1-scenario-ffatest_v1-c07c7e77.json",
    "logs/2026-12-21/20261221_231704/scenario-results/ffatest_combat_v1-scenario-ffatest_combat_v1-3393829e.json",
    "logs/2026-12-21/20261221_232008/scenario-results/ffatest_lifecycle_win_v1-scenario-ffatest_lifecycle_win_v1-399d158a.json",
    "logs/2026-12-21/20261221_232050/scenario-results/ffatest_lifecycle_timeout_v1-scenario-ffatest_lifecycle_timeout_v1-7ee1352f.json"
  ],
  "expected": "torso hit zero damage/score; head hit authoritative damage/kill; mode ffatest; 8 actors; win/timeout results/repeat transitions",
  "file_sha256": "fdad214617ab93a231ab6f87cfba060c82b792ed3ea5412a5341b6dc4a6b874d",
  "line": 1,
  "line_sha256": "021fb596db81e6d02bf3d2586ee3981fe519f275c0ac9ca76bbcf2ebb4097d96",
  "line_text": "{",
  "path": "devscripts/scenarios/ffatest_combat_v1.json",
  "runs": [
    "20261221_231746",
    "20261221_231704",
    "20261221_232008",
    "20261221_232050"
  ]
}

## Agent suggestion

### 2026-12-21T23:24:58.973Z — ffatest-impl

Build postmortem ledger for ffatest implementation (gate 6):
- gen 1454 request build-request-455811027398 attempt game-dll-20261221T224407662283Z-feee1e: 27.4s; slowest server-attack.cpp 10.543s, network-weapons.cpp 4.582s; no dominant phase; suggestion keep watching slowest TUs/queue/cache.
- gen 1455 request build-request-2e3fce87a794 attempt game-dll-20261221T225011843551Z-7c842d: 348.892s; header fanout 57 sources from src/gamemode/gamemode.h; compile 335.3s; slowest server-gamemode.cpp 24.379s, map-editor.cpp 23.46s; max queue wait 328.8s; peak CPU 94.5%, min free RAM 2381 MB. Cause: gamemode.h aim-policy field change forced 66 TUs to recompile; suggestion for future shared-header changes: split implementation-only aim policy data out of gamemode.h or batch dependent changes in one train, and avoid concurrent heavy work during fanout builds.
- gen 1456 request build-request-b24523b108a7 attempt game-dll-20261221T230338096353Z-aadb71: 25.321s; slowest weapon-commands.cpp 12.184s, server-attack.cpp 10.016s; no dominant phase.
- gen 1457 request build-request-0e957676943a attempt game-dll-20261221T230828352344Z-b6d7df: 22.078s; slowest weapon-fire-damage.cpp 6.762s; no dominant phase.
- gen 1458 request build-request-96d1cbe42ae8 attempt game-dll-20261221T231226645707Z-19d411: 31.906s; slowest weapon-commands.cpp 10.219s, server-attack.cpp 9.557s; no dominant phase.
- gen 1459 request build-request-bf1457cb2f8b attempt game-dll-20261221T231520387152Z-0dfde9: 23.672s; slowest weapon-fire-damage.cpp 7.344s; no dominant phase.
Dev-loop restart during this work: old daemon PID 21732 exited normally (watchdog recorded exit_code 0 at 2026-12-21T23:05:33Z; control endpoint unreachable), `--ensure-running` started daemon PID 8680; preserved checkout game server PID 10116; status control endpoint answered and subsequent scenario runs succeeded.

## Agent suggestion

### 2026-12-21T23:26:25.686Z — ffatest-impl

Gate 2 human visual review is pending for generation 1459 (DLL build/game/generation-1459/game-g1459.dll, SHA-256 4d5ce55e10e0514588c0fbac95ac414e27012f8f58ea3e2dff9f8329d4201464). Artifacts to observe: run 20261221_231746 screenshot 3380-ffatest_play.png, run 20261221_231704 screenshot 4333-ffatest_combat.png, run 20261221_232008 screenshot 5444-ffatest_lifecycle_win.png, run 20261221_232050 screenshot 3185-ffatest_lifecycle_timeout.png. Remaining visible gaps to judge honestly: full local body hiding, camera-attached equipment viewmodel, AWP charge/aim/crouch movement feel, NPC aim/attack visuals, scripted shot replication, and live policy reload.

## User context

### 2026-12-21T23:32:27.297Z — ffatest-lua-presentation

<!-- user-context:ctx-8609dc495549 -->
Context: `ctx-8609dc495549`
Source reference: `chat-ffatest-lua-motion-presentation-20261221`

```text
how to make it so  movement is determined thru lua  like its a slower counter strike style

and fov
and animationlike
the animations make it so its controlled thru lua as wel 

we just reuse the glb for parts of the body but the animations need to be differnt and more stable  less like how the are in defualt mimita
```

## Agent suggestion

### 2026-12-21T23:33:20.175Z — ffatest-lua-presentation

User context ctx-8609dc495549 requests Lua-owned movement, FOV and stable mode-specific animation using existing body GLBs. Proposed rules R-HEADSHOT-08 through 10 are in headshot-ffa-luau.md. Audit and implement generic mode-scoped policy interfaces through existing movement, camera and animation owners. Current ffatest selects JSON movement and FOV, while npc.set_move_input only covers NPC input. Prove prediction agreement, ground/air separation, live edits, clip blending for both avatars and restoration. Exact tuning values and clips remain open.

## Agent suggestion

### 2026-12-21T23:38:27.282Z — lua-motion-handoff

Follow-up capability issue issue-f7861e3563d0 covers Lua-authored player and NPC movement, FOV and animation. ffatest is the integration proof.

## User context

### 2026-12-22T00:45:22.989Z — ffa-targeting-review

<!-- user-context:ctx-6b8bd62512aa -->
Context: `ctx-6b8bd62512aa`
Source reference: `chat:ffa-targeting-review:1`

```text
and the visuals for the gun like need to be able to make tracer differnet or appear after some ticks client side  adn npcs dont attack me either need to make them attack me and each other like pick random target unless u damage them then htey attack them , coutsn for npcs vs plrs and npcs vs npcs but if u shoot them then they get shot from somewhere else then they still focus u
```

## Agent suggestion

### 2026-12-22T00:46:20.727Z — ffa-targeting-review

Context ctx-6b8bd62512aa clarifies R-HEADSHOT-06/07: eligible random target when idle, retain a human attacker despite later third-party damage while eligible, cover human and NPC opponents, expose cosmetic tracer appearance and client tick delay. See headshot-ffa-luau.md decision log. Reported ffatest engagement failure needs a matching live run; recent run 20261222_003533 was mode current, map funworld3, liveness unverified.

## Agent suggestion

### 2026-12-22T01:00:50.223Z — procedural-animation-issue

Related procedural animation issue issue-00cc93774728. Expand ffatest with Luau-authored look tracking, planted-foot stepping and look-driven ragdoll motion. Reuse R-ANIM-LUA-01 and R-LUA-MOTION-05. Prior generation 1465 proves clip policy, not full procedural pose authoring. C++ raycasts and physics primitives are acceptable; model creation is deferred. See new issue for tasks and proof requirements.
