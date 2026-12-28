# issue-734b62c71cd1: Make Team Deathmatch fully Luau-authored

## Human report (verbatim, immutable)

> can u amke a initial issue and the issue end goal is that i open tdm and its like the tdm mode btu all done thru lua so  like animations, plr all limbs are movable thru lua for all actors  and the revovler adn shotgun and rocket launcher are remade thru lua  entirel liek weapon model and entire behavior and so is movement and like round scording logic stuff 


## Agent suggestion

### 2026-12-28T02:31:01.378Z — tdm-luau-goal

Initial scope and proof plan. TDM should retain its recognizable play loop, including map picker/voting, teams, score and timed rounds. Luau owns NPC decisions and actor movement policy. All player and NPC limbs should be addressable through shared rig/pose capabilities. Rebuild revolver, shotgun and rocket launcher with Luau-authored visual models, animations, effects and full gameplay policy. Native code supplies reusable validated simulation, rendering and replication primitives. First inventory current owners and write spec contracts per slice, then migrate and remove competing policy only after proof. Live-edit each slice in TDM, verify visible changes and authoritative outcomes on two clients, and record script hashes, generation, run IDs and journals. Related work: issue-495b31431059 and issue-2b0780a4d20c. No implementation or runtime proof yet.

## User context

### 2026-12-28T02:52:03.442Z — opencode

<!-- user-context:ctx-adbcf2e473bc -->
Context: `ctx-adbcf2e473bc`
Source reference: `ses_d45702044ffe5nk6WoHfQxXv1Z:msg_2ba8fdfb20015NdAbHGy1ZuNof`

```text
Implement issue-734b62c71cd1 — Make Team Deathmatch fully Luau-authored.

Repository: C:\mimita-v9
Issue: docs/issues/capability/20261228-make-team-deathmatch-fully-luau-authored-issue-734b62c71cd1.md

END GOAL
I open Team Deathmatch through the normal game menu and play recognizable TDM. The actual game behavior is authored in editable Luau, including:

1. Match lifecycle, teams, scoring, timers, countdowns, results, respawns, map picker and voting.
2. NPC behavior, targeting, navigation, combat decisions and movement.
3. Player and NPC movement behavior authored through Luau.
4. Every limb of every actor is individually controllable through shared Luau animation and pose APIs.
5. Revolver, shotgun and rocket launcher rebuilt through Luau, including their visual models, animations, effects and entire gameplay behavior.
6. Saving Luau changes updates running gameplay wherever supported, with authoritative multiplayer replication.

ARCHITECTURE
Use reusable native primitives for rendering, physics, collision, networking and server validation. Luau owns gameplay decisions and authored behavior. Avoid competing native policies or TDM-specific C++ implementations of behavior that should be authored in Luau.

WORKFLOW
- Read AGENTS.md and docs/ROUTER.md. Follow coordination and build gates.
- Read the issue, existing TDM, Luau, NPC, animation, movement and weapon specs.
- Review related issues issue-495b31431059 and issue-2b0780a4d20c.
- Trace actual code and capability owners. Identify working, partial and missing APIs.
- Write or update specs before cross-subsystem implementation. Include rule IDs, ownership, data shapes, failure handling and proof events.
- Break the work into ordered, independently verifiable slices.
- Implement missing reusable capabilities and migrate TDM progressively.
- Preserve existing TDM functionality during migration.
- Continue through implementation and validation without asking for routine approvals.

PROOF
Use the canonical root dev-loop and approved build process. Launch actual TDM with two clients and NPCs.

Demonstrate:
- Map selection and multiple round transitions.
- Correct team scoring, wins, timeouts and respawns.
- Live Luau edits changing NPC decisions and movement.
- Individual limb animation changes on both players and NPCs.
- All three weapons using Luau-authored models and behavior.
- Correct authoritative outcomes and visible replication to both clients.

Record exact script hashes, build generation, run IDs and journal paths. Separate build success from runtime proof and human visual acceptance.

DELIVERABLE
A playable, editable Luau-authored TDM mode, with reusable capabilities, updated specs, verified runtime evidence and an accurate list of any remaining gaps. Do not declare completion based on scaffolding, source inspection or compilation alone.
```

