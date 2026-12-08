// 2026-11-29
/* purpose
* one consolidated, ordered plan for the whole RPG vertical the user asked for
* map every requested subsystem to its owning spec, owner, slice and status
* list the real gaps (missing specs) and the immediate next actions
* this file DOES NOT define new gameplay behavior; existing specs stay authoritative
* this file DOES NOT own NPC movement, which is another agent's work
*/

# RPG vertical — consolidated execution plan

**Status:** Owner/spec index. `issue-f671d8d149fd` is the canonical
implementation queue and dependency order; this document routes desired
outcomes to owner specs and does not defer target behavior.
**Tracker issue:** `issue-f671d8d149fd` (append-only discussion and evidence).
**Author:** `rocket-rl-parity`, 2026-11-29. Companion to
[`rpg.md`](rpg.md) (authoritative RPG direction) and the specs linked below.

This document exists because the user asked to plan "the entire all the things
relating to RPG" in one place. Before this file the plan was split across the
tracker issue, `rpg.md`, `docs/specs/creators/monster-authoring.md`,
`docs/specs/data-saving/rpg-world-profile-sync.md`, `docs/specs/world-projects/`,
`docs/specs/entity-editor/`, and a 2026-11-29 handoff. This file is the single
owner index; it does not replace those specs. Current priority, task assignment,
dependencies, source paths, and proof status live in the tracker issue so any
available agent can claim the next unblocked task.

## How to use this file

1. Claim the next unblocked task in `issue-f671d8d149fd`; its dependency graph
   is the current execution order.
2. Read the owner spec(s) listed for that slice before editing code.
3. Take an edit lease and record activity with `agent-coord.py`.
4. Prove the slice with a pinned dev-loop run and its `events.jsonl`; a build is
   not behavior proof.
5. Append evidence and any gap to the tracker issue.

## Ownership boundaries (do not cross)

- **NPC movement, knockback tuning, stationary/jitter fixes:** `horde-npc-stationary-fix`
  and related movement agents. The user explicitly said "another agent fixes npc
  movement". This plan does not own it; RPG monsters reuse whatever movement the
  NPC owner provides.
- **`src/rpg/*`, `src/terminal/rpg-profile-commands.cpp`, profile storage:**
  `rpg-data-saving-implementation`.
- **Shared config (`config/roles.json`, `config/weaponsets.json`,
  `config/actor-presets/*`, `config/weapons/*`):** lease before editing; goblin
  data is already landed by `rpg-mode-plan`.
- **Map loaders and Payload mode:** currently leased by the payload agent.

## Locked decisions (already agreed on the tracker issue)

These came from the user and are recorded on `issue-f671d8d149fd`; treat them as
fixed unless the user changes them.

1. **One world root per user.** RPG progress lives under the per-user world
   project root (`%LOCALAPPDATA%/Mimita/WorldProjects/<project>/profiles/<account>.json`,
   or a `MIMITA_WORLD_PROJECTS` override), keyed `world--player`. The checkout
   `userdata/` must stop being the home; a fresh clone must not overwrite a
   world.
2. **Server-authoritative rewards.** The server counts kills from its own damage
   events and writes gold/XP. No client claims and no sanity heuristics. Solo is
   the same architecture with one client.
3. **Admin-gated manual edits.** Editing gold/XP/items by hand requires host plus
   the password in `config/dev-superadmin.local.json`, journaled with actor and
   delta. Not a hardcoded password.
4. **Dropped tool is a real world entity.** One authoritative drop event, then
   roughly 1 Hz authoritative position replication reusing the physical object
   system; pickup on contact conserves the item.
5. **NPC emotions are a fixed list** (`calm`, `friendly`, `angry`, `scared`) with
   per-emotion line pools in the actor preset and an optional ambient random-JSON
   line. Rate-limited.
6. **Per-world overrides win** over shipped defaults; adding a field preserves
   existing values; a fork explicitly chooses inherit vs reset.
7. **Luau is a cross-cutting authoring layer, with dependency and sandbox
   review.** Use Luau to compose authored monster behavior, animation/weapon
   references, spawn rules, zone behavior, and existing effect recipes through
   registered owners. It is not merely a final optional slice. A capability
   that does not exist in C++ must first be added once to its proper owner and
   registered; new content combinations should not need a C++ edit. Project
   JSON remains appropriate for stable numeric configuration and asset
   references. Unapproved shared/downloaded scripts remain denied.

