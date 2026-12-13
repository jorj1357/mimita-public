# Crouch hitbox anchor modes

# Task

- Task ID: work-df4fc597db2e
- Session ID: session-0442009b615e
- Owner: crouch-hitbox-modes
- Focus: Capture crouch hitbox mode behavior and proof contract
- Summary: Created issue-ca8250fd4846 with the exact user report; drafted R-MOVE-CROUCH-ANCHOR-01 and linked the animation and visible-hit-volume specs to the shared movement-owned anchor. No source or config changes.
- Status: Spec draft and issue ready for review; implementation and runtime proof pending one jump-crouch behavior decision.
- Date, time, timezone: 2026-12-13T17:27:00Z (UTC)
- Branch: codex/creative-studio
- Base commit: 93b972e721c248efcc3f9b45388acd380947eb82
- Final commit: 93b972e721c248efcc3f9b45388acd380947eb82

# Requested behavior

Three crouch-hitbox anchors: preserve current bottom anchoring as mode 1, shrink around center as mode 2, and keep the top fixed as mode 3. Jump+crouch should raise the legs/lower collision extent so the player can reach higher surfaces.

# Decision record

- Problem and observed evidence: `Player::getCapsule()` and `Player::getOBB()` currently shrink by `crouchHeightScale` and shift downward to keep the bottom fixed. Crouch state is sampled and replicated, while visible-hit documentation requires matching crouch geometry. There is no three-mode anchor selector in the searched current implementation. Details are in `issue-ca8250fd4846`.
- Options considered:
  1. Change the capsule locally without a cross-owner rule - rejected because movement, visible pose, and server hit validation would have no shared anchor contract.
  2. Add a draft rule with three exact geometric anchors and same-tick parity events, then resolve the jump-crouch interpretation before implementation - chosen.
  3. Treat crouch+jump as a jump-force increase - not included because the user described raising the legs; that points to collision geometry and does not establish a desired impulse/apex change.
- Why this option: It preserves current mode 1, makes modes 2 and 3 measurable, and keeps the collision and hit-volume owners on one sampled shape. The draft interprets mode-3 jump+crouch as ledge clearance while preserving jump impulse.
- Falsifiable check: In a pinned runtime trial, top/bottom coordinates follow each selected anchor within 0.001 m; client/server and visible/hit shapes agree for the same tick; mode-3 jump+crouch lands on a measured ledge above the standing-leg obstruction with no jump-impulse change. A higher-apex requirement would falsify the current interpretation and require amending the spec first.
- Durable decision: `docs/specs/movement/movement.md`, rule `R-MOVE-CROUCH-ANCHOR-01`, Decision log dated 2026-12-13.

# Specification alignment

- Current specification paths: `docs/specs/movement/movement.md`, `docs/specs/animations/animations.md`, `docs/specs/networking/visible-hit-volumes.md`.
- Exact requirements: Three vertical anchors; mode 1 preserves existing behavior; mode 3 raises the lower boundary during crouch; jump+crouch uses that geometry to clear higher ledges; all consumers agree on the same actor/tick shape.
- Why the change follows the specification: The movement spec now owns the draft rule and the other two specs reference its sampled geometry. The requirement is not marked implementation-complete.
- Conflicts or decisions: Jump+crouch raising jump impulse/apex remains an open user decision. The draft keeps jump impulse unchanged and uses the existing movement/step-up limits.

# Files changed

- `docs/issues/README.md` — issue intake added the new issue index row.
- `docs/issues/improvement/20261213-add-three-crouch-hitbox-anchor-modes-and-jump-cr-issue-ca8250fd4846.md` — exact user quote plus reproduction, expected behavior, acceptance, owner paths, evidence, risk, and proof expectation.
- `docs/specs/movement/movement.md` — draft rule `R-MOVE-CROUCH-ANCHOR-01`, three geometric anchors, event contract, decision log, and pending question.
- `docs/specs/animations/animations.md` — states that animation and hit pose consume the movement-owned anchor.
- `docs/specs/networking/visible-hit-volumes.md` — requires capsule fallback to use the same movement-owned anchor.
- `docs/changelog/2026-12-13-crouch-hitbox-anchor-modes.md` — this session record.

# Validation and limits

- `python devscripts/spec-lint.py --changed --json`: zero errors. It reports the draft's not-yet-created setting and evidence events as missing, and an existing stale-review warning for `R-ARM-AIM-01`; no code/config was changed to satisfy those pending contract items.
- No build or gameplay run was started. There is no runtime proof or human acceptance claim.
- The working tree already contained unrelated dirty files from other work. They were left untouched.
