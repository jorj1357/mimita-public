# Multiplayer Aim Trainer ownership and interface contracts (2026-12-28)

Issue `issue-61d8a9f0c427`. Coordinator: `integration-owner`.
Read this before editing. Paths are exclusive to the named owner. A lease is
advisory; coordinate through the issue before taking a leased path. Shared
headers and integration hooks have exactly one owner below. Build only through
the root dev-loop; workers request an integration build from the coordinator
and may start only their own isolated test runs after publication.

## T1 decision (agreed)

Event ownership split is recorded in the [trainer spec](../specs/gamemodes/aim-trainer-multiplayer.md)
and [proof contract](../specs/gamemodes/aim-trainer-multiplayer-proof.md):
native owners emit `luau.session.*`, `luau.tool.*`, `luau.metrics.*` and
existing `gui.*`, `network.*`, `server.damage.*`, `server.projectile.*`,
`combat.hit.resolved`/`weapon.shot.hit`/`luau.combat.hit` events. Creation
scripts emit only `luau.script.event` (`producer="luau_script"`) through
`mimita.log.event(name, fields)`; reserved native prefixes are rejected.
Script events never replace authority events. Decision answers (host departure,
vote rule, beam miss ammo, unscope reset, bow cancel/stuck lifetime, sharing
consent, whole-radius bounds, same-world visibility filter) are in the spec
Decision log and issue interpretation findings.

## Ownership map

### Coordinator (`integration-owner`)

- `docs/specs/gamemodes/aim-trainer-multiplayer.md`
- `docs/specs/gamemodes/aim-trainer-multiplayer-proof.md`
- `docs/handoffs/2026-12-28-aim-trainer-*.md`
- `docs/changelog/*`, generated issue docs, `docs/issues/README.md`
- coordination DB and final integration build/test requests.
- No worker edits the spec/proof contract; send contract change requests to the
  coordinator. Any contract change is announced to A, B and C.

### Worker A — session, GUI, Luau host bindings

- `src/luau/luau-script-host.cpp`, `src/luau/luau-script-host.h`
- `src/luau/luau-app-ui.cpp`, `src/luau/luau-app-ui.h`
- `src/luau/luau-session-state.h`, `src/luau/luau-session-state.cpp` (new)
- `src/luau/luau-object-events.h` if GUI callbacks need it
- `src/gui/ui-system-buttons.cpp` (locked-cursor activation fix,
  issue-88fdff43c0f5), `src/gui/ui-input-ownership.h/.cpp` if needed
- `src/network/schema/packet-luau.h`
- `src/network/multiplayer-tick.cpp`
- `src/network/server-gamemode.cpp`, `src/network/server-gamemode.h` (only Luau
  snapshot/session hooks; TDM worker `lua-tdm-734b` must release first; preserve
  its `game.match_state`/`commit_match` work)
- `src/network/server-packets.cpp` (snapshot visibility and host/role glue)
- `src/network/physical-entity-replication.cpp` (visibility filter for arenas)
- `src/network/schema/packet-input.h`, `src/input/input-poll.cpp`,
  `src/input/input-frame.h`, `src/input/input-state.h`, `src/input/input-router.cpp`
  (normalized secondary action/look fields for `player.input`, plus the
  per-actor sensitivity multiplier in `applyPendingLook` requested by B:
  `CAMERA_SENS * AimTools::clientSensitivityScaleForLocalPlayer()`; coordinate
  with no other owner)
- `config/luau/capabilities.json`, `config/luau/mimita-api.luau`,
  `docs/specs/mods/luau-api-reference.md` (after TDM worker releases
  `capabilities.json`; A registers all new bindings from A/B/C requests)
- `config/world-projects/templates/aimtrainer/scripts/menu.luau` (client menu
  script; C owns manifest and registers it)
- `devscripts/scenarios/aimtrainer_mp_gui_v1.json`
- A implements all Luau bindings and registry/docs, including bindings around
  B's `src/tools/aim-tool-runtime.h` and C's `src/metrics/aim-metrics.h`.
- A never edits B's `src/tools/**`/`src/combat/**`/`src/motion/**` or C's
  `src/npc/**`/`src/metrics/**`/creation `main.luau`/map/mode/manifest.

### Worker B — tool simulation, combat, projectiles, movement/camera modifiers

