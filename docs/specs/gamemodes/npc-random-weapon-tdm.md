# NPC Random Weapon TDM

**Status:** target behavior; implementation and live proof are tracked in
`issue-2b0780a4d20c`.
**Purpose:** define a TDM-like mode where each NPC independently holds a random
legal weapon for a random fixed-tick interval, with the policy authored in
Luau.
**Does not:** redesign melee combat or duplicate weapon execution, ammunition,
cooldown, damage, or replication in a script.

## Decision log

- **2026-12-13 — Lua owns the mode-specific NPC weapon choice and schedule.**
  The requested mode must be a selectable entry in the canonical gamemode
  masterlist. Each NPC chooses independently, keeps its weapon for a duration
  from 1 through 999 simulation ticks, and then chooses again. Native code
  remains the authority for legal equipment and weapon execution. This isolates
  the mode's authored policy from the separately tracked melee redesign.
  Context: `issue-2b0780a4d20c`.

## Mode identity and shared rules

- Proposed stable ID: `tdm_random_weapon`.
- Proposed display name: `Random Weapon TDM`.
- Reuse the shared TDM match lifecycle, team scoring, spawn, respawn, map,
  results, and human-player weapon policy. The new mode must not fork a second
  match manager or add an ID-specific native lifecycle branch.
- The canonical gamemode masterlist is the source for mode registration and
  discovery. The selected mode declares its Luau script/package identity in a
  generic, validated mode-script binding supported by the shared script host.
- NPCs retain the mode's resolved legal weapon inventory. The script may only
  select a weapon in that inventory. If “every weapon” cannot be represented by
  the resolved legal catalog, the catalog/API gap is an implementation blocker;
  do not silently hardcode a partial list or bypass weapon-set restrictions.
- Human players keep the existing TDM loadout and weapon-selection behavior.

## Rule `R-LUAU-NPC-WEAPON-ROTATION-01`

**Owner:** mode-authored Luau policy; native NPC equipment and combat owners
validate and apply each selection.

### Selection and timing

1. On first observation of each living NPC in an active match, Luau chooses one
   usable weapon uniformly from that NPC's resolved legal weapon inventory and
   chooses an independent integer hold duration uniformly from `[1, 999]`
   simulation ticks.
2. Track state by stable NPC identity (and spawn generation if available),
   never one shared timer for the roster. Distinct NPCs may coincidentally draw
   the same weapon or duration; their schedules remain independent.
3. Keep the chosen weapon until the NPC's due tick. Intermediate tick callbacks
   must not reselect or re-equip it. At expiry, choose the next legal weapon and
   a new independent duration. A repeated weapon is allowed when the random
   selection produces it; it must still receive a new duration.
4. Selection and due ticks use the authoritative simulation tick, not wall
   time, render frames, callback count, or elapsed seconds. The initial choice
   begins at the first active-mode tick for that NPC. A newly spawned NPC
   begins its own cycle on its first active tick.
5. Dead, removed, or replaced NPC state is discarded. Respawned/reused identity
   must not inherit a prior generation's pending due tick. A temporary inability
   to equip must preserve native state and retry or report rejection; it must
   not silently extend the authored interval or replenish ammo.
6. Luau policy may request an equip-only operation. It must preserve each
   weapon runtime's ammo, reload state, and fire cooldown. It must use the
   existing native NPC switch function and ordinary weapon legality checks.
   Calling `npc.set_loadout` on each rotation is not an acceptable substitute
   if it resets weapon runtimes.
7. The scheduler and mode-script binding are generic engine capabilities. The
   script host remains server-authoritative and applies normal script budgets,
   failure containment, revision pinning, and safe reload boundaries.

### Randomness

Weapon and duration draws use an independent per-NPC script stream. The stream
must not consume the NPC combat-aim or movement RNG stream. Given the same
script revision, match seed, NPC spawn identity, and tick history, choices are
reproducible for replay and diagnosis. Uniformity is over the legal usable
weapon IDs and integer durations; no hidden weapon weighting is applied by this
mode.

## Required Luau surface and native boundary

The current API inventory includes server `world.find_actors` and
`npc.set_loadout`, but this mode requires additional audited operations unless
equivalent existing interfaces are found during implementation:

- read the authoritative fixed tick and active mode/script identity;
- query each NPC's spawn generation and resolved legal usable weapon IDs;
- equip one already-owned legal weapon through the native NPC switch owner,
  without rebuilding its loadout or ammo runtimes;
- emit a structured selection record with the script revision, NPC identity,
  chosen weapon, selection tick, hold duration, and due tick.

All new operations require registry entries in
`config/luau/capabilities.json`, generated API documentation, source-to-binding
coverage, and positive and negative controls. If an equivalent reviewed API
already exists, reuse it and record the exact owner and consumer instead of
adding a duplicate.

## Evidence contract

Use the root dev-loop and a pinned live mode run. Do not treat script load,
build success, or a synthetic Lua test as proof of gameplay.

### Good events

| Event | Required fields | Proves |
|---|---|---|
| `luau.npc.weapon_rotation.selected` | `mode_id`, `script_id`, `script_revision`, `npc_id`, `npc_generation`, `weapon_id`, `selection_tick`, `hold_ticks`, `due_tick`, `cause_event_id` | A live per-NPC selection with an independently bounded schedule |
| Existing native NPC weapon-switch event | `npc_id`, `npc_generation`, `weapon_id`, `tick`, `cause_event_id` | Native owner actually applied the requested legal weapon |
| Existing weapon fire/ammo events | `npc_id`, `weapon_id`, `tick`, ammo/cooldown result | The selected weapon proceeds through normal combat rules |

The event registry may choose canonical event names during implementation;
the fields, causal link, and proof meaning above are required.

### Bad events

- Selection or equip for an unknown, disabled, or mode-illegal weapon.
- Any duration outside inclusive `[1,999]`, or a due tick not equal to
  `selection_tick + hold_ticks`.
- Reselection before the actor's due tick, a stale selection after despawn, or
  one NPC inheriting another NPC's timer.
- Loadout/equip resetting ammo or reload state, bypassing cooldown, or taking a
  second weapon-switch path.
- Mode-specific NPC choice logic in C++, client-authoritative selection, a
  script error that stalls the server, or an unbounded per-tick actor scan.

### Live acceptance

- Select the mode from the normal gamemode list and start a TDM-like match.
- Observe at least three NPC IDs over multiple rotations in one pinned run.
- For each NPC, verify selection and actual equip IDs match, the active weapon
  is unchanged before expiry, each hold is within `[1,999]` ticks, and the
  switch occurs on its due tick.
- Verify the legal weapon catalog includes every weapon promised by the mode;
  verify native ammo, reload, cooldown, firing, damage, and replication remain
  authoritative.
- Exclude spawn/setup events from the experiment window and match all records
  by NPC ID, spawn generation, and causal event ID.
- Mutate the script to use one fixed shared weapon or timer. The relevant
  scenario assertion must fail; restore the script and pass again.
- Record build, script hash, generation, run ID, journal path, mode ID, NPC
  count, tick-rate window, server performance, and any missing observation.
- Human review separately confirms the mode is fun to fight in. This proof does
  not claim melee redesign or human acceptance.
