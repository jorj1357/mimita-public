# World overrides: per-world appearance, animation, material, and content

Status: **DRAFT — for review. No implementation is authorized until this spec
is agreed.**
Owner: world projects + creator tools. Companions:
[world projects](world-projects.md) (project identity/versions/blobs),
[animation editor](../animations/animation-and-weapon-pose-editor.md)
(per-avatar clip overrides),
[materials and surface sounds](../creators/materials-and-surface-sounds.md),
[actor presets](../actor-presets/actor-presets.md),
[model and texture editor](../creators/model-and-texture-editor.md),
[monster authoring](../creators/monster-authoring.md),
[RPG mode](../gamemodes/rpg.md).

## Purpose

Let one world project change how content looks and behaves inside it — a
goblin's parts and clips, a material's texture, a surface's footsteps, an NPC
preset's stats or dialogue, a weapon's presentation — without forking or editing
the shared base content, and without affecting any other world. A creator
selects a world, edits an override, saves, and immediately sees the world with
that overlay; a player entering the world sees exactly the pinned overlay
revision.

This spec owns **override keys, precedence, data shape, revisioning, conflict
handling, and live switching**. It does not own the thing being overridden: an
animation override still follows the animation editor's clip/save contract, a
material override still follows the materials contract.

## Scope / does not

Does:

- declare which domains/keys a world may override;
- define the on-disk/manifest shape and how an override references base content
  by stable id and content hash;
- define precedence `world override > global override > base library` and the
  deterministic resolution order when several layers touch the same key;
- define revisioning, stale detection, live switching, late-join resolution, and
  conflict/rejection behavior;
- define the server authority for a shared session and the host authority for
  local editing;
- define what is **not** overridable.

Does not:

- define the base clip/material/preset formats (companion specs own them);
- define animation authoring, texture editing, or script APIs (their specs);
- allow a world to change collision geometry of shared assets, damage formulas
  in code, networking rules, or client-only authority;
- define profile/economy ownership (data-saving/rpg spec);
- define distribution or licensing (world-projects spec);
- execute unapproved downloaded code (Luau spec; shared revisions require
  explicit signed approval and the script remains sandboxed).

## Spec as a magic wand

Desired behavior: a world loads with exactly the values its creator saved; the
same base content in another world is unchanged; a valid override applies at a
safe boundary and survives restart and late join; a bad or stale override is
rejected and the last valid look/behavior stays. Engineering chooses storage,
merge, and replication mechanisms. If the good events below are observed and no
bad event appears outside the defined failure path, and the creator confirms the
world looks and plays as authored, this spec is implemented.

## Evidence contract

Bounded events only (edge or sampled), common envelope.

### Good events

| Event | When | Fields | Proves |
|---|---|---|---|
| `world.override.declared` | project manifest lists an override | `project_id`, `version`, `domain`, `key`, `base_id`, `base_hash` | the overlay is explicit and hash-pinned |
| `world.override.resolved` | a value is computed for an actor/asset | `world_id`, `domain`, `key`, `source_layer`, `revision`, `value_hash` | one deterministic winner, with its source named |
| `world.override.applied` | winner applied at a safe boundary | `world_id`, `domain`, `key`, `from_revision`, `to_revision`, `targets`, `applied_tick` | the world really uses it |
| `world.override.saved` | creator saves an override revision | `world_id`, `domain`, `key`, `revision`, `path`, `content_hash` | durable, attributable edit |
| `world.override.cleared` | key removed/disabled | `world_id`, `domain`, `key`, `revision` | base content is restored, not left half-overridden |
| `world.override.late_join.resolved` | joining client resolves current overlay | `world_id`, `revision`, `domains`, `elapsed_ms` | late joiners see the pinned world |
| `world.override.live_switched` | creator switches world/preview | `from_world`, `to_world`, `revision`, `tick` | live switching without restart |

### Bad events