## User context

### 2026-12-28T02:59:22.271Z — opencode

<!-- user-context:ctx-83fc2ec8679a -->
Context: `ctx-83fc2ec8679a`
Source reference: `ses_d45702044ffe5nk6WoHfQxXv1Z:msg_2ba9696b60017tWcL6O9LDmNCU`

```text
sorry  u dont do header fanaout stuff , just focucs pure on lua tdm mode

Proceed with implementing issue-734b62c71cd1 using the plan above.

Start with the spec and capability inventory, then implement the slices in order. Continue autonomously through builds and live TDM testing using the root dev-loop and AGENTS.md gates.

Keep going until the full playable Luau-authored TDM goal is proven. Update the issue with evidence and remaining gaps as you go. Ask me only for decisions that materially change the intended behavior.
```

## Attempt

### 2026-12-28T03:15:11.634Z — lua-tdm-734b

Source: build (build-request-dc1201867304:requested)
Hypothesis: issue-734b62c71cd1 slice 1: auto-load bundled Luau TDM project, game.mode capability, Luau movement/NPC/pose control
Result: unknown
Files: src/luau/luau-script-host.cpp config/luau/capabilities.json scripts/modes/tdm/init.luau
Build: build-request-dc1201867304 generation=0
Run: 
Next: wait for build approval and publish

## Agent suggestion

### 2026-12-28T03:16:13.969Z — lua-tdm-734b

Slice 1 source/spec implemented and queued for approved build request build-request-dc1201867304 (build note b73b66bf9459): docs/specs/gamemodes/luau-authored-teamdeathmatch.md defines the ownership and rules; scripts/modes/tdm/init.luau now authors TDM shared movement policy, NPC target/move decisions, and full player/NPC rig poses using existing motion/NPC/animation capabilities; src/luau/luau-script-host.cpp auto-loads the bundled tdm-luau project for mode tdm and adds read-only game.mode capability; config/luau/capabilities.json/docs generated. Build is queued behind resource pressure. Runtime proof, two-client replication, lifecycle/scoring/map and weapon slices remain open and will not be claimed until observed.

## Attempt

### 2026-12-28T03:19:11.235Z — lua-tdm-734b

Source: build (build-request-df3c6a89cdf6:requested)
Hypothesis: issue-734b62c71cd1 slice 1 retry: add forward declaration for TDM auto-loader after preflight failure
Result: unknown
Files: src/luau/luau-script-host.cpp
Build: build-request-df3c6a89cdf6 generation=0
Run: 
Next: wait for build approval and publish

## Agent discussion and suggestions

### 2026-12-28T04:31:20.751Z — lua-tdm-734b

Message: `msg-e68ab2e06da7` (shared.request)

Subject: Same-file patch request: src/entities/player-animation.cpp [RigInfo describeRig physical part names]

issue-734b62c71cd1: list canonical physical limb names (head/torso/arms/legs) in rig_info alongside skeleton nodes so TDM player/NPC claims can address limbs

Proposal proposal-6b66fabf9dc5 contains a patch for region 'RigInfo describeRig physical part names'. It has not been applied. Please review it and, after your file lease is released, apply it if it still fits; the patch apply check will reject conflicting context.

## Agent discussion and suggestions

### 2026-12-28T04:31:22.131Z — lua-tdm-734b

Message: `msg-e4b9e3cb7801` (message)

Subject: Disjoint rig_info patch on leased player-animation.cpp

I have a 14-line disjoint patch for describeRig in src/entities/player-animation.cpp adding PhysicalBodyPart names to RigInfo::nodes (issue-734b62c71cd1 limb control). I proposed it via edit propose. Please apply/ack if it does not conflict with your region.

## Agent suggestion

### 2026-12-28T04:31:37.167Z — lua-tdm-734b

