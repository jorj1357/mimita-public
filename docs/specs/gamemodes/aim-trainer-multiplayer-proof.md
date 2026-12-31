# Multiplayer Aim Trainer proof contract

Companion to [the trainer spec](aim-trainer-multiplayer.md).
Issue `issue-61d8a9f0c427`. This is a planned proof matrix, not a record of
passing tests. The agent expanding the issue must map every row to an owner,
scenario and actual journal evidence. An uncovered row remains unproven.

## How to read the events

GUI events include `gui.rendered` (bounded edge sample), `gui.button.clicked`,
`gui.checkbox.toggled`, `gui.slider.changed`, `gui.text_input.changed` and
`gui.window.cursor_mode`. Authority events use `luau.session.*`; tool, action,
query, projectile, grapple and presentation owner events use `luau.tool.*`;
metrics/feedback/load use `luau.metrics.*`; damage reuses
`server.damage.*`/`combat.hit.resolved`/`luau.combat.hit`/`weapon.shot.hit` and
projectiles reuse `server.projectile.*`. Creation-owned observations
(`aim.mode.*`, `aim.target.*`, `aim.score.changed`, `aim.respawned`,
`aim.npc.configured/policy/action`, `aim.gui.menu_changed`, `aim.session.cleaned`)
are emitted as `luau.script.event` with `producer=luau_script`; scripts cannot
emit reserved native prefixes or impersonate authority. The owner emits facts
after applying the operation. A script printing its intention does not prove
the operation happened. Proof rows below use the canonical names; proposed
`aim.settings.*`/`aim.gui.rendered`/`aim.gui.activated`/`aim.input.context`
map to the native session/GUI events described in the spec event split.

Each event carries the applicable session, arena, actor/client, server tick,
action or request ID, and settings revision. Join client and server journals
by these identifiers. Record build generation/hash, run ID, PIDs, journal paths,
scenario configuration and expected/observed values in the proof report.
Use edge events and bounded samples in normal play. Enable a short, bounded
per-tick capture for deterministic checks, with start/end, sample count and
dropped-event counters. Never log passwords or raw private input streams.
Missing events, dropped samples in a required window, or mismatched identity
fail the proof. Absence of a bad event alone is insufficient.

## Session, menu and authority

| Check | Required event chain | Pass condition and negative case |
|---|---|---|
| P01 Open menu | `gui.rendered` with widget rect and frame, `gui.button.clicked`/`gui.widget.focus`, `luau.script.event` `aim.gui.menu_changed` | Human sees and presses the screen button. Menu becomes visible once. Click outside does nothing. Capture before/after images. |
| P02 Close and input | `gui.button.clicked`/`gui.widget.focus`, `gui.window.cursor_mode`, `luau.script.event` `aim.gui.menu_changed`/`aim.input.context` | Closing restores gameplay input and cursor capture. Opening releases capture. Repeat with normalized keyboard/controller activation. |
| P03 Controls | `gui.checkbox.toggled`, `gui.slider.changed`, `gui.text_input.changed`, `luau.session.request.received/applied/rejected` | Displayed values match interaction. Dragging a slider cannot apply duplicate changes or exceed validated bounds. |
| P04 Host changes | `luau.session.request.received`, `luau.session.request.applied`, `luau.session.state.received` | Host changes friendly fire, NPC settings and allowed tools. A second client and late joiner receive the same revision. |
| P05 Denied changes | `luau.session.request.rejected` with reason and request, `luau.session.state.received` or unchanged-revision sample | Non-host, invalid value and stale revision are rejected. No applied event or state change for those requests. |
| P06 Join | Existing `network.server.join.validated` and acceptance/rejection events, `luau.session.joined` | Correct password joins, wrong password fails. Public join works when protection is off. No password appears in journals or replicated settings. |
| P07 Isolation | `luau.session.request/state`, `luau.script.event` `aim.arena.assigned`/`aim.target.sample`/`aim.score.changed`, per-player entity/snapshot visibility evidence | Exercise all-shared, all-private and mixed group/private assignments. Shared actors agree across clients; private actions leave other arenas unchanged. |
| P08 Mode choice | `luau.session.request.received/applied`, `luau.script.event` `aim.mode.requested`/`aim.mode.started` | Two players select different modes independently. Each receives their own accepted mode and settings. |
| P09 Host override vote | `luau.session.vote.opened`, `luau.session.vote.cast`, `luau.session.vote.resolved`, `luau.session.request.applied` or rejection | Host proposes force, eligible players vote against or for it, server applies the agreed rule once. Test duplicate votes, ties, timeout and disconnect after voting. Policy: non-host simple majority, 15 s, tie keeps host proposal. |
| P10 Host departure | `luau.session.role_changed`, `luau.session.request.rejected` | Policy: freeze shared settings, server continues, no automatic promotion; departed host request rejected; reconnect gets freshly verified rights. |