| Event | When | Fields | Means |
|---|---|---|---|
| `world.override.rejected` | invalid value/shape/target | `world_id`, `domain`, `key`, `reason`, `revision` | last valid value stays active |
| `world.override.stale` | base hash or revision changed | `world_id`, `domain`, `key`, `expected_hash`, `found_hash` | the override cannot apply silently |
| `world.override.conflict` | two layers/keys claim one target | `world_id`, `domain`, `key`, `layers`, `winner` | precedence was ambiguous; report it |
| `world.override.missing_base` | referenced base id absent | `world_id`, `domain`, `key`, `base_id` | authored content is incomplete |
| `world.override.apply_failed` | boundary apply/rollback | `world_id`, `domain`, `key`, `reason`, `rolled_back` | atomicity must hold |
| `world.override.forbidden_domain` | spec-illegal key | `world_id`, `domain`, `key` | authority boundary was attempted |
| `world.override.leak` | value visible outside its world | `source_world`, `observed_world`, `domain`, `key` | **must never fire**: worlds are isolated |

### Accuracy indicators

- Resolved `value_hash` equals the winner layer's stored hash; re-resolution is
  idempotent.
- Every declared override resolves in exactly one `source_layer`.
- No `world.override.leak` in any paired two-world run.
- Apply completes within one fixed-tick boundary; measured apply p95 stays under
  the budget.
- Late join resolves all domains before the first presented frame; measured ms.
- Two worlds with different overrides of the same key show different, correct
  values in the same session.

## Current state (facts)

- World projects already list "world overrides" as project source
  (`world-projects.md` §1) but no key list, shape, precedence, or resolution
  algorithm exists.
- Global animation overrides live at
  `config/animations/overrides/<avatar>/<clip>.json` and are hot-reloaded;
  `config/animations/library` is the base library.
- Materials/descriptions are proposed in `config/materials.json`; that file today
  holds destruction properties only, so appearance must share ids without
  changing destruction fields.
- Actor presets and roles are global config (`config/actor-presets`,
  `config/roles.json`); a world overlay must not edit those files.
- The map editor already applies edits at safe boundaries and reports revisions;
  use that precedent.
- The network snapshot budget is currently the hard constraint
  (`SnapshotPacket` exceeds the 32768 B receive buffer). Overrides must be
  resolved from pinned, content-addressed data, not streamed per tick.

## Terms

- **Layer**: base library, global override, or world override.
- **Domain**: a group of overridable content (`animation`, `material`,
  `surface`, `actor_preset`, `weapon_presentation`, `dialogue`, `shop`,
  `world_rule`, `spawn_volume`).
- **Key**: the stable base identity inside a domain (avatar id + clip name,
  material id, preset id, surface id, rule id).
- **Overlay revision**: the immutable project version that pins the set of
  overrides.
- **Resolved value**: the winner after applying precedence.

## Design

### Overridable domains (v1)

| Domain | Key | May change | Must not change |
|---|---|---|---|
| `animation` | avatar id + clip, or action id | keyframes, phase markers/retiming, per-phase/per-tick pose tracks, attachment transform, procedural/IK offsets, return-to-idle | tick rate, hit windows, movement authority |
| `attack` | monster/weapon action id | phase pose tracks, active sphere tracks, audio/presentation markers, cooldowns in bounds | damage formula code, active-window ownership, tick rate |
| `material` | material id | base color, layers, UV transform, surface id | collision, destruction strength/density |
| `surface` | surface id | footstep/impact sound set, fallback set | footstep query code, collider |
| `actor_preset` | preset id | appearance, clips, hitbox/attack data, health/damage/cooldown values | damage formula code, tick rate |
| `weapon_presentation` | weapon id | model, viewmodel pose, muzzle/audio presentation | damage, fire rate, hit detection |
| `dialogue` | preset id | emotion list, line pools, ambient timing | chat transport, rate-limit code |
| `shop` | shop id | stock, prices, item refs, presentation | transaction code, profile authority |
| `world_rule` | rule id (whitelist) | spawn counts/timers/weights, intermission, presentation toggles | collision, networking, anti-cheat |
| `spawn_volume` | volume id | monster/preset assignment, bounds, count/timers | collision geometry owner |