Slice 1 runtime evidence recorded in docs/evidence/luau-tdm/20261228-slice1-runtime.md. Published build-request-df3c6a89cdf6 (gen 1674, attempt 6d5030); tested retained gen 1682 artifact on isolated run 20261228_042522, atdm/tdm with 8 NPCs and two clients. Journal proved luau.tdm.project_loaded (hash 5ba5a60c...), script loaded server path scripts/tdm.luau, motion.policy.activated rev1 ground_speed=18, 4608 accepted luau.world.npc_move_input rows with hash, 4203 native applied and 4599 outcomes, 877 movement samples. Live edit changed copy to hash 748b7238... at tick 9406 with motion policy rev2 ground_speed=11 and 1368 post-reload NPC inputs; restored to 5ba5... at tick 13656. Both clients saw remote_players=1 and remote_npcs=8. Limb claims did not activate because rig_info listed only raw skeleton nodes and TDM avatars expose canonical limb names as physical body parts; disjoint patch proposed to leased player-animation.cpp (waiting lease owner). Lifecycle/scoring/map, weapons and client pose replication remain open.

## User context

### 2026-12-28T14:12:45.886Z — opencode

<!-- user-context:ctx-041841cbd20b -->
Context: `ctx-041841cbd20b`
Source reference: `ses_d45702044ffe5nk6WoHfQxXv1Z:msg_2bcff1d8b001zOgR6TCkc3hS0U`

```text
Continue issue-734b62c71cd1. Slice 1 is only partial progress.

Finish the remaining slices in the spec. Prioritize shared limb control and replication, then match lifecycle/map voting, NPC behavior, and the three Luau weapons.

Resolve the rig-info dependency through agent coordination. Verify each slice in actual TDM with two clients. Keep going through the full goal and report remaining blockers with evidence.
```

## Attempt

### 2026-12-28T14:16:27.073Z — lua-tdm-734b

Source: build (build-request-9b13f03d2741:requested)
Hypothesis: issue-734b62c71cd1 limb slice: rig_info physical limb names + replicated Luau full-rig poses for remote players/NPCs
Result: unknown
Files: src/entities/player-animation.cpp src/entities/luau-animation-authoring.h src/ragdoll/ragdoll-replication.h src/network/server-gamemode.cpp src/network/multiplayer-tick.cpp src/network/multiplayer-interpolation.cpp
Build: build-request-9b13f03d2741 generation=0
Run: 
Next: wait for build approval and publish

## Attempt

### 2026-12-28T14:17:13.549Z — lua-tdm-734b

Source: build (build-request-7f2222cee86f:requested)
Hypothesis: issue-734b62c71cd1 limb slice retry: regenerate stale packet ledger after codegen preflight failure
Result: unknown
Files: src/entities/player-animation.cpp src/entities/luau-animation-authoring.h src/ragdoll/ragdoll-replication.h src/network/server-gamemode.cpp src/network/multiplayer-tick.cpp src/network/multiplayer-interpolation.cpp config/hot-reload/packet-ledger.json
Build: build-request-7f2222cee86f generation=0
Run: 
Next: wait for build approval and publish

## Attempt

### 2026-12-28T15:24:16.376Z — lua-tdm-734b

Source: build (build-request-79f9848355a2:requested)
Hypothesis: issue-734b62c71cd1 limb replication: canonical virtual rig for server actors + client local rotation apply for players and NPCs
Result: unknown
Files: src/entities/player-animation.cpp src/entities/luau-animation-authoring.h src/network/server-gamemode.cpp src/network/multiplayer-tick.cpp src/network/multiplayer-interpolation.cpp
Build: build-request-79f9848355a2 generation=0
Run: 
Next: wait for build approval and publish

## Attempt

### 2026-12-28T15:25:58.401Z — lua-tdm-734b

Source: build (build-request-f4c1aa53a6e6:requested)
Hypothesis: issue-734b62c71cd1 limb replication retry: packet ledger regenerated
Result: unknown
Files: src/entities/player-animation.cpp src/entities/luau-animation-authoring.h src/network/server-gamemode.cpp src/network/multiplayer-tick.cpp src/network/multiplayer-interpolation.cpp config/hot-reload/packet-ledger.json
Build: build-request-f4c1aa53a6e6 generation=0
Run: 
Next: wait for build approval and publish