## Historical implementation snapshot (2026-11-29)

Every phrase the user named, its owner, and current status.

| User ask | Owner spec | Slice | Status |
|---|---|---|---|
| Data storage / world scope | `docs/specs/data-saving/rpg-world-profile-sync.md`, `docs/specs/world-projects/world-projects.md` | 0 | In progress (`rpg-data-saving-implementation`) |
| Data saving (local + server) | same | 0 | In progress; prototype path disagrees with locked decision |
| Map editor, world authoring | `docs/specs/entity-editor/entity-editor.md`, `docs/specs/world-projects/` | 2 | Spec exists; RPG placement not wired |
| Skybox / fog / rain / lighting / day-night | `docs/specs/visuals/map-environment-authoring.md` | 2 | Spec written 2026-11-29; not implemented |
| Monster in-game, animations, weapons | `docs/specs/creators/monster-authoring.md`, `docs/specs/animations/animation-editor.md`, `docs/specs/animations/animation-and-weapon-pose-editor.md`, `docs/specs/creators/model-and-texture-editor.md` | 1 | Data landed; spawn + look pending; editor specs now carry evidence contracts |
| Per-world appearance/animation/material/preset overrides | `docs/specs/world-projects/world-overrides.md` | 1/2 | Spec written 2026-11-29; not implemented |
| Weapon effects | `docs/specs/effects/effects.md`, `docs/specs/weapons/weapons.md` | 1/2 | Effects owner exists; how authored weapon effects bind to active frames still needs a short spec |
| Shop GUI | `docs/specs/creators/npc-dialogue-and-shop.md`, `docs/specs/gui/inventory.md` | 3 | Specs written 2026-11-29; not implemented |
| Interact to open | `docs/specs/creators/npc-dialogue-and-shop.md`, `src/interaction/` | 3 | Press/hold prompt exists; RPG action wiring pending |
| Backspace to drop a tool | `docs/specs/creators/npc-dialogue-and-shop.md`, profile owner | 4 | Spec written; not built |
| Touch a tool to pick it up | `docs/specs/creators/npc-dialogue-and-shop.md`, profile owner | 4 | Spec written; not built |
| NPC chat by emotion / random JSON | `docs/specs/creators/npc-dialogue-and-shop.md`, `issue-761c7ed90bd5`, `src/gui/hud/chat-bubble.cpp` | 5 | Spec written 2026-11-29; not implemented |
| Solid colors / wood PNG over blocks / N material layers with UV | `docs/specs/creators/materials-and-surface-sounds.md` | 2 | Spec written 2026-11-29; not implemented |
| Surface footstep sounds | `docs/specs/creators/materials-and-surface-sounds.md`, `src/audio/audio.cpp` | 6 | Spec written; generic walk1-4 only in code |
| Luau server/client scripts, trigger volumes, skybox change | `docs/specs/mods/luau-scripting.md` (DRAFT; dependency and sandbox review pending) | 7 | User-selected direction; runtime not implemented; security and build proof pending |
| NPC movement | `docs/architecture/player-npc-systems/npc-movement.md` | — | Another agent; out of scope |

## Slices

Each slice: goal, owner spec, primary paths, acceptance, proof. Status is as of
2026-11-29 and must be re-verified from the issue before relying on it.

### Slice 0 — Data model and authority (foundation; blocks slices 3, 4)

- **Goal:** world-scoped, versioned RPG profile (gold, XP, inventory,
  playtime) with one owner; local editable test file kept separate from the
  server-owned accepted profile; atomic save/load off the 60 Hz tick.
- **Spec:** `docs/specs/data-saving/rpg-world-profile-sync.md` (+ `data-saving.md`).
- **Paths:** `src/rpg/*`, `src/terminal/rpg-profile-commands.cpp`.
- **Open reconciliation:** the spec's prototype path is
  `userdata/rpg-profiles/<world>--<player>.json`; the locked decision wants the
  per-user world-project root. The storage owner must move it and stop
  `userdata/` from being the home (also `gitignore` it).
- **Acceptance:** save → restart → identical revision; edited test file changes
  the next local load and is labeled unverified; two clients see each other's
  server revision; replayed event applies once.
