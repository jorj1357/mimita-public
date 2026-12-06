# Payload cart pose contract drift: drawn pose, contact pose, and push rule disagreed

Time created: 2026-12-06T18:30:00Z
Time last updated: 2026-12-06T18:30:00Z

Status: SPEC + REGRESSION RECORDED; IMPLEMENTATION PHASES PENDING

Related specification:
`docs/specs/networking/replicated-entity-pose.md` (rules
`R-ENTITY-POSE-01` .. `R-ENTITY-POSE-07`)

Related issues:
`issue-2debbc25f833` (report), `issue-0767dde510b1` (cart interpolation),
`issue-cc2bab947abc` (moving-object carry modes),
`issue-87d8c9c7ffb1` (arcade cart contact).

Related run: `20261206_170635` (generation 1065, payload on mimita-pipes).

Related changelog: `docs/changelog/2026-12-06/<this-session>-entity-pose-spec.md`

---

## Regression occurrence 1 — 2026-12-06

### Observed

User report (`issue-2debbc25f833`): stuck in the Payload cart, collisions not
strict, motion not smooth, "needs to be interpolated smooth going to each
position, no snapping".

Live journal `payload.cart-trace` in run `20261206_170635`:

- cart entity `1`, `cart_size=[10,9,9]` (intentional mimita-pipes authoring);
- two NPCs pinned exactly on the cart side plane: cart-local
  `|x| = 5.65 = half.x + radius`, `|y| = 5.15 = half.y + radius`, with
  effectively zero velocity, `grounded=false`, `world_contact=false`,
  `payload_in_volume=true`;
- cart velocity `0` while `blocked=true`, so the static samples alone do not
  prove smoothness; the source chain below does.

### Expected behavior

A player collides with the cart where it is drawn, cannot be wedged between two
poses, stands on it with a stable local offset, and the cart moves continuously
at display rate.

### Confirmed source-level cause

Three poses and two contact owners existed in the same tick:

1. **Drawn pose** — client interpolated the 30 Hz physical-entity stream
   (`physical-entity-replication.cpp:196-202`) with a window derived from the
   previous window (`multiplayer-physical-entities.cpp:524-528`), fixed at 20 ms
   while poses arrive every 33.3 ms; render mixed
   `previousTransform`/`transform` (`physical-entity.cpp:2000-2038`).
2. **Primary contact pose** — the actor triangle solver baked
   `entity.transform`, the newest received pose
   (`physical-entity.cpp:3067-3116`, `:3139-3178`, `:2252-2285`), so actors were
   blocked ahead of the drawn cart.
3. **Second contact owner (mode-exclusive)** — arcade modes (Payload) skip the
   triangle solver and use the legacy capsule sweep's physical-box pass, which
   reads the **render** pose (`physics-collision-glb-sweep-slide.cpp:267-292`);
   non-arcade modes use the triangle solver and its `entity.transform` bake. The
   two never run for the same pair, so the mismatch in payload is the client's
   presented-pose prediction against the server's authoritative resolution, not
   two simultaneous sweeps.
4. **Server push rule** — `payloadResolveActorAgainstCart` used an inclusive
   boundary test and zeroed the chosen axis velocity even at zero penetration
   (`payload-runtime.cpp:278-360`), pinning actors exactly on the surface, then
   flagged `NET_STATE_ACTOR_COLLISION` (`server-gamemode.cpp:4618-4645`,
   `server-players.cpp:2222-2224`); the client eased 120 ms toward a moving
   target (`multiplayer-reconcile.cpp:238-300`).

`moveKinematic` also failed to update `previousTransform`
(`physical-entity.cpp:1235-1253`) despite its header contract
(`physical-entity.h:217-221`), and remote actor poses already had correct
delayed interpolation (`multiplayer-interpolation.cpp`,
`updateRenderedReplica`) that physical entities did not reuse.

### Why it was not caught

- No rule owned a replicated entity pose. The only smoothing requirement was a
  deferred issue (`issue-0767dde510b1`), which is not normative.
- `payload.md` said the cart is "rendered separately from collision", which was
  read as a separate transform rather than separate geometry.
- Two contact owners were sanctioned by an in-progress migration, so the
  duplicate pose looked like migration debt instead of a contract violation.
- No event measured pose age, render/contact separation, or kinematic advance
  count, so the spec-as-magic-wand test had nothing to fail.

### Fix and mitigation recorded

`docs/specs/networking/replicated-entity-pose.md` now owns the contract: one
presented pose for render/outline/contact/carry, render behind the newest pose,
one contact owner, bounded lag compensation for important contacts, bounded
smooth corrections, and exactly one kinematic advance. Implementation phases are
listed in the spec; the legacy contact pass is gated and marked for deletion as
`issue-4e090115e654`.

### Permanent checks

- `entity.pose.presented` separation (`render_pose` vs contact) <= 0.01 m.
- `entity.pose.mismatch`, `entity.pose.snap`, `entity.pose.stale`,
  `entity.contact.multi_owner`, `entity.kinematic.double_advance` = 0 in an
  acceptance run.
- Per-frame render delta uniform within 10% at constant entity speed.
- A behavior change with no owning rule id is incomplete (AGENTS gate 0e).