## Practice and NPCs

| Check | Required event chain | Pass condition and negative case |
|---|---|---|
| P11 Strafe and respawn | `luau.script.event` `aim.npc.configured`/`aim.target.sample`/`aim.respawned`, `luau.actor.spawn/remove` | One-NPC duel respawns on the assigned opposite side after elimination. Record death/spawn ticks, count and position. Repeated deaths never produce duplicate NPCs. |
| P12 NPC settings | `luau.session.state.received`, `luau.script.event` `aim.npc.configured`, `luau.tool.action`/`luau.script.event` `aim.npc.action` | Change count, health, aim error, attack frequency, loadout and motion profile. Compare effective values and observed attack intervals to settings. Disabled attacks produce zero accepted attacks. |
| P13 Strafe policies | `luau.script.event` `aim.npc.policy`/`aim.npc.action`/`aim.target.sample`, `luau.tool.action` | Left/right reverses on schedule. Mirror and anti-mirror respond in opposite directions after the configured delay. Check actual displacement, not only requested input. |
| P14 Target placement | `luau.script.event` `aim.target.spawned`/`aim.target.sample`, native part spawn | Seeded spheres appear on the wall near the configured 50 m distance, with actual radii and count. Repeating the seed reproduces initial positions. |
| P15 Target movement | `luau.script.event` `aim.target.sample`, `aim.target.bounds_violation` on failure | Exercise X, Y and Z individually and together. Disabled axes stay fixed; whole sphere radius stays inside bounds at reversals (center inset by radius). Check stationary targets too. |
| P16 Scores and rifle | `luau.script.event` `aim.score.changed`, native accepted action and damage events (`weapon.shot.hit`/`server.damage.applied`/`luau.combat.hit`) | Existing FFA rifle works in target practice. One accepted hit yields one score update for its owner. Misses and other players cannot add hits. |

## Beam, scope and projectile