- `src/tools/**` (new; B owns all files there, including
  `src/tools/aim-tool-runtime.h/.cpp`)
- `src/combat/projectile-simulation.h/.cpp`
- `src/combat/weapon-runtime-types.h`, `src/combat/weapon-runtime.cpp` if charge
  runtime fields need extension; avoid broad weapon definition changes unless
  requested through the issue
- `src/network/server-projectiles.cpp`
- `src/network/server-damage.cpp`, `src/network/server-damage.h`
- `src/network/server.h` (minimal tool/projectile fields; coordinate with A on
  shared structs; no unrelated edits)
- `src/network/schema/packet-combat.h` only if existing projectile packets must
  carry a new field; announce schema to A before editing
- `src/motion/motion-policy.h/.cpp` (per-actor modifiers or delegated helper in
  `src/tools/**`; keep global policy behavior for other modes)
- `src/engine/engine-tick-camera.cpp`, `src/physics/movement/movement-step.cpp`,
  `src/physics/movement/movement-conversion.cpp`, `src/network/server-players.cpp`
  for per-actor FOV/sensitivity/speed application (minimal coupling only;
  preserve default behavior when no per-actor modifier is active; sensitivity
  in `input-router.cpp` is A's line calling B's
  `AimTools::clientSensitivityScaleForLocalPlayer()`)
- Tool scenarios: `devscripts/scenarios/aimtrainer_mp_beam_v1.json`,
  `_scope_v1.json`, `_scope_render_rate_v1.json`, `_bow_v1.json`,
  `_grapple_v1.json`, `_grapple_moving_anchor_v1.json`, and
  `_npc_tools_v1.json` if needed (C owns cross-mode suite).
- B never edits `src/luau/luau-script-host.cpp`/`luau-app-ui.*`, session/network
  snapshot files, C's `src/npc/**`/`src/metrics/**`, or creation `main.luau`.

### Worker C — creation, NPC policy, metrics, scenarios

- `config/world-projects/templates/aimtrainer/scripts/main.luau` (server
  creation script), plus any additional server-side creation scripts C creates
  under that folder except A's `scripts/menu.luau`
- `config/world-projects/templates/aimtrainer/template.json` (register A's
  client menu script with context client and agreed capabilities),
  `mode.json`, `map.json`
- `src/npc/npc-aim-policy.h/.cpp` and `src/npc/npc-script-action.h/.cpp` (new
  files if native NPC policy/action helpers are needed; avoid editing existing
  shared NPC headers without notifying B/A; do not edit `src/network/server-npcs.cpp`
  unless coordinator assigns it)
- `src/metrics/aim-metrics.h/.cpp` (new metrics/feedback aggregation module;
  header published to A for host integration/bindings)
- Cross-mode scenarios owned by C: `aimtrainer_mp_session_v1.json`,
  `_join_v1.json`, `_vote_v1.json`, `_host_departure_v1.json`,
  `_modes_targets_v1.json`, `_duel_v1.json`, `_isolation_v1.json`,
  `_npc_v1.json`, `_metrics_v1.json`, `_feedback_share_v1.json`,
  `_creator_workflow_v1.json`, `_cleanup_v1.json`, `_load_stage_N.json`.
- C never edits A's host/GUI/session files or B's `src/tools/**`/combat/motion
  files.

## Pending external lease conflict

`lua-tdm-734b` has active edits in `src/luau/luau-script-host.cpp`,
`src/network/server-gamemode.cpp/.h`, `config/luau/capabilities.json`,
`scripts/modes/tdm/init.luau`. A must preserve those TDM changes and wait for
TDM's release/confirmation before editing those four paths. A may start with
`luau-app-ui.*`, `ui-system-buttons.cpp`, new `luau-session-state.*`, packet
schema/kinds, and inspect hooks in parallel. Coordinator has messaged TDM.

## Interface contracts

### A — Luau session/GUI/host API (published; change requires issue message)

All tables are bounded JSON-compatible tables; numbers are finite; string
lengths and table sizes are capped; errors return boolean + reason or emit
`luau.session.request.rejected`.

- `mimita.session.players()` (server) → array of
  `{id, name, role="host"|"player", connected=true, joined_tick}`. Derived from
  `ServerPlayer.isHost`; no client-supplied identity.
