# Payload cart pose contract: issue intake + spec phase 1 (one presented pose)

## Date

2026-12-06T18:12:26Z

## Agent

`payload-cart-contact-probe` (issue intake) and `payload-entity-pose-spec`
(spec phase 1). Work sessions `work-887bde941c14`, `work-00b38117f880`.
User context `ctx-e3bd27b6fe74`.

## Summary

The user reported getting stuck in the Payload cart, collisions that are not
strict, and motion that snaps instead of interpolating. Investigation found the
cart drawn at one pose, blocked at a second pose (the newest received pose), and
pushed by a third server rule (nearest local axis snap), with the legacy actor
sweep and the replacement triangle solver both resolving contact in the same
tick.

This activation landed the durable record only; no behavior, source, config, or
build changed:

- `issue-2debbc25f833` (bug) with the live evidence from run `20261206_170635`,
  generation 1065.
- `issue-4e090115e654` (tech-debt) for deleting the gated legacy physical-entity
  contact pass, with the measured deletion benefit.
- `docs/specs/networking/replicated-entity-pose.md`: new target contract,
  `R-ENTITY-POSE-01` .. `R-ENTITY-POSE-07`, good/bad events, accuracy
  indicators, owners/reuse map, failure modes, budgets, migration phases,
  Decision log.
- `docs/regressions/networking/entity-pose-contract-drift-REG-2026-12-06.md` and
  the networking regression index entry.
- Foundation: `AGENTS.md` gate 0e "BEHAVIOR -> RULE TRACE" and the 0d line "two
  code owners computing the same visible quantity is a spec gap";
  `docs/specs/README.md` "Rule trace"; `docs/workflows/spec-first.md` step 0 and
  anti-patterns; router rows; canonical term `presentation pose`.
- `payload.md` corrected: model and collision box are separate geometry but one
  presented pose, and mimita-pipes `10 x 9 x 9` is intentional.

## Evidence

- Run `20261206_170635` server journal
  `logs/2026-12-06/20261206_170635/server-01/events.jsonl`:
  `payload.cart-trace` at `2026-12-06T17:29:38.544Z`, cart entity 1,
  `cart_size=[10,9,9]`, `blocked=true`, cart velocity 0; two NPCs pinned at
  cart-local `|x|=5.65=half.x+radius` / `|y|=5.15=half.y+radius` with ~zero
  velocity, airborne (`grounded=false`, `world_contact=false`,
  `payload_in_volume=true`).
- Code chain: `payload-runtime.cpp:278-360` (axis push),
  `physical-entity.cpp:3067-3116` (contact bakes `entity.transform`),
  `physics-collision-glb-sweep-slide.cpp:283-292` (legacy contact uses the render
  pose), `physics-collision-glb-main.cpp:315-325` (both paths run),
  `multiplayer-physical-entities.cpp:524-528` (20 ms window vs 30 Hz state),
  `server-players.cpp:2222-2224` -> `multiplayer-reconcile.cpp:238-300`
  (actor-collision correction path).
- `python devscripts/spec-lint.py` -> 0 errors, 0 warnings, pending entries only
  for the declared `Pending: issue-2debbc25f833` events and `proposed:` keys.

## Decision record

## Change: replicated entity pose contract (spec only)

- Problem and observed evidence (run/issue link): the cart is drawn at an
  interpolated pose, blocks actors at the newest pose, and is pushed by a third
  server rule (`issue-2debbc25f833`, run `20261206_170635`).
- Options considered:
  1. Render the newest pose and collide at the newest pose - rejected because
     interpolation disappears and the player still collides with a pose that
     differs from the drawn one on delayed clients.
  2. One presented pose with a small render delay, contact against that pose,
     and bounded lag compensation only for important contacts - chosen.
  3. Keep both contact owners behind a flag permanently - rejected because it
     preserves the duplicate authority that caused the drift.
- Why this option: the player must collide with what they see; a small bounded
  presentation delay is cheaper than an invisible future collision surface, and
  the shared triangle solver already owns the contact response.
- Falsifiable check: `entity.pose.presented` with separation between drawn and
  contact pose <= 0.01 m, zero `entity.pose.mismatch`, zero
  `entity.contact.multi_owner`, and uniform per-frame render delta within 10% on
  a pinned payload run.
- Rollback: revert this docs-only change; no runtime behavior changed.

## Change: gate the legacy physical-entity contact pass, then delete

- Problem and observed evidence (issue link): the legacy sweep resolves
  actor-vs-entity contact a second time with a different pose
  (`physics-collision-glb-sweep-slide.cpp:283-292`), which is the duplicate owner
  in the cart regression.
- Options considered:
  1. Delete the legacy pass immediately - rejected because a missed contact case
     would ship without a one-release fallback.
  2. Keep both owners permanently - rejected because duplicate authority is the
     defect.
  3. Gate it behind one flag for one release, prove cart/crate/ball/vehicle on
     the shared owner, then delete - chosen.
- Why this option: behavior-neutral deletion with reversible proof, and a
  measured CPU saving from removing duplicate narrowphase work.
- Falsifiable check: a gated run with `legacy_contact_sweep=false` shows no
  cart/crate/ball/vehicle regression, `entity.pose.contact` reports
  `pose_source=presented`, and no `entity.contact.multi_owner`; the deletion
  commit removes the branch and the flag.
