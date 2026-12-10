# Handoff — RPG endless world done; admin auth, upgrade proofs, text focus/search (2026-12-09)

Tracker: `issue-f671d8d149fd`. Agent: `rpg-windows-shop-drops`.
Predecessor: `docs/handoffs/2026-12-08-rpg-windows-shop-drops-handoff.md`.
User context: `ctx-e762f4bc77fc` (approved endless world, admin auth via server
config, all three follow-ups in the proposed order).

## Completed in the preceding activation

- Shop result delivery + broadcast + idempotent replay + matrix scenario (gen
  1130, run 20261209_065531, 8/8).
- Floating window model + separate shop/inventory windows + pointer ownership
  (gen 1132, run 20261209_074759, 11/11).
- Inventory content: filters/selection/detail/equip dispatch (gen 1133, run
  20261209_075537, 8/8).
- Drop/pickup: one-copy session transaction, physical entity, touch pickup
  (gen 1136, run 20261209_082953, 7/7).
- **Endless RPG world (this activation, gen 1138):**
  `zombieTowerPartyWipeTick` was gated on `persistentNpcSpawns`, so a solo RPG
  death became a party wipe → results → countdown → respawn at a different
  authored spawn (run 20261209_073430). Now gated on `d.zombieTower`
  (`runMode`). Proof run 20261209_205738: exactly 2
  `network.mode.start stage=active` (server+client), no
  `zombie_tower.attempt-started`, no crash. Task `rpg-endless-world`, proof
  `task-proof-aa2314c38f9b` verified.
- Changelog: `docs/changelog/2026-12-09/20261209_0832-rpg-windows-shop-inventory-drops.md`.

## New blocker found (separate from endless world)

`issue-e584bcd29f13`: the authored shop F target is not registered on the
client. In runs 20261209_205315/205444/205603/205738 the player was teleported
to `(0,-62,2.3)`, 2 m from `shop_keeper` `(0,-60,1)`, and `interaction.key`
still logged `selected=false`; no `interaction.prompt.shown`. Run
20261209_073430 (gen 1131) did show the prompt once at t=50.6, so registration
can be late or revision-gated. Suspect
`WorldInteractionRuntime::syncIfChanged` running before
`MapConfigRegistry::interactions` is populated and never re-syncing because the
revision is unchanged. Not fixed; the shop *window* itself is proven via
`rpg_window open shop` and the predecessor proved `rpg.shop.open` on gen 1127.

## Phase 2 — admin auth + upgrade proofs (next)

### 2a. Server-owned admin password authority
Spec rule already written: `R-ADMIN-AUTH-01` in
`docs/specs/networking/networking.md` (search it). Implement:
- New committed example `config/network/admin.json`:
  `{ "enabled": false, "password": "" }` (no real secret).
- Loader precedence: `MIMITA_ADMIN_PASSWORD` env (non-empty → enabled) over the
  config file. Default disabled.
- In `src/network/server-packet-chat.cpp`, extend the `adminadmin` branch:
  if `serverAdminPasswordMatches(sock, supplied, reason)` (new helper: env,
  config, or the existing loopback `config/dev-superadmin.local.json` gate) →
  set `adminCommandsGranted/adminCommandsEnabled/adminCommandsInitialized` and
  emit `admin.access.granted`. On failure emit `admin.access.rejected` with
  `wrong_password|disabled|rate_limited`.
- Per-player attempt rate limit (e.g., 5 per 60 s) held in a file-local map;
  never log or echo the password. Update the usage text in
  `src/terminal/debug-commands.cpp`.
- Any-connection when enabled; session-bound grant. Do not commit a real
  password.