- `mimita.session.player(player_id)` (server) → same record or nil.
- `mimita.session.publish(state)` (server) → revision integer. Replaces the
  shared session state (≤16 KiB canonical JSON), increments revision, marks
  snapshot dirty; sends `PACKET_LUAU_SNAPSHOT` kind 5 to all spawned clients
  and resends current revision to late joiners. Emits
  `luau.session.state.published` with revision/bytes/tick (server owner event).
- `mimita.session.state()` (server+client) → `{revision=number, state=table}`.
  Client reads only the last accepted server snapshot; client state writes are
  denied (`luau.authority.attempt`).
- `mimita.session.request(action, payload)` (client) → request_id integer.
  Bounded action (≤64 chars), payload ≤2 KiB JSON, rate-limited (16/s per
  client), queued reliably; returns 0 on denial/queue full.
- `mimita.session.on_request(fn)` (server) registers callback receiving
  `{request_id, player_id, action, payload, revision, tick}`. Server derives
  `player_id` from connection/player record, never payload.
- `mimita.session.respond(request_id, accepted, reason, result)` (server)
  queues a bounded result to the requesting connection; emits server
  `luau.session.request.applied` (accepted) or `luau.session.request.rejected`
  (reason) with request_id/player_id/action/revision/tick. Client callback
  `mimita.session.on_response(fn)` receives
  `{request_id, accepted, reason, result, revision, tick}`; client emits
  `luau.session.response.received` (or server snapshot receipt event
  `luau.session.state.received` for revision updates).
- `mimita.session.open_vote(proposal, payload, seconds)` (server) → proposal_id.
  Eligible voters are connected non-host players at open; one vote each;
  deadline = `seconds*60` server ticks (default 15 s); emits
  `luau.session.vote.opened`. Client `mimita.session.vote(proposal_id, choice)`
  sends choices `"yes"`/`"no"`; server emits `luau.session.vote.cast`;
  resolves at deadline or when all eligible voted; `passed = yes > no` (tie
  fails); emits `luau.session.vote.resolved` with proposal_id, passed, yes,
  no, eligible, reason, revision, tick; invokes server
  `mimita.session.on_vote_resolved(fn)` callback.
- `mimita.session.role(player_id)` (server) → `"host"|"player"|"none"`.
- Host departure: on host disconnect, freeze shared session settings; no
  promotion; emit `luau.session.role_changed` (old_host_id, new_role="none",
  reason="host_departed", tick). Requests requiring host are rejected with
  reason `host_departed`; reconnect is re-derived through join/password
  validation. `luau.session.cleaned` emitted on runtime stop/mode change.
- `mimita.log.event(name, fields)` (server+client) → boolean. Emits
  `luau.script.event` with producer `luau_script`, script_id, context,
  session/revision/tick, name, fields (bounded 1 KiB/fields). Reject reserved
  prefixes (`luau.`, `gui.`, `session.`, `network.`, `server.`, `combat.`,
  `weapon.`, `motion.`, `camera.`, `npc.`, `tool.`, `metrics.`).
- `mimita.session.visibility(scope_id, player_ids, members)` / `visibility_clear(scope_id)`
  (server) where `members={parts={part_ids}, actors={actor_ids}}` and
  `player_ids` is the complete viewer list (empty means everyone). Unscoped
  entities remain visible to all. A wires this predicate into physical entity
  replication and actor/NPC snapshot building; removing entities/players
  cleans membership. Used by C for shared/private/mixed arenas (P07).
- `mimita.player.input(player_id)` extended with
  `look_pitch`, `look_yaw`, `cam_forward={x,y,z}`, `secondary_held`,
  `secondary_pressed`, `server_tick`, `actor_kind`; existing fields preserved.
  InputPacket/InputFrame gains a normalized secondary/aim state bit; no client
  authority for any action.
- `mimita.actor.get_state(actor_id)` extended with `kind`, `vx,vy,vz`, `yaw`,
  `pitch`, `forward={x,y,z}`, `spawn_generation`, `host` boolean for players,
  preserving existing fields.
