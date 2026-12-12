# Physics Playground — remaining phases 1–5 (spec + review)

Status: REVIEW DRAFT (2026-12-10). No code change. This document records the
desired behavior, data shapes, events, numbers, owners, and acceptance for the
five phases after the proven foundation. Each phase names the owning spec that
must be amended/approved before implementation.

Program: `issue-5534074d9309` (authoring umbrella) and
`docs/handoffs/2026-12-10-physics-playground-remaining-phases.md`.
Foundation already proven on generation 1176: spring grab/release/scroll,
`world.raycast`, `player.input`, persisted `log.warn`/`log.error`, contact
feature+angle damage, same-EXE hot swap. This document does not re-prove those.

## Global invariants (all phases)

- One owner per concept; extend `ConstraintSystem`, `PhysicalEntitySystem`,
  `server-body-contact`, `ImpactSystem`, `audio`, `InputRouter`,
  `WorldProjectStore`; no parallel grab/impact/damage/presentation path.
- Server owns target choice, hold state, damage, and distance. Clients render
  only, from replicated state/events.
- Fixed 60 Hz authority; no per-frame script polling for hold/scroll.
- Literal metric units (`docs/specs/architecture/metric-units.md`); new fields
  use `_m`, `_mps`, `_kg`, `_s`.
- The running EXE stays alive across DLL builds; the resident host hot-swaps.
- Script-only changes are live; a new native capability needs one build, then
  is live again.
- Every phase has a good/bad event pair and a pinned-run acceptance check.

## Phase 1 — Held-object presentation (beam, hand, hum, impact audio)

Owner specs to amend: `docs/specs/effects/decals-and-beams.md` (beam reuse),
`docs/specs/networking/presentation-authority-boundary.md` (replicated hold
state), `docs/specs/effects/world-impact-feedback.md` (impact audio hook).
Related: `docs/specs/audio` owner, `docs/specs/animations/animations.md` (hand
pose), `docs/specs/replay/replay.md` (determinism).

### 1.1 Replicated hold state

Server already stores `HeldPart { partId, constraintId, distance, strength,
damping, maxForce }`. Add a compact replicated record per holder:

```json
{
  "holder_actor_id": 1,
  "target_kind": "part|actor|npc|ragdoll|projectile|tool|actor_part",
  "target_id": 42,
  "network_generation": 7,
  "distance_m": 2.35,
  "state": "active|released|lost",
  "server_tick": 12345,
  "seed": 991
}
```

Rules:

- Send on change and at 5 Hz while active, not per frame.
- Include the target's network id plus generation/epoch so a reused id cannot
  attach a stale beam.
- Clients interpolate the target pose (existing replicated body) and the local
  hand bone; the beam endpoint is client-derived, not server-drawn.
- On release/lost, clients stop the beam and hum within 100 ms.
- No client field can change target, distance, or damage.

### 1.2 Beam and hand

- Reuse the shared beam primitive from `effect.decal`/`effect.beam` (no second
  beam system). A hold beam is presentation-only: `damage = 0`,
  `duration_ticks` follows the hold, `width_m` 0.03–0.08, additive white,
  origin = hand bone, end = target hit point.
- Client jitter is bounded (alpha 0.85–1.0, width ±10 %, small endpoint
  wobble ≤ 2 cm) and must not imply a different target.
- Hand pose: one additive upper-body/arm pose while holding (right hand extended
  forward). Visual only; it may not move the authoritative body/aim ray.
- If the beam asset is missing, fall back to a thin white line; never block play.

### 1.3 Hum and impact audio

- Hum: a looping spatialized sound attached to the holder while active; starts
  on grab, stops on release/lost; one instance per holder; volume by distance.
- Impact: reuse the impact event owner (`impact.body_contact.applied` or the
  shared `impact.surface.*` event) and add one bounded presentation event:
  `impact.surface.sound` with `position`, `normal`, `material`, `speed_mps`,
  `sound_key`, `volume`, `pitch`, `seed`. The client plays it through the audio
  owner. One sound per impact; rate-limit per material/space (e.g. 12 ticks).
- Do not put `sound.play` in the server script path; the server emits the event,
  the client owns audio.

### 1.4 Events and acceptance

Good: `gravity.present` (target/distance/state), `presentation.client.applied`
(event id, cost), `impact.surface.sound`, `gravity.hum.start/stop`.
Bad: `gravity.present.desync` (server/client target or distance), `gravity.hum.orphan`
(loop without a hold), `impact.sound.over_budget`, `effect.beam.client_hit`.