- **Proof:** paired journals naming operation, file path, revision, tick.

### Slice 1 — Authored goblin monster and combat loop

- **Goal:** an authored monster (per-part color, claws weapon + hitboxes,
  idle/walk/attack/hurt clips, active-phase red tint, hurt + ragdoll death with
  blood, editable damage and speed) that pays gold/XP on death.
- **Spec:** `docs/specs/creators/monster-authoring.md`,
  `docs/specs/animations/`, `docs/specs/actor-presets/actor-presets.md`.
- **Landed (data only):** `config/weapons/monster_goblin_claws/config.json`,
  `config/actor-presets/goblin.json`, weapon set 34 `goblin`, role `goblin`.
- **Blocked on:** making role `goblin` spawnable without changing a live mode
  (mode role block with `team_roster`, or a preset-aware spawn request).
- **Failed attempts (do not repeat):** runs `20261129_191307` (mode 61) and
  `20261129_191505` (launch mode 75, `goblin_test`); see the handoff for the
  exact negative evidence.
- **Remaining:** per-part solid color (avatar binds one atlas texture today),
  active-phase tint exposed from the melee owner, ragdoll death + blood, kill
  reward wiring to slice 0.
- **Proof:** pinned run journal shows spawn with preset `goblin`, claws weapon
  id, walk, an attack that damages the player, death by ragdoll with blood, and
  a gold/XP delta.

### Slice 2 — Authoring surface (world, map, skybox, materials)

- **Goal:** author world geometry and appearance in-game: GLB/block parity,
  per-part color, layered material overlays with UV scale/rotation, skybox/fog/
  lights, spawn volumes.
- **Spec:** `docs/specs/entity-editor/entity-editor.md`,
  `docs/specs/world-projects/`, `docs/specs/avatar/avatar-editor.md` (image
  handling to reuse), plus the 2026-11-29 gap specs
  `docs/specs/visuals/map-environment-authoring.md` and
  `docs/specs/creators/materials-and-surface-sounds.md`.
- **Gaps now covered by specs:** skybox/fog/rain/lighting/day-night authoring and
  the shared material/surface model. RPG weapon-effect binding to authored active
  frames is the one remaining thin area; extend `docs/specs/effects/effects.md`
  rather than creating a new effects owner.
- **Acceptance:** author a wooden block (brown base + wood PNG overlay, adjusted
  UV), a skybox, and a monster spawn volume; save; reload; appearance persists.

### Slice 3 — Interact → inventory → shop

- **Goal:** interact opens a 2D shop/inventory GUI; purchases spend gold and
  grant items through the slice 0 profile owner, replicating to session members.
- **Spec:** `docs/specs/creators/npc-dialogue-and-shop.md`, `src/interaction/`
  (press/hold prompt exists), inventory issue `issue-e1bed8c25516`,
  `docs/specs/gui/guiv2.md`.
- **Gap closed 2026-11-29:** the shop GUI, purchase authority, and interact
  routing are specified in `npc-dialogue-and-shop.md`; reuse the GUI v2 owner, do
  not create a parallel UI system.
- **Acceptance:** interact near a shop opens it; buying deducts gold, adds the
  item, and persists and replicates; insufficient funds is rejected visibly.

### Slice 4 — Drop and pickup as a world entity

- **Goal:** backspace drops the held tool as a real world entity; touching it
  picks it up; item count is conserved across drop, pickup, and reconnect.
- **Spec:** `docs/specs/creators/npc-dialogue-and-shop.md`, physical object
  system + slice 0 owner; `docs/specs/networking/`.
- **Behavior:** one authoritative drop event, then ~1 Hz authoritative position
  replication; pickup on contact is a profile-owner transaction.
- **Acceptance:** drop → item leaves inventory and spawns at the drop position;
  touch → item re-enters inventory; reconnect → no duplication or loss.

### Slice 5 — NPC chat and emotions

- **Goal:** NPCs speak from per-emotion line pools (fixed list) and/or an
  ambient random-JSON line, rate-limited.
- **Spec:** `docs/specs/creators/npc-dialogue-and-shop.md`,
  `issue-761c7ed90bd5`, `src/gui/hud/chat-bubble.cpp`,
  `docs/specs/ingame-chat/ingame-chat.md`.