### 2b. Admin-gated target command (upgrade proof enabler)
Add `rpg_test_target <count> <distance_m>` to the same handler, after the admin
checks:
- Require `serverAdminAccessEnabled(it->second)` (host or granted admin).
- RPG only (`getServerMatchMode()`/`serverGamemodeState().matchMode == "rpg"`).
- Clamp count 1–4, distance 1–20.
- Reuse living authored goblins: iterate `npcs`, pick `health > 0`, and move up
  to N to `player.pos + horizontalForward*distance + right*offset`. Update
  `npc.pos`, `npc.vel`, `npc.body.pos`, `npc.body.vel` (body is authoritative;
  line ~1712 mirrors `sn.pos = n.body.pos`). No new spawn owner.
- Log `rpg.test_target.moved` with ids, positions and the requesting player.
- Ack the command.

### 2c. Upgrade proof scenario `rpg_upgrade_proofs_v1`
- Seed `data_profile gold 50000`; buy `shotgun_explosive` and `rocket_homing`
  with `rpg_buy` (server session profile owns them; proven path).
- Explosive: `rpg_test_target 2 3`, equip shotgun, `agent.aim` at the first
  target, `agent.weaponbutton primary 1/0` → assert server `weapon.explosion`
  with `npcs_hit >= 1` (the blast excludes the direct victim, so two targets).
- Homing: `rpg_test_target 1 15`, equip rocket launcher, aim, hold primary →
  assert `weapon.projectile.steer` with owner/projectile and turn rate <= 240.
- A/B control: repeat the shot before buying the upgrade and assert the event
  is absent, or run the control first, then buy and repeat.

## Phase 3 — text focus, inventory search, Backspace bind

- Add `R-UI-TEXT-FOCUS-01` to `docs/specs/gui/guiv2.md`: input priority
  terminal > chat > focused UI field > gameplay; click focuses, X/Escape
  unfocuses and closes; no stuck keys; typed chars reach only the field.
- Implement a small `GuiTextFocus` owner (new `src/gui/gui-text-focus.*` or
  inside `gui-window.*`): active window/field id, `handleChar`/`handleKey`
  delegating to `uiTextInputHandleChar`/`uiTextInputHandleKey`.
- Find the GLFW char/key callback path (terminal/chat already capture input).
  Route to the focus owner only when a gameplay window field is focused and
  terminal/chat are closed. Keep the single input owner.
- Inventory UI: search field via `uiTextInputRender`; case-insensitive substring
  over display name and item id; stable sort; `inventory.ui.search` sampled
  event; clear on close. Category filters stay.
- Deterministic test path: add `agent.type <text>` (feeds the char handler) or
  an `inventory_search <text>` command; prove filtered selection.
- Backspace drop: in the gameplay input owner, on a Backspace edge when no
  window/terminal/chat is open, execute `item_drop <held weapon id>` (the held
  weapon from `equippedWeaponId`/registry slot). Proof: `rpg.item.dropped` with
  the held weapon id.

## Rules in force

- One approved build at a time; build note before compiler edits; delegate the
  build wait to a background observer; regenerate
  `python devscripts/packet_registry_codegen.py` after any packet-referencing
  source edit and confirm `--check` green immediately before sealing.
- Proofs only when no build is queued/publishing; pinned isolated runs; good
  and bad events from the exact run journal.
- The host has been intermittently saturated (98% CPU, 114 MB free); a build
  can time out in `changed_source_preflight` with `compiled: 0`. Retry when
  free memory is healthy; record the postmortem cause.
- Do not start a second dev-loop; an unrelated run `20261209_065040_01` is not
  ours.

## State at handoff

- Published generation: **1138** (endless-world gate). Lane idle.
- Uncommitted but published sources: the whole shop/window/inventory/drop work
  plus `server-gamemode.cpp`; scenarios and docs are uncommitted.
- Tasks/proofs verified: `rpg-shop-transaction`, `rpg-window-model`,
  `rpg-inventory-ui`, `rpg-item-drop`, `rpg-endless-world`.
- Open issues: `issue-e584bcd29f13` (interaction registration),
  `issue-8e6813073ea0` (approval policy; duplicate closed),
  `issue-79cacd8c85d9` (cold link, fixed by a later cold publish).