- GUI: `gui.rendered` bounded edge sample on first visible/appearance or
  widget-set/geometry change with script_id/app_id/widget_id/type/rect/frame/
  tick/visible_count; every GUI event carries actual tick/frame (not 0);
  `gui.button.clicked`/`gui.widget.focus` unchanged fields plus frame/tick;
  locked cursor (`hostCursorMode()==2`) cannot activate UI; normalized
  keyboard/controller focus/activate (Tab/arrow focus, Enter/Space activate) on
  LuauAppUi widgets; `window.set_cursor_mode` remains capture API. Client menu
  script uses `gui.*` and `session.*`; A owns `menu.luau` and `aimtrainer_mp_gui_v1`.
- A exposes B/C bindings (implemented by forwarding to B/C headers; no B/C
  edits to A's host file):
  - `mimita.tool.configure(tool_id, spec) -> ok, err` (server)
  - `mimita.tool.equip(actor_id, tool_id) -> ok` (server)
  - `mimita.tool.state(actor_id) -> table` (server)
  - `mimita.tool.set_action(actor_id, action_table)` (server/NPC scripted action)
  - `mimita.tool.on_event(fn)` (server callback for tool/contact/damage records)
  - `mimita.tool.cleanup(actor_id?, reason?)` (server)
  - `mimita.tool.visuals()` (client read-only array for rendering)
  - `mimita.combat.raycast(actor_id, max_distance, opts)` (server camera-accurate
    region query returning world hit + ordered actor hits with body_part/region)
  - `mimita.combat.apply_damage(spec)` (server attributed region damage with
    attacker/victim/amount/body_part/damage_id/tool routed through shared owner)
  - `mimita.motion.set_actor_modifiers(actor_id, {speed_scale, fov_scale,
    sensitivity_scale, reason})` / `clear_actor_modifiers(actor_id, reason)`
    (server)
  - `mimita.metrics.configure(spec)`, `mimita.metrics.feedback_share(...)`,
    `mimita.metrics.feedback_revoke(...)` (server; forwarded to C module)
  - A registers all capabilities in `config/luau/capabilities.json` and
    regenerates `docs/specs/mods/luau-api-reference.md` / `mimita-api.luau`
    after receiving exact binding requests from B/C.

### B — native tool runtime contract (`src/tools/aim-tool-runtime.h`, owner B)

- Server fixed-tick tick order: input sampling → shared movement/collision →
  tool action/charge/beam/projectile/grapple tick → damage resolution →
  replication/script callbacks. Client presentation never causes an extra
  authoritative action; clients reconcile by tool/action/projectile id and
  server tick.
- `AimTools::configureTool(toolId, specJson, error)`: validates beam/scoped/bow/
  grapple numeric config (range, width, radius, gravity, speed, lifetimes,
  scales); keeps last valid revision on invalid config; emits
  `luau.tool.configured/rejected`.
- `AimTools::equip(actorId, isNpc, toolId, error)`: per-actor tool state and ammo
  (beam clip/reserve 999999; bow 999/9999; scoped 999/9999 or per config).
- `AimTools::setAction(actorId, isNpc, ToolActionInput, error)` and host action
  polling: fire/scope held/pressed/released edges; charge advances only on
  accepted scoped/charging server ticks; unscoped fire minimum charge; unscope
  clears charge; bow cancels on unequip/switch/death/disconnect.
- `AimTools::setActorModifiers(actorId, scales, reason)` /
  `clearActorModifiers(actorId, reason)`: per-actor movement/FOV/sensitivity
  scale; scope uses 0.5 all; bow charging uses movement 0.5 and FOV 1.0;
  modifiers expire on death/tool change/cleanup; other players unaffected.
- `AimTools::raycastCamera(actorId, origin, forward, maxDistance, out)`: uses
  accepted camera/eye pose (standing/crouch/scope), returns world obstruction
  and ordered actor body-part hits; beam is zero-radius first-NPC only.
- `AimTools::applyDamage(spec, result)`: routes through shared damage owner
  with attacker/region/body part/damage id/dedupe; emits existing damage events
  plus tool-linked ids; no second damage path.
- Beam: per accepted held server tick consume one clip ammo (including miss),
  apply one damage to first eligible NPC on hit, emit
  `luau.tool.beam.sample` with origin/direction/hit/ammo before-after/damage id;
  emit duplicate/mismatch failure events. Visual width never changes query.
- Scope/charge: `luau.tool.scope.changed/charged/fired/charge_invalid/
  damage_mismatch`, exact linear 60 ticks, body 15→75/head 45→225 (unscoped
  15/45), per accepted tick. `luau.tool.view_punch` local presentation event.
- Bow/projectile: spawn through existing `ServerProjectile` owner with
  arbitrary radius/speed/gravity/lifetime/visual, swept collision, first-contact
  stick, one damage per projectile, expiry 60 client presentation ticks,
  `luau.tool.projectile.created/contact/resolved/expired/rendered/visual_mismatch/
  duplicate_damage/tunnel`; creation owns charge values; clients reconcile.
- Grapple: physical hook projectile attaches first contact (actor/world),
  pull owner toward anchor ≤ configured max speed (default 50 m/s), follows
  moving actor anchor, release/death/tool removal/invalid anchor stops pull and
  cleans visuals; `luau.tool.grapple.attached/pull/released/rendered/
  speed_exceeded/orphan`; same behavior for NPC and player.
- `AimTools::visualSnapshotJson()` and client visual apply: B supplies bounded
  replicated beam/rope/hook/segment state and server events; A transports via
  snapshot kind 6 (or existing reliable path) and exposes `tool.visuals()` to
  client; A's client presentation emits `luau.tool.*.rendered` with endpoints
  matching authoritative samples. Projectile visuals reuse existing
  projectile replication; A/B coordinate any needed field additions.
- B publishes `src/tools/aim-tool-runtime.h` to A/C before dependent binding
  work; signature changes require issue message to A, C and coordinator.

### C — creation, NPC policy, metrics contract

- Server creation `main.luau` authors modes, targets, bounds, spawn/arena
  rules, NPC policies, scores and tool configs using A/B bindings only; client
  `menu.luau` stays A-owned. Manifest registers both scripts.
- C uses A `session.visibility` for shared/private/mixed arenas, A
  `session.publish/on_request/respond` for settings/modes/scores, B
  `tool.configure/equip/set_action/on_event` for beam/scoped/bow/grapple and
  `motion.set_actor_modifiers` for tool scales, existing `ffatest_rifle`
  grant/equip for rifle practice, `actor.spawn/remove` + A per-player spawn
  assignment/session for one-NPC duel.
- NPC policy: use existing `npc.set_behavior/loadout/move_input` + extended
  `actor.get_state`/`player.input` + B `tool.set_action`; add C native helpers
  only under `src/npc/npc-aim-policy.*`/`npc-script-action.*` if required.
  Left/right/mirror/anti-mirror policies use observed player movement and
  bounded reaction delay; aim error/attack frequency authored in creation
  config and applied through shared owners; disabled attacks zero accepted.
- Metrics module `src/metrics/aim-metrics.h/.cpp`: server fixed-tick view
  sampling from accepted player look (punch separated via native action/damage
  tick; target switch excluded), angular velocity/change, sample/gap counters,
  window aggregation with published units, emits `luau.metrics.window` and
  `luau.metrics.invalid`; personal feedback sharing owner emits
  `luau.metrics.feedback.created/shared/received` with explicit per-window
  consent and revocation (no raw samples unless separately opted in).
- Load window `luau.metrics.load.window` from staged participant runs;
  measured hardware/budgets required before capacity claims.
- Scenario ownership as listed above; all proof rows record pinned journals,
  IDs, sample counts, expected/observed values, screenshots and human acceptance
  separately. Preserve existing trainer scenarios and Gate 1 evidence.

## Coordination rules

1. Work in root checkout only; never create worktrees/lanes/second dev-loop.
2. Announce edits/leases and contract changes on issue-61d8a9f0c427; do not
   overwrite another owner's files. If a required path is leased by TDM or
   another agent, message coordinator and work on disjoint files.
3. Workers do not start builds or compilers. Coordinate one integration build
   with coordinator when code is ready; build note/request/approval and
   postmortem follow AGENTS.md. Workers may run only their own isolated test
   runs through the root dev-loop after a published generation; clean up only
   their own runs.
4. Every worker reports: owned paths, contract changes, task/proof-row status,
   build/run IDs, exact journal/screenshot paths, measured results, blockers and
   next dependency. No proof claim from source/build alone; human acceptance
   pending until observed. Do not delegate to subagents.