- **Acceptance:** two presets with different emotion selection produce different
  lines; ambient chatter is rate-limited; no LLM dependency required.

### Slice 6 — Material surface footstep sounds

- **Goal:** footsteps reflect the surface under the foot (wood, metal, plastic),
  optionally layered over the default walk sound.
- **Spec:** `docs/specs/creators/materials-and-surface-sounds.md`, audio
  contract `docs/architecture/live-development/hot-audio-contract.md`,
  `src/audio/audio.cpp` (`playRandomFootstep`).
- **Acceptance:** walking on a wood-material surface plays the wood set; default
  remains on unmapped surfaces.

### Slice 7 — Luau capability integration and RPG composition

- **Goal:** authored server and client scripts; server scripts run authoritatively
  and emit events, client scripts run locally for VFX; trigger volumes fire
  `onTouch` on the intersecting tick; expose reviewed capabilities for spawn,
  profile transactions, skybox, sounds, VFX, actor behavior, and weapon/effect
  composition. Client scripts may request presentation, never claim authoritative
  damage, spawning, or rewards. Reuse this surface for RPG content and other
  modes rather than creating a parallel RPG scripting runtime.
- **Spec:** `docs/specs/mods/luau-scripting.md` (DRAFT; good/bad event contract,
  sandbox caps, capability API, approval).
- **Current implementation evidence:** the Luau compiler/runtime harness and
  in-process execution path exist (`src/luau/luau-runtime.cpp`), and the
  code-editor/project source path exists. The spec records generation 1030
  proof for arithmetic, malformed-source rejection, and runaway-loop
  interruption. That does not prove world-authoring APIs, event-driven live
  reload, the actor/package lifecycle, or gameplay authority bindings. Verify
  current dependency/build records before any native dependency work.
- **Remaining prerequisites:** capability-owner review and hostile-script/
  sandbox acceptance for each newly exposed API. Shared or downloaded scripts
  still require explicit pinned-revision approval and may not execute as native
  binaries.
- **Acceptance:** one script fires `onTouch` from a trigger volume and changes
  the client skybox; a project-defined goblin resolves its rig, clips, sounds,
  weapon/effect references, behavior, and spawn rules; server and client scripts
  are visibly distinct; invalid or incompatible content is rejected as one
  project revision.

### 2026-12-07 creator direction — compose the RPG roster from reusable parts

The target creator can make an actor from a reusable rig or primitive parts,
assign per-part materials, origin and attachment transforms, add a weapon and
hit volume, author idle/walk/attack/hurt/death clips, bind sounds and effect
recipes, and select movement/combat tuning. A goblin should be expressible as
project-owned content and behavior that references these stable assets and
registered game capabilities. The in-game editors remain available for visual
work such as posing, per-tick animation preview, camera orbit, keyframe editing,
mesh/face painting, and live transform dragging; they edit the same project
revision as scripts.

Lua is the composition and decision layer. It requests spawn schedules and
bounded NPC decisions from the authoritative spawn, actor, navigation, weapon,
damage, effects, and profile owners. Gold/XP rewards and accepted inventory
remain server-owned. It must not move combat, collision, physics, persistence,
or 60 Hz state ownership to client scripts. When a needed operation is absent,
add and review one generic C++ capability in its existing owner, then reuse it
from Lua; do not fork one implementation per monster or mode.

The first playable RPG proof should use one grasslands map, one player spawn,
one authored goblin, one attack, one reward transaction, and save/reload. Grow
the reusable roster and authoring surface from that vertical slice. Spawn
limits, “at least one alive” behavior, hit-volume approximation, actor-count
budgets, and seeded/deterministic NPC simulation need explicit owner decisions
and measured evidence before implementation. Client-only claims for hits,
spawns, or rewards are not an accepted scaling shortcut.

Compatibility is a release gate for authored content: validate package
manifest/API versions, rig and clip compatibility, weapon/effect references,
sound/model dependencies, and script capabilities together. Run a passing
compatibility suite for built-in templates and community additions before
allowing a package into a shared session; incompatible content is rejected
without replacing the last valid project revision.

## Historical gap snapshot (2026-11-29)

Closed 2026-11-29 by `payload-contest-tech`:

- **Skybox / lighting / fog / rain / day-night** → `docs/specs/visuals/map-environment-authoring.md`.
- **Materials / per-part color / UV / surface sounds** →
  `docs/specs/creators/materials-and-surface-sounds.md`.
- **Shop GUI / interact / drop / pickup / NPC chat and emotions** →
  `docs/specs/creators/npc-dialogue-and-shop.md`. Existing tracker issues stay
  authoritative for the human report: `issue-1e01f275c858` (environment),
  `issue-78c8b724ed0e` (persistent worlds/content), `issue-761c7ed90bd5`
  (NPC conversation), `issue-e1bed8c25516` (inventory command).

Closed 2026-11-29 by `rpg-spec-author` (creator workflow, per user request):

- **Model/texture editor, UV/materials assignment, import/export** →
  `docs/specs/creators/model-and-texture-editor.md`.
- **In-game animation GUI and full monster animation authoring** →
  `docs/specs/animations/animation-editor.md`,
  `docs/specs/animations/animation-and-weapon-pose-editor.md`,
  `docs/specs/creators/monster-authoring.md`.
- **Per-world overrides** → `docs/specs/world-projects/world-overrides.md`.
- **Inventory screen** → `docs/specs/gui/inventory.md`.
- **Luau** → `docs/specs/mods/luau-scripting.md` (runtime harness exists;
  gameplay capability bindings, live project lifecycle, and sandbox/API review
  remain incomplete).

Still open:

1. **RPG weapon effects** (slice 1/2): how `docs/specs/effects/effects.md`
   definitions bind to authored weapons and their active frames.
2. **Luau RPG capability bindings** (cross-cutting slice 7): owner review and
   hostile-script sandbox acceptance before gameplay APIs execute. Compiler
   and isolated harness work already have separate proof; do not repeat that
   as if it were the missing RPG integration.

## Execution order

The live issue task graph is authoritative: `issue-f671d8d149fd`. It contains
12 unowned tasks, task-specific owner-spec routes, and dependency edges. Claim
the next unblocked task there; do not use the historical slices or recommended
order in this document to decide current priority. All slices below describe
the complete target and remain required unless the user changes scope.
## Proof model (applies to every slice)

- One pinned dev-loop run per slice; inspect that run's `events.jsonl`.
- Extract numbers with `python devscripts/measure-events.py <run> --preset <name> --out <path>`.
- Report build, runtime, and human-visual acceptance as separate claims.
- No slice is "done" from a successful build.

## Related records

- Tracker and decisions: `docs/issues/capability/20261129-rpg-vertical-authored-monsters-worlds-economy-ch-issue-f671d8d149fd.md`
- Goblin data + next step: `docs/handoffs/2026-11-29-rpg-vertical-goblin-handoff.md`
- Plan/content changelog: `docs/changelog/2026-11-29/20261129_1915-rpg-vertical-plan-and-goblin-content.md`
- Economy/security context: `issue-29115dfd03db`
- NPC chat exploration: `issue-761c7ed90bd5`

## Decision log

- 2026-12-08 — Execute playable-first (user context `ctx-64d119723971`,
  tracker `issue-f671d8d149fd`): `rpg-world-entry`, profile, grasslands, base
  goblin combat, rewards and shop land before the full authoring tasks. Keep
  all 12 tasks open. The 999-player task produces a headless load-harness
  report and does not gate issue completion; rendered-client runs at 1, 2, 10
  and 100 remain required. The Map Editor must consume the topmost UI hit
  before scene picking so an open panel cannot pass clicks behind it.

- 2026-12-07 — Reframe Luau as the reusable composition layer for RPG actors
  and encounters, not as a final feature after all other RPG work. Keep hot
  simulation and authority in existing C++ owners; expose missing generic
  capabilities once, then author new monsters and combinations as project
  content. Preserve the in-game editors for visual authoring and keep JSON for
  stable values/references. Context `ctx-6f811417a3b6`; umbrella
  `issue-f671d8d149fd`.

- 2026-12-04 — Luau is the selected in-game scripting direction for authored
  worlds and editor automation. The prior product-direction human gate is
  resolved by the user's explicit request; dependency integration and sandbox
  safety reviews remain prerequisites. See `issue-5534074d9309` and
  `docs/specs/mods/luau-scripting.md`.