- Rollback: re-enable the gate flag (before deletion) or revert the single
  deletion commit.

## Change: behavior -> rule trace foundation gate

- Problem and observed evidence (issue link): no rule owned the replicated entity
  pose, so three plausible local decisions survived and nothing could fail
  (`issue-2debbc25f833`).
- Options considered:
  1. Rely on the existing spec-first gate - rejected because it did not require
     naming an owning rule, so an unowned behavior looked compliant.
  2. Add a mandatory rule trace to `AGENTS.md` 0e plus the specs README and
     spec-first workflow - chosen.
- Why this option: it makes the missing rule visible at the edit, build-note,
  and changelog boundaries without adding a new authority.
- Falsifiable check: a behavior change whose build note/changelog carries no rule
  id, or two owners computing the same visible quantity, is rejected in review.
- Rollback: revert the `AGENTS.md` and workflow edits.

## Specification alignment

- New contract: `docs/specs/networking/replicated-entity-pose.md`
  (`R-ENTITY-POSE-01` .. `R-ENTITY-POSE-07`).
- Follows `docs/specs/README.md` (evidence contract first, owners map, decision
  log) and `docs/workflows/spec-first.md` (events before design).
- `payload.md` now states separate geometry, one pose, intentional cart sizes.
- `moving-physical-objects.md`, `graphics-presentation.md`, and
  `presentation-authority-boundary.md` link the new rule.
- Canonical vocabulary: `presentation pose`, `pose sample`, `buffer delay`,
  `contact owner`; `render pose`/`contact pose` as separate transforms are
  deprecated aliases.

## Changed files and reverse steps

| File | Before | After | Why | Reverse |
|---|---|---|---|---|
| `AGENTS.md` | no rule-trace gate | behavior -> rule trace + one-sampled-source line | prevent unowned behavior | `git checkout -- AGENTS.md` |
| `docs/specs/networking/replicated-entity-pose.md` | absent | target contract with 7 rules | own the pose contract | delete file |
| `docs/specs/README.md` | no rule trace | rule trace subsection | make the gate operational | `git checkout -- docs/specs/README.md` |
| `docs/workflows/spec-first.md` | steps started at Capture | step 0 trace + worked example + anti-patterns | agents check the rule first | `git checkout -- docs/workflows/spec-first.md` |
| `docs/specs/gamemodes/payload.md` | "rendered separately from collision"; 3x3x2 stated as current | one presented pose; authored sizes incl. intentional 10x9x9 | remove the ambiguous enabler | `git checkout -- docs/specs/gamemodes/payload.md` |
| `docs/specs/moving-physical-objects/moving-physical-objects.md` | interpolation claim only | pointer to the pose rule | one owner | `git checkout -- <file>` |
| `docs/specs/graphics/graphics-presentation.md` | outline-pose rule (actor-only) | links the generalized rule | same class, wider scope | `git checkout -- <file>` |
| `docs/specs/networking/presentation-authority-boundary.md` | companion list | adds the pose spec | discoverability | `git checkout -- <file>` |
| `docs/architecture/naming/canonical-names.md` | no pose vocabulary | canonical pose terms + deprecated aliases | one name per concept | `git checkout -- <file>` |
| `docs/ROUTER.md` | no pose route | pose/contact route rows | routing | `git checkout -- docs/ROUTER.md` |
| `docs/regressions/networking/entity-pose-contract-drift-REG-2026-12-06.md` | absent | regression record | permanent lesson | delete file |
| `docs/regressions/networking/README.md` | 18 entries | 19 entries + recurring-pattern row | index | `git checkout -- <file>` |
| `docs/issues/bug/20261206-...-issue-2debbc25f833.md` | absent | report + discussion | durable user report | leave (append-only) |
| `docs/issues/tech-debt/20261206-...-issue-4e090115e654.md` | absent | deletion plan + benefit | mark for deletion | leave (append-only) |

## Contract / ABI changes

None. No packet, config key, or source code changed. `config/networkingconfig.json`
keys are declared `proposed:` in the spec and are not implemented yet.

## Deleted paths

None.

## Validation

- `python devscripts/spec-lint.py` -> 0 error(s), 0 warning(s), pending entries
  only for `Pending: issue-2debbc25f833` and `proposed:` keys.
- `python devscripts/spec-lint.py --changed` -> 0 error(s), 0 warning(s).
- No build requested and no run started: no compiler input changed.
- `python devscripts/changelog.py --validate <this file>` -> see run log.

## Pre-existing changes

The shared checkout already contained other agents' modified files (for example
`docs/specs/debug-logging/debug-logging.md`,
`docs/specs/dev-loop/agent-runtime-registry.md`,
`docs/specs/npc-behavior/npc-brain.md`, vehicle specs, `brain.db`). This session
did not create or modify them and does not claim them.

## Human acceptance

- Visual review: not yet; the fix phases are not implemented.
- Gameplay review: not yet.
- Next exact step: phase 2 of the spec (pose buffer + one presented-pose function
  for cart/ball/vehicle/mirrors), behind existing behavior, with the
  `entity.pose.presented` and `entity.pose.contact` events.
