# Multiplayer Aim Trainer research handoff

Issue `issue-61d8a9f0c427`. User context `ctx-672df5ed7eaf`.
Spec [Multiplayer Luau Aim Trainer](../specs/gamemodes/aim-trainer-multiplayer.md).
This is a research and implementation planning handoff. No new runtime proof
has been collected in this activation.

## Copy-ready prompt for the agent expanding the issue

Own the research and readiness of issue `issue-61d8a9f0c427`. Read the original
user context and decisions `ctx-6cb8d6fd1bfa`, the spec, the
[proof contract](../specs/gamemodes/aim-trainer-multiplayer-proof.md),
AGENTS.md, the router and all selected owner specs. Expand the issue with
evidence for every proof row. Complete research and produce a cold, executable
implementation plan before claiming readiness.
Trace each requirement from creator authoring through client input, server
validation, simulation, replication and visible result. Classify each as
available, partial, missing or unverified with exact functions and evidence.
Inspect existing issues and reuse their owners. Identify the smallest generic
Luau bindings needed for any gaps. Produce an ordered task list with
dependencies, acceptance events, negative cases and pinned runtime scenarios.
Record decisions and unresolved questions in the issue. For each row, identify
the actual event owner and source location, needed new events, run scenario,
expected values, failure path, and artifact/journal location. Trace GUI clicks
through the real visible control and server response. Do not mark a behavior
proven from source inspection or a build. Obtain decisions for material
ambiguities before implementing their dependent behavior. Follow the shared
dev-loop build authority and preserve other agents' processes and edits.

## Source audit

| Area | Observed source | Assessment and next check |
|---|---|---|
| Existing trainer | `config/world-projects/templates/aimtrainer/scripts/main.luau`, [trainer spec](../specs/gamemodes/aim-trainer-luau.md) | Available shared physical targets, five scenarios, per-player stats. Its recorded Gate 1 covers older pinned runs. Custom replicated HUD and independent target spaces were not proven. |
| GUI | `src/luau/luau-script-host.cpp::api_gui_button`, `api_gui_slider`, `pushWidgetResultTable`; `src/luau/luau-app-ui.cpp` | Available widget bindings and rendering. Click, checkbox and slider emit `gui.button.clicked`, `gui.checkbox.toggled`, `gui.slider.changed`. Partial for gameplay integration. Trace client context, cursor and callback delivery in a real client. |
| Persistent map GUI | `object.on_click`, `luau.object.click`, `map-editor.gui.button.clicked`; Luau scripting decision 2026-12-23 | Available authored map buttons in source. Screen HUD ownership and server setting requests need separate proof. |
| Server state | `state.get/set` in Luau host, existing network snapshots | Partial. State tables alone do not establish a permission-checked replicated gameplay channel. Trace client-to-server request, sender identity, revision and late join. |
| Host and password | [networking](../specs/networking/networking.md) join validation and R-ADMIN-AUTH-01 | Existing join/admin contracts. Verify current host identity API and runtime join behavior. Admin password and join password have different purposes. Never send secrets as settings. |
| Actors and NPC policy | `api_actor_spawn/remove/get_state`, `api_npc_set_behavior`, `api_npc_set_loadout`, `api_npc_set_move_input` in Luau host | Available bindings. FFA creation authors NPC roster and movement. No source proof yet of full shared tool use, aim error or attack frequency control from Luau. Trace native policy arbitration and effective values. |
| Motion | `motion.set_policy`, `config/world-projects/templates/ffatest/scripts/main.luau` | Available policy surface. Verify normalized scope/fire actions and per-actor modifiers. Avoid global changes that affect other players. |
| Input and queries | `api_player_input`, `api_world_raycast`, `api_player_weapon_state` | Partial. Input exposes attack/grab/interact fields in the inspected function. Raycast uses player eye/forward, and the trainer spec documents a camera origin mismatch. Verify scoped action, camera pose and reliable shot edges. |
| Combat and tools | `combat.on_hit`, `player.grant_weapon/equip_weapon`; [weapons](../specs/weapons/weapons.md), [tools](../specs/tools/tools.md) | Existing combat and registered tool owners. Granting a registered weapon does not author a new definition. Trace registration and script callbacks for charge, beam and projectile behavior. |
| Physics and grapple | Existing physical parts, constraints and projectile owners; inspect weapon JSON registration | Partial. Confirm swept collision, visual radius agreement, attachment lifecycle and shared player/NPC pull. No complete Luau grapple or bow proof in this review. |
| Metrics | Existing `aim.shot`, `aim.stats`, tracking and acquisition in trainer | Available prior scenario statistics. Aim smoothness and fixed-tick sample provenance require new validation. |

