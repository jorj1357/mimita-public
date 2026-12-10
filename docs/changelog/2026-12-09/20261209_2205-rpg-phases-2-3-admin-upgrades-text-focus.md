// 2026-12-09 22:05 UTC
/* purpose
* record RPG phase 2-3 work: admin password authority, admin target proof
* enabler, GUI text focus/search, and the Backspace held-weapon drop bind
* preserve build, run, event and decision evidence for review
* connect behavior to rule ids and specs
* this file DOES NOT claim human visual acceptance
* this file DOES NOT rewrite historical changelogs
*/

# RPG phase 2-3: admin auth, upgrade proof enabler, text focus/search

# Task

- Task ID: issue-f671d8d149fd (tasks rpg-admin-auth, rpg-upgrade-proofs,
  rpg-text-focus)
- Session ID: session-2cfb110e4d1b (agent rpg-phases-2-3)
- Owner: rpg-phases-2-3
- Focus: R-ADMIN-AUTH-01, R-UPGRADE-EXPLOSIVE-01/R-UPGRADE-HOMING-01 proof
  enabler, R-UI-TEXT-FOCUS-01, R-ITEM-DROP-01 Backspace bind
- Summary: Implemented the approved phase 2-3 handoff: server-owned admin
  password authority with a per-player attempt limit and access events; an
  admin/RPG-only `rpg_test_target` command that reuses living authored NPC
  bodies so the explosive and homing upgrades can be proved deterministically;
  a single `GuiTextFocus` owner for gameplay-window text fields, inventory
  case-insensitive name/id search with `inventory.ui.search`, and a gameplay
  Backspace drop for the held weapon.
- Status: implementation complete and runtime-proven on pinned generations for
  all four tasks; the env/config admin authority branch is code-reviewed (the
  loopback branch, rejection reasons, and rate limit are proven). Human visual
  acceptance of the search field is not claimed.
- Date, time, timezone: 2026-12-09T22:05:00+00:00
- Branch: current shared checkout branch
- Final commit: uncommitted working tree (no commit requested)

# Pre-existing changes

- The shared checkout already carried other agents' uncommitted changes
  (engine, GUI, networking, config, docs). They were preserved and compiled in
  the shared batch. This changelog owns only the files listed under Evidence.

# Requested behavior

- `R-ADMIN-AUTH-01`: `adminadmin <password>` elevates a non-host sender when the
  server enables password authority (`MIMITA_ADMIN_PASSWORD` over
  `config/network/admin.json`), the existing loopback dev gate still works,
  attempts are rate-limited per player, and the password is never logged.
- Admin/RPG target placement for deterministic upgrade proofs without a second
  spawn owner.
- Text focus priority terminal > chat > focused UI field > gameplay, inventory
  search by name/id, and Backspace drops the held weapon during gameplay.
- Handoff: `docs/handoffs/2026-12-09-rpg-phases-2-3-handoff.md`; user context
  `ctx-e762f4bc77fc`, approval `ctx-f5ed8fa9c5e3`.

# Decision record

## Change: server-owned admin password authority
- Problem and observed evidence: the only authority was the loopback
  `config/dev-superadmin.local.json` gate; there was no server-owned password
  for a non-local connection and no rejection/limit evidence. `R-ADMIN-AUTH-01`
  already specified the desired behavior.
- Options considered:
  1. Keep only the loopback gate - rejected: does not satisfy the rule for a
     server-owned authority and cannot work from another connection.
  2. Env override + committed disabled-by-default config + existing loopback
     gate, one decision point - chosen.
- Why this option: one authority function, no committed secret, the launch env
  can enable a real password without editing the repo, and the dev-loop path is
  unchanged.
- Falsifiable check: `rpg_admin_auth_v1` must show `admin.access.granted`
  (`source=loopback`), an accepted admin command, `admin.access.rejected`
  (`wrong_password`), and `admin.access.rejected` (`rate_limited`).
- Rollback: restore the previous single loopback check in
  `server-packet-chat.cpp`; the config file is inert while disabled.

## Change: deterministic admin target placement for upgrade proofs
- Problem and observed evidence: the explosive and homing upgrades were
  implemented but not proved because authored goblins were not reliably in
  front of the player at a known distance.
- Options considered:
  1. New spawn/placement packet or entity owner - rejected: duplicates the NPC
     spawn owner and packet surface.
  2. Admin/RPG command that moves existing living NPC bodies and mirrors them
     into the replicated map - chosen.
- Why this option: reuses the existing NPC body and replication owners, is
  gated by session admin access and RPG mode, and leaves no new spawn source.
- Falsifiable check: `rpg_upgrade_proofs_v1` must log `rpg.test_target.moved`,
  `weapon.explosion` with `npcs_hit >= 1`, and `weapon.projectile.steer` with
  `turn_rate_deg_s <= 240`; `rpg_upgrade_control_v1` must have no
  `weapon.explosion` before the upgrade is bought.
- Rollback: remove the command branch and the client terminal command.

## Change: one gameplay-window text focus owner and inventory search
- Problem and observed evidence: the inventory had category filters only; its
  own comment recorded free-text search as blocked on a HUD text focus owner.
  Typing into a window field had no owner priority against gameplay.