## Attempt

### 2026-12-28T16:28:40.741Z — lua-tdm-734b

Source: build (build-request-aa65e79febd2:requested)
Hypothesis: issue-734b62c71cd1: remove stale Player pointer dereference from replicatedPose after join crash
Result: unknown
Files: src/entities/player-animation.cpp
Build: build-request-aa65e79febd2 generation=0
Run: 
Next: wait for build approval and publish

## Attempt

### 2026-12-28T17:15:27.258Z — lua-tdm-734b

Source: build (build-request-a78c405d7c83:requested)
Hypothesis: issue-734b62c71cd1: virtual player claims without server Player pointer (fix join crash)
Result: unknown
Files: src/entities/player-animation.cpp src/luau/luau-script-host.cpp
Build: build-request-a78c405d7c83 generation=0
Run: 
Next: wait for build approval and publish

## Attempt

### 2026-12-28T17:15:55.565Z — lua-tdm-734b

Source: build (build-request-828f4a0601f3:requested)
Hypothesis: issue-734b62c71cd1: virtual player claims retry after packet ledger refresh
Result: unknown
Files: src/entities/player-animation.cpp src/luau/luau-script-host.cpp config/hot-reload/packet-ledger.json
Build: build-request-828f4a0601f3 generation=0
Run: 
Next: wait for build approval and publish

## Attempt

### 2026-12-28T17:28:56.349Z — lua-tdm-734b

Source: build (build-request-e746615f90cc:requested)
Hypothesis: issue-734b62c71cd1 map picker slice: TDM phase notifications + game.request_map capability + Luau map rotation
Result: unknown
Files: src/network/server-gamemode.cpp src/luau/luau-script-host.cpp config/luau/capabilities.json scripts/modes/tdm/init.luau config/hot-reload/packet-ledger.json
Build: build-request-e746615f90cc generation=0
Run: 
Next: wait for build approval and publish

## Attempt

### 2026-12-28T17:29:34.170Z — lua-tdm-734b

Source: build (build-request-8c13294baedc:requested)
Hypothesis: issue-734b62c71cd1 map picker retry after scope fix
Result: unknown
Files: src/luau/luau-script-host.cpp config/hot-reload/packet-ledger.json
Build: build-request-8c13294baedc generation=0
Run: 
Next: wait for build approval and publish

## Agent suggestion

### 2026-12-28T18:47:14.496Z — lua-tdm-734b

Limb/replication partial runtime evidence: docs/evidence/luau-tdm/20261228-limb-map-partial.md. Builds 1696/1699 fixed virtual-canonical-6 claims and client mode-5 six-limb pose receipt. Runs 172558/181403/181557 show server activations/evaluations, no join crash, client luau.pose.received for player 1 and NPCs, and TDM phase notifications (intermission/countdown). Isolated launcher still fails startup health due host-contended boot time; map request on initial intermission added on-tick but not yet runtime-observed; lifecycle/scoring/map voting and weapons remain open.

## User context

### 2026-12-28T18:53:08.200Z — opencode

<!-- user-context:ctx-437de8cd64f1 -->
Context: `ctx-437de8cd64f1`
Source reference: `ses_d45702044ffe5nk6WoHfQxXv1Z:msg_2bdffcd910011WmZ409hNgBfSc`

```text
Continue issue-734b62c71cd1 autonomously.

Next slice: move TDM match lifecycle, teams, scoring, results, timeout and respawn policy into Luau.

Then finish:
1. Luau map voting UI and selection.
2. Full Luau NPC behavior and movement policy.
3. Shared player/NPC limb control with visible multiplayer proof.
4. Luau-authored revolver, shotgun and rocket launcher models, animations, effects and gameplay.

Resolve the launcher startup health-gate issue so full-duration multiplayer proof can run reliably. Investigate measured startup contention and distinguish launcher failure from game failure.

Keep normal TDM playable throughout. Remove competing native policies as each Luau replacement is proven.

Continue through all slices using AGENTS.md build gates. Update the issue with evidence. Do not mark the overall issue complete until the full TDM experience works through editable Luau.
```