The statuses describe source observations. Check exact runtime behavior before
promoting any new feature to proven.

## Ordered work

1. **Research and decisions.** Trace each row and record exact owners, API
   signatures, current proof and counterexamples. Resolve arena isolation,
   host departure, scoped hip-fire, bow release and grapple attachment policy.
   Add dependencies to the issue. Identify generic bindings and their authority.
2. **Visible GUI first.** Make a Map Editor editable Luau screen button and menu.
   Exercise button, checkbox, slider, text entry, cursor release and restoration
   on a visible client. Verify actual click events and screenshots. Ask the
   human to press the button for the final visual acceptance.
3. **Host and replication.** Wire validated settings through server authority.
   Test host and non-host with two clients, password success/failure, late join,
   stale revision, disconnect and host departure. Record request and receipt IDs.
4. **Practice modes.** Reuse trainer and FFA creation. Add bounded target
   placement and NPC policies, independent scores and the beam presentation.
   Verify target bounds and damage/ammo accounting against accepted ticks.
5. **Scoped tool.** Implement shared per-actor charge and client presentation
   over existing owners. Verify first, partial, full and reset charge, effective
   scales, head/body outcomes and damage view punch for both actor kinds.
6. **Physical projectile and grapple.** Verify swept sphere contact, one damage
   per projectile, stick/expiry, moving anchors and pull termination. Exercise
   the same tool behavior for NPC and player. Confirm replay and reconciliation.
7. **Metrics and load.** Validate angular metrics with known input traces,
   frame-rate changes and missing samples. Run staged participant loads up to
   100, recording hardware, tick p50/p95/p99, bandwidth, memory and errors.
   Set an agreed performance budget from measurements before claiming capacity.
8. **Creator workflow.** Create, edit, save, reload and play through Map Editor.
   Fork a tool into another creation without native code changes. Validate
   script reload, cleanup and persistence with the exact saved revision.

## Proof and failure handling

Use the rule IDs and proposed event contracts in the spec. Map each rule to
existing events where possible. For GUI, correlate `gui.button.clicked` or
`gui.slider.changed` with the script action, server decision and client
revision receipt. Capture a before/after screenshot and actual journal paths.
Test a click outside the control and a rejected non-host request. Demonstrate
the live button to the user and leave human acceptance pending until observed.

Each runtime proof records generation/hash, run ID, client/server PIDs,
journal paths, sample count, tick units and expected versus observed values.
Use bounded edge events and sampled aggregates. Never log passwords or raw
private input. Negative tests must show rejection and unchanged state.
Build success, source inspection, live behavior and human acceptance are
separate evidence. Keep missing evidence open on the issue.

## Confirmed creator decisions

Context `ctx-6cb8d6fd1bfa` confirms host-selectable shared, private and mixed
spaces. Players choose modes individually and can vote against a host's forced
mode. The beam affects one NPC. Unscoped sniper fire uses minimum charge.
The grapple attaches on first contact. Smoothness is personal feedback that
can be shared later.

## Remaining decisions

Ask about vote quorum, timing and ties, host departure, beam ammo on misses,
scope reset on unscoping, bow cancellation and stuck visual lifetime, and
sharing consent. Keep these separate from the confirmed decisions.