Anything not in this table is **forbidden**: changing it is
`world.override.forbidden_domain`, not a silent ignore. New domains require a
spec amendment.

The `dialogue` runtime contract is
[`actor-chat-and-emotion.md`](../npc-behavior/actor-chat-and-emotion.md). This
table owns only what a world overlay may change; the chat/NPC owner owns
selection, transport, rate limits, and speech presentation.

### Data shape

The project source contains a manifest-declared overlay:

```json
{
  "schema": 1,
  "world_id": "grassy_meadow",
  "revision": 7,
  "base": {"project_id": "...", "version": 12, "content_hash": "..."},
  "overrides": [
    {
      "domain": "animation",
      "key": "goblin/idle",
      "base_id": "goblin",
      "base_hash": "sha256:...",
      "path": "overrides/animation/goblin/idle.json",
      "content_hash": "sha256:..."
    }
  ]
}
```

- Overrides are content-addressed blobs referenced by the manifest; the project
  version pins them.
- An override file carries `schema`, `domain`, `key`, `based_on` hash, author,
  created, and the authored value. It never embeds a full copy of the base
  asset.
- Values are validated against the companion spec's schema before use.

### Precedence and resolution

1. World override for (domain, key) if present and valid.
2. Global override for the same key.
3. Base library value.
4. A missing base is `world.override.missing_base`; the key resolves to the
   companion spec's stated fallback (for example material base color) and is
   visibly marked in the editor.

Resolution is by exact stable key, never filename or array position. Layered
values inside a domain (for example material layers) merge by the companion
spec's rules; a domain may not define a second merge algorithm. When two entries
in the same layer claim one key, that is a validation error, not last-wins.

### Save, revision, conflict

- Save writes a new immutable overlay revision (atomic temp + replace); the
  editor reports `world.override.saved`.
- The base project version and each base hash are pinned. If the base changed,
  the override is `stale` until re-based; it is never applied against a
  different base.
- Concurrent editors: the host owns the edit session and base revision
  (`world-projects.md` §4). A save against a stale base is rejected and the
  author may re-base explicitly.
- Undo creates a new revision; history is append-only.

### Live switch and shared sessions

- Local editing prefetches the overlay and applies at a safe boundary; a live
  world switch applies the whole overlay atomically (`live_switched`).
- A shared session resolves the pinned overlay on the host; clients receive the
  pinned revision identity, not the raw override files, and resolve from their
  verified content cache. If a required blob is missing, the client waits in a
  loading state; it never renders a mixed overlay.
- A late joiner resolves every domain before presenting the first frame
  (`late_join.resolved`); measured elapsed is reported.
- A world may not change another world's resolved values: isolation is proven by
  `world.override.leak` never firing in a two-world test.

### Editor surface

The editor shows a per-domain list of overridable keys, each with base value,
current resolved layer, revision, and validation state; editing opens the
companion editor (animation, material, model/texture, preset, dialogue). A world
that pins no override shows base values and creates the overlay only on first
save.

## Ordering / authority / ownership

| Concern | Owner |
|---|---|
| project/version/overlay blobs | world projects |
| override schema/precedence/resolution | this spec |
| base clip/material/preset formats | companion specs |
| live edit session and base revision | host (world-projects §4) |
| shared-session authority | server; clients resolve pinned revisions |
| profile/economy values | data-saving/rpg profile owner |

Apply order: validate overlay → resolve against pinned base → stage → atomic
apply at boundary → report revision. Never apply a partial overlay.

## Failure modes

- Invalid/stale/forbidden override: reject that key, keep the last valid value,
  report once per key (not per tick).
- Missing blob on a client: bounded retry then a visible load error; do not
  substitute global content silently.
- Base upgrade: overrides become stale; the editor offers re-base; the world
  keeps the last valid overlay until re-based.