Acceptance (2 clients + server, pinned run):

1. Both clients draw the beam from the same target to their own hand; endpoint
   is within 5 cm of the authoritative hold point.
2. Changing wheel distance updates the beam within 100 ms on both clients.
3. Hum starts/stops with the hold, no orphan loop after the holder dies or
   releases.
4. One audible impact per physical impact; no sound storm at wave scale.
5. No client-created hit/damage event.

Open decisions: seeded jitter for replay parity; per-tool hand pose; whether the
hum is per material or per tool; beam width per mode.

## Phase 2 — Controlled damage A/B and per-mode clamp

Owner spec: `docs/specs/moving-physical-objects/gravity-gun-and-materials.md`
§8. Current implementation is `mass * speed * 1.5 * feature * angle`, clamped
1..80. The clamp hides feature differences on heavy hits, so the current proof
does not demonstrate corner > edge > face at equal inputs.

Target formula:

```text
damage = mass_kg * speed_mps * k * feature_scale * angle_scale * damage_scale
feature_scale: face 0.5, edge 1.5, corner 3.0 (configurable)
angle_scale: 0.25 + 0.75 * |dot(velocity_dir, normal)|
```

**No cap (creator decision 2026-12-10).** There is no `max_damage_per_hit`; a
fast enough heavy corner hit may one-shot. `min_speed_mps`/`min_mass_kg` are
only the physics gate for a contact; they are not a damage maximum. The event
records the derived damage and the lethal outcome.

Config (hot reload), owned by the impact config owner:

```json
{
  "k": 1.5,
  "min_speed_mps": 3.0,
  "min_mass_kg": 5.0,
  "feature_scale": {"face": 0.5, "edge": 1.5, "corner": 3.0},
  "pair_cooldown_ticks": 12,
  "modes": {
    "arcade": {"damage_scale": 1.0},
    "realistic": {"damage_scale": 0.75}
  }
}
```

Controlled test matrix (same source mass 10 kg, speed 10 m/s, same target):

| Feature | Expected |
|---|---|
| face | lowest |
| edge | middle |
| corner | highest |

Acceptance: three `impact.body_contact.applied` samples with the same
`mass_kg`/`speed_mps` show monotonic face < edge < corner; one hit per
source/target pair per cooldown; friendly-fire mode respected; no double
damage from throw + wall in the same tick. There is no maximum damage clamp.

Open decisions: global vs per-mode `k`; hardness/material term; whether a
corner one-shots a player by design.

## Phase 3 — Actor carry and mutual carry

Owner specs: `docs/specs/moving-physical-objects/moving-physical-objects.md`,
`docs/specs/ragdoll-retrograd/ragdoll-retrograd.md`,
`docs/specs/networking/replicated-entity-pose.md`. This is the highest-risk
phase and is spec-first (cross-owner).

### 3.1 Target contract

One grabbable contract resolves kind + stable id:

- `part` (existing physical entity),
- `actor` (standing player/NPC root),
- `ragdoll` (ragdoll body part / whole body),
- `dead_actor`,
- `actor_part` (e.g. arm/leg part),
- `projectile`/`tool` when they are physical entities.

`actor.grab(holder, target, opts)` / `actor.release(holder, opts)` extend the
same hold model; do not add a per-kind grab path.

### 3.2 Hold model

- Standing actors: hold the root with a force/velocity servo (spring-like), not
  a teleport; the held actor's locomotion input is suppressed or blended while
  held; collision remains.
- Ragdolls: hold the grabbed body part with the existing constraint/ragdoll
  joints; the rest of the body follows through constraints (this is already the
  ragdoll arm-grab design).
- The holder's arm/hand is a presentation target; the server owns the anchor.
- Release when: input release, hold break force, target death/despawn, holder
  death, range exceeded, line of sight lost, or mode rule.

### 3.3 Arcade vs realistic

- **Arcade mode 1**: holds compose. Two ragdolled actors grabbing each other may
  lift/fly; no self-lift restriction; counter-force does not auto-break.
- **Realistic mode 2**: mutual holds do not self-lift; a hold breaks when the
  counter-force exceeds `break_force`; no flying.
- One mode config (`grab.mode = arcade|realistic`), not a second physics path.

### 3.4 Events and acceptance