| Check | Required event chain | Pass condition and negative case |
|---|---|---|
| P17 Beam geometry | `luau.tool.beam.sample`, `luau.tool.beam.rendered` | Compare accepted camera origin/forward, first contact and visible endpoints. Test standing, crouching and obstruction. Visual width has no collision radius. |
| P18 Beam accounting | `luau.tool.beam.sample`, native damage result, `luau.tool.beam.duplicate_damage`/`mismatch` on failure | N held intersecting ticks cause N damage to first NPC and consume N clip ammo. Second aligned NPC takes zero. Clip/reserve start 999999. Release stops damage. Misses also consume one ammo per held tick and deal no damage. No render-frame extra damage. |
| P19 Scope action | `luau.tool.scope.changed`, `luau.tool.modifiers`, existing camera/motion samples | Normalized scope action immediately applies 0.5 FOV, sensitivity and max-speed scales. Check actual client presentation and server movement. Unscoping restores values. |
| P20 Scope charge | `luau.tool.scope.charged`, `luau.tool.scope.fired`, native damage result | Check ticks 0, 1, 59 and 60. Full charge first occurs at 60 scoped ticks. Firing resets to 0 on that tick and charging resumes. Unscoping clears charge to zero. Client render rate cannot advance charge. |
| P21 Scope damage | `luau.tool.scope.fired` with charge and region, native damage result | Unscoped fire uses 15 body or 45 head. Full charge uses 75 body or 225 head. Partial values follow the authored curve. Player and NPC produce the same results. |
| P22 View punch | `luau.tool.view_punch` with cause and client, native damage/action event | Firing and taking damage show the intended local punch once. A rejected shot causes no punch. Verify on the visible client. |
| P23 Bow input | `luau.tool.bow.charged`, `luau.tool.bow.fired`, `luau.tool.modifiers` | Hold normalized fire, release once. One-tick and 60-tick charges produce 10 and 50 m/s. FOV stays at 1.0 and movement at 0.5 while charging. Clip 999, reserve 9999. Cancel on unequip/switch/death. |
| P24 Projectile geometry | `luau.tool.projectile.created`, `luau.tool.projectile.contact`, `luau.tool.projectile.rendered` | Gravity changes trajectory. Swept collision uses the same radius and pose as the visible sphere. Test edge contact, fast travel and a near miss. Record reconciliation error. |
| P25 Projectile result | `luau.tool.projectile.resolved`, native damage result, `luau.tool.projectile.expired` | First contact sticks to actor/world, applies at most one damage event and expires after 60 presentation ticks. Body 20–80 and head 50–200. No later contact damages again. |
| P26 Grapple contact | `luau.tool.grapple.attached`, `luau.tool.grapple.rendered` | Physical hook contacts an actor or world and attaches immediately on first contact. Visible hook and connecting rod follow the same anchor. |
| P27 Grapple pull | `luau.tool.grapple.pull`, `luau.tool.grapple.released`, `luau.tool.modifiers` | Actual speed stays at or below configured 50 m/s default. Moving anchor follows contact. Release, death, removal and invalid anchor stop pull and clean visuals. |
| P28 NPC tool parity | `luau.tool.action` (`actor_kind=npc`) linked to same tool, contact and damage events as a player, `luau.script.event` `aim.npc.action` | Repeat beam, rifle, scoped charge, bow and grapple checks for an NPC. Compare identical accepted inputs and settings. No separate damage path. |

## Feedback, authoring and scale

| Check | Required event chain | Pass condition and negative case |
|---|---|---|
| P29 Smoothness | `luau.metrics.window` with sample count, angular velocity, velocity change and gaps | Known smooth and jittery traces produce expected ordered values in stated units. Different render rates yield equivalent fixed-tick results. Exclude punch and invalid gaps. |
| P30 Feedback sharing | `luau.metrics.feedback.created`, `luau.metrics.feedback.shared`, `luau.metrics.feedback.received` | Feedback stays private until the player explicitly shares a selected window; sharing is revocable and only the selected result is shared. Denied access exposes no private samples. |
| P31 Creator workflow | `luau.script.loaded`, `luau.script.reloaded`, `luau.script.event` `aim.mode.started` | Edit the menu and tool settings in Map Editor, save, reload and play the exact revision. Fork a tool into another creation. Invalid script retains the last valid version. |
| P32 Capacity | `luau.metrics.load.window` with participant count, tick p50/p95/p99, bandwidth, memory, errors and dropped samples | Stage loads through 100 participants with declared hardware and mode mix. Record sample duration and budgets. Compare shared, private and mixed load. No 100-player claim without a measured run. |
| P33 Cleanup and failure | `luau.script.failed` or expected rejection, `luau.session.cleaned`/`luau.script.event` `aim.session.cleaned`, `luau.script.event` `aim.mode.started` | Reload, disconnect, change mode and stop the creation. No orphan targets, projectiles, grabs or permissions. A rejected action leaves other sessions working. |

## Required evidence report

For every P row record the rule ID, exact scenario and inputs, owner functions,
expected and observed values, event IDs and counts, client/server journal paths,
run and artifact identity, screenshot paths where applicable, and pass/fail or
unproven. Include failure-path samples. A source audit or build alone cannot
pass a runtime row. Human GUI acceptance requires a real visible client and
the creator pressing the controls. Automated input is supplementary evidence.