- Options considered:
  1. Let each window capture GLFW callbacks directly - rejected: multiple input
     owners and a stuck-key risk.
  2. One `GuiTextFocus` owner bound by the window renderer, delegating to the
     existing `uiTextInputHandleChar/Key` - chosen.
- Why this option: preserves terminal/chat priority, keeps one text-editing
  implementation, and lets a command prefill the same state the typed path uses.
- Falsifiable check: `rpg_inventory_search_v1` must show
  `inventory.ui.search` for `revolver`, a filtered
  `inventory.ui.selection`, `inventory.ui.closed` on the close button, and an
  empty query after reopening.
- Rollback: remove the field/owner and the `inventory_search` command; category
  filters remain.

## Change: Backspace drops the held weapon in gameplay
- Problem and observed evidence: the drop transaction and inventory Drop button
  existed, but no gameplay key bind dropped the held tool.
- Options considered:
  1. New drop packet/owner - rejected: the `item_drop` command already owns the
     one-copy transaction.
  2. Backspace edge in the gameplay input owner calling `item_drop
     <equippedWeaponId>` when no window/terminal/chat is open - chosen.
- Why this option: reuses the existing transaction and avoids a second drop
  path.
- Falsifiable check: an RPG run must log `rpg.item.dropped` with the equipped
  weapon id after the Backspace edge, and no drop while a window or chat owns
  input.
- Follow-up evidence and decision: the first proof runs showed the edge never
  fired because the client HUD gated on the server-owned
  `serverGamemodeState().matchMode` (not populated on the client) and then
  because the client mode string did not match. Decision: remove the client
  mode gate; the `item_drop` transaction already rejects unowned items, and the
  only required gates are no window/terminal/chat. Added a bounded
  `rpg.backspace.drop.requested` edge event so the next run is diagnosable.
  Falsifiable check: `rpg_backspace_drop_v1` on generation 1147 logs
  `rpg.backspace.drop.requested` and then `rpg.item.dropped
  item_id=swordsword`.
- Rollback: remove the edge, the edge event, and the agent key mapping.

# Evidence

- Builds: generation 1142 (attempt `game-dll-20261209T221709541227Z-9c66fb`)
  published the admin, text-focus, and target-enabler work; generation 1143
  (attempt `game-dll-20261209T223708183757Z-af4e6e`) published the explicit
  target anchor, Backspace polling edge, and agent key mapping; generation 1144
  (attempt `game-dll-20261209T224315985057Z-d91af3`) published the target
  token-count fix; generation 1146 (attempt
  `game-dll-20261209T231357078863Z-7b7154`) published the client Backspace gate
  fix; generation 1147 (attempt
  `game-dll-20261209T232316403288Z-72e938`) published the final drop-edge event
  and removed the client mode gate.
- Runs (pinned isolated):
  - `20261209_223203` generation 1142: `rpg_admin_auth_v1` PASS 5/5.
  - `20261209_223517` generation 1142: `rpg_inventory_search_v1` PASS 5/5.
  - `20261209_230853` generation 1144: `rpg_upgrade_proofs_v1` PASS 10/10
    (both purchases applied, `rpg.test_target.moved moved>=2`,
    `weapon.explosion npcs_hit=1`, `weapon.projectile.steer
    turn_rate_deg_s=240`).
  - `20261209_230959` generation 1144: `rpg_upgrade_control_v1` PASS 6/6
    (direct player-to-NPC damage, no `weapon.explosion`).
  - `20261209_233042` generation 1147: `rpg_backspace_drop_v1` PASS 2/2
    (`rpg.backspace.drop.requested` then `rpg.item.dropped item_id=swordsword`).
- Task proofs verified: `rpg-admin-auth`, `rpg-text-focus`,
  `rpg-upgrade-proofs`, `rpg-backspace-drop`.
- Specs updated: `R-ADMIN-AUTH-01` (networking.md, pre-existing),
  `R-UI-TEXT-FOCUS-01` (guiv2.md, added this activation).
- Scenarios: `devscripts/scenarios/rpg_admin_auth_v1.json`,
  `rpg_upgrade_proofs_v1.json`, `rpg_upgrade_control_v1.json`,
  `rpg_inventory_search_v1.json`, `rpg_backspace_drop_v1.json`.
- Coordination: `issue-f671d8d149fd`; resource evidence appended to
  `issue-97eab3566b98`.

# Validation

- `python devscripts/quality/test_dev_loop_scenario_contract.py`: 14 tests pass.
- `python devscripts/dev-loop.py --scenario-file <file> --scenario-explain`:
  each new scenario parses and lists its steps/assertions.
- `python devscripts/changelog.py --validate <this file>`: required.
- Not performed: human visual acceptance of the search field or a live
  non-loopback admin password.

# Residual and next steps

- Runtime-prove the env/config password authority branches; the loopback branch
  and rejection/limit reasons are the runnable dev path.
- Human visual acceptance of the inventory search field.
- The Backspace proof enables `rpg_profile_sharing 1` in its isolated run so the
  client profile reaches the server session; this is a test setup requirement,
  not a change to the drop transaction.