Good: `actor.grabbed` (holder, target kind/id, mass, distance, mode),
`actor.hold` 1 Hz (speed, force, distance), `actor.released` (reason),
`actor.hold.lost` (reason, force).
Bad: `actor.hold.teleport` (step above max), `actor.hold.desync` (server/client
pose mismatch), `actor.input.stuck` (held actor still acting).

Acceptance: player holds an NPC and moves it; an NPC holds a player/NPC; two
ragdolled players grab each other and fly in mode 1; mode 2 does not self-lift;
release/break in every listed case; no stuck input; no visible pose divergence.

Open decisions: standing-actor locomotion authority while held; damage from the
hold itself; whether players can grab players in all modes; ragdoll part vs root
attachment; self-grab prevention.

## Phase 4 — Physics-playground template and agent parity

Owner specs: `docs/specs/world-projects/world-projects.md` (templates),
`docs/specs/creator-tools/code-editor.md` and `docs/specs/terminal/terminal.md`
(command parity; terminal command is the canonical action).

### 4.1 Template

- A named template `physics-playground` under
  `config/world-projects/templates/` containing: map (flat arena, spawn, target
  dummies), `scripts/main.luau` (gravity gun), `scripts/heavy-block.luau`,
  optional `scripts/impact.luau`, sound references, and a template manifest.
- `creator create <project-id> --template physics-playground` writes a normal
  project through `WorldProjectStore`; the template id is recorded in
  `world-project.created`.
- Templates contain data/scripts/assets only, never native code.
- Opening an existing project never silently applies a template.

### 4.2 Agent parity

Every human GUI action must be callable as a terminal command that invokes the
same owner. Add an `agent.*` command group for external agents (OpenCode,
ChatGPT tools, local scripts), with structured results:

- `agent.project.create|open|save|list`
- `agent.script.write|attach|list|reload`
- `agent.input.hold|scroll|press`
- `agent.run|stop|pause`
- `agent.events.tail [filter]`
- `agent.ui.press <stable-action-id>` only for actions with a registered id;
  no arbitrary coordinate clicks in v1.

Rules: command = GUI button = AI action, one owner; every command returns
`terminal.command.completed` with `request_id` and a bounded result; no secrets
in output; rate-limit and audit agent actions. In-game AI is later; external
agents edit `.luau` files and use these commands.

Acceptance: a cold agent creates `physics-playground` from the template, edits
one script, holds LMB via `agent.input.hold`, scrolls, reads the journal, and
presses the same actions a human would, with no GUI.

Open decisions: template storage format/versioning; stable action-id registry;
agent permission scope; whether `agent.ui.press` is needed in v1.

## Phase 5 — Metric audit

Owner: `docs/specs/architecture/metric-units.md` (policy already active).

Audit list (first pass): map/entity sizes; movement speeds/jump/gravity; camera
distances; vehicle dimensions/speeds; ragdoll masses; weapon ranges/impulses;
effect/decal sizes and lifetimes; audio distances; grab ranges; damage speeds.
Method: search each config for ambiguous units, convert once at the owner
boundary, add `_m`/`_mps`/`_kg`/`_s` to new fields/events, and record the
conversion in the owning spec.

Golden checks: player capsule 1.8 m; gravity 9.81 m/s²; starter floor 60×60 m;
grab 0.01/10/999,999 m; part sizes in meters; one event sample per converted
unit.

Acceptance: no field is silently interpreted in two unit systems; the audit
list is complete or each exception has a recorded owner/reason; the literal
grab range is not clamped by an implementation constant.

Open decisions: per-config conversion order; whether legacy fields are renamed
or aliased; display rounding in UI.

## Review checklist and questions for owners

- Effects/render/audio: agree to reuse the beam primitive and add
  `impact.surface.sound`? Who owns the hand pose additively?
- Networking: approve the compact hold-state record and 5 Hz cadence; is the
  existing presentation-event path reusable?
- Actor/ragdoll: approve force/spring hold on standing actors; what happens to
  their locomotion input; which ragdoll body part is the anchor?
- Terminal/tools: approve the `agent.*` group and stable action ids; who owns
  the action-id registry?
- Config owners: accept the audit list and conversion order.
- Creator: confirm arcade default, damage clamp values, and whether mutual
  player grab is allowed in all modes.

## What is already proven vs assumed

Proven (generation 1176, pinned runs): spring part grab/release/scroll, raycast
selection, input read, persisted script logs, feature/angle fields, same-EXE hot
swap. Assumed/design-only: beam/hand/hum, impact audio, actor carry, template,
agent parity, unit audit. No runtime claim is made for the design-only items.