- World switch failure: keep the previous world fully applied; never a mix.
- Two overlays for one key: conflict event naming both layers; precedence still
  picks the world layer, but validation flags it.
- Save/export failure: atomic rollback; previous revision remains.

## Performance budgets and evidence

- Resolution is cached by (world revision, domain, key); no file parse or merge
  per frame.
- Overlay apply happens at a fixed-tick/session boundary; measured p95 under the
  budget (proposed ≤ 2 ms per apply for a typical 100-key overlay).
- Late-join resolution measured; no per-key network round trip.
- No new per-tick snapshot payload; override identity travels with the pinned
  world version.
- Evidence: resolve cache hit rate (1 Hz sample), apply p95, late-join ms,
  overlay key count, and zero leaks.

## Acceptance

1. Two worlds override the same material/animation clip differently; both look
   correct in one session and `world.override.leak` never appears.
2. A world overrides a material's texture and a surface's footsteps; walking in
   that world plays its surface set while the same block in another world plays
   the base set.
3. A monster preset override changes health/damage/clip; a spawned monster in
   that world uses it and the same preset is unchanged in another world.
4. A base content change makes the override stale; the world keeps the last
   valid look, the editor reports stale, and re-base applies the new base.
5. Save while another editor advanced the base revision: rejected, last valid
   overlay intact.
6. Delete the overlay: base values return (`cleared`), no residue.
7. Late join during a live switch resolves the pinned revision before first
   frame.
8. Human visual/audio acceptance of the overridden world is recorded separately.

## History: attempts and related regressions

- World projects named "world overrides" as a data domain but never defined keys,
  precedence, or resolution; creators had no safe per-world edit.
- The animation editor writes global overrides only; using them for one world
  changes every world. This spec is the isolation layer.

## Open decisions

1. **Rule whitelist** for `world_rule` (exact ids and bounds) — propose starting
   with spawn counts/timers, intermission, presentation toggles; resolve in
   review.
2. **Weapon presentation** may a world override model/audio but not damage; confirm
   whether fire rate presentation (tracer/VFX) counts as presentation.
3. **Overlay size limit** (proposed 256 keys / 64 MB) and late-join budget.
4. **Re-base policy**: manual only (proposed) or automatic with a report.
5. **Live switch in a live multiplayer match**: allowed only between matches
   (proposed) to avoid mid-round identity changes.

## Review checklist

- [ ] Read world-projects, animation editor, materials, actor presets, model/
      texture editor, monster authoring, RPG spec.
- [ ] Confirm the overridable table matches companion specs and code owners.
- [ ] Confirm no forbidden domain can be reached by a crafted overlay.
- [ ] Confirm isolation and revision events are sufficient to prove correctness.
- [ ] Confirm packet budget is untouched.
- [ ] Resolve the open decisions or mark them blocking.

## Migration phases

- **P0 — facts**: enumerate real keys for each domain from current configs and
  code; emit a read-only resolution report (no apply).
- **P1 — material + surface overlay**: resolve and apply; prove isolation and
  footsteps.
- **P2 — animation + actor preset overlay**: clip/preset resolution with pinned
  hashes; stale/re-base.
- **P3 — dialogue/shop/world-rule/spawn-volume overlay**: validate with their
  companions.
- **P4 — live switch + late join**: atomic switch, pinned client resolution.
- **P5 — editor surface**: per-domain list, edit handoff, undo/revision.

## Decision log

- 2026-11-29 — Precedence is `world override > global override > base library`.
  Rationale: a world must be able to change one asset without editing global
  config or forking every base asset; global overrides remain the default for
  all worlds. Context `ctx-ca79fa5a6f79`.
- 2026-11-29 — Worlds may override appearance, animation, materials/surfaces,
  actor presets, weapon presentation, dialogue/shop content, spawn volumes, and a
  whitelisted set of world rules — **not** collision geometry, damage formulas,
  networking, anti-cheat, or profile authority. Rationale: creator freedom on
  content, no bypass of gameplay or security owners.
