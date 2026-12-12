# Task

- Task ID: issue-e5a086b0a441 follow-up triage
- Session ID: session-8f594ad45771
- Owner: rl-wall-camera-handling-triage
- Focus: Record wall-contact, ball-camera, powerslide and car-ball momentum feedback as measurable next work
- Summary: Appended the creator's new report to the existing Rocket League recovery issue and added evidence-driven follow-ups to the existing wall, camera/staged-mode, powerslide, and ball-dynamics issues. Source inspection found the relevant general mechanisms already present; no implementation or runtime proof was claimed.
- Status: triage recorded; behavior remains unverified
- Date, time, timezone: 2026-12-11T05:11:00Z
- Branch: codex/creative-studio
- Base commit: 8af2a754d7416ef1cc7421a3f2175a8a6b9c404d
- Final commit: none (uncommitted shared checkout)

# Pre-existing changes

- The checkout had extensive unrelated changes before and during this read-only investigation. `git status --short --ignore-submodules=all` showed unrelated edits across AGENTS.md, config, devscripts, docs, and source. This session changed no source/config files; issue-tool updates were appended only to the existing issue records listed below, plus this changelog.
- Files not created or modified by this session: all code/config/spec files; prior shared changes were preserved.

# Requested behavior

The creator reports that RL wall driving still loses contact unpredictably, especially entering and traveling along a wall; overhead ball cam can come too close or appear inside the car; ground powerslide remains hard to feel and should support a controllable full turn; rotating the car toward the ball should produce a more controlled soft touch; and a postmortem should wait until the mode reaches a creator-defined good-enough milestone. The exact user report was appended verbatim to `issue-e5a086b0a441`.

# Decision record

## Change: Add measurable follow-ups to the existing Rocket League issues instead of changing physics/config blindly

- Problem and observed evidence: The user says the mode is improving but wall handling remains untrustworthy, overhead ball cam obscures the car, and powerslide does not feel present. No MiMITA process was returned by `python devscripts/evidence-watch.py list --json` during this activation. Existing issue evidence shows wall scenarios have passed specific routes while extended-range queries were used; those passes do not establish unrestricted wall contact or creator acceptance. Source already contains camera distance/height/minimum-distance settings, a handbrake steering/friction path, and angular contact-point velocity.
- Options considered:
  1. Immediately raise wall adhesion, alter wheel JSON, or retune camera and powerslide values — rejected because no current live trace identifies the first failing owner, and broad tuning could mask lost real contact or regress accepted behavior.
  2. Treat existing scenario PASS results or source formulas as proof that the experience works — rejected because they cover only specific paths and have no current human acceptance.
  3. Append the exact report to the existing recovery issue, cross-link focused issues with falsifiable traces, and defer the postmortem until the creator says the mode is good enough — chosen.
- Chosen option and why this option: Existing issues/spec rules already own the behaviors. Keeping manual driving as the feel/acceptance authority and automating input/contact/camera/impulse measurement gives the next agent evidence without making another architecture or a blanket-physics rule.
- Falsifiable check: A fresh pinned visible `rl_arena` run must exercise a slightly misaligned ground-to-wall entry and sustained wall travel while recording each wheel's real query/contact and first loss tick; an overhead-ball route must show configured camera distance/height, car clearance and screen bounds without a camera point inside the car; powerslide must show accepted handbrake input, a nonzero handbrake blend, lateral velocity and responsive yaw; a matched pair of car-ball impacts varying only angular velocity must show the predicted contact-point velocity/impulse difference. Creator feel acceptance remains separate.
- Rollback: No source/config behavior changed. Issue discussion is append-only; if the proposal is rejected, append a correction on the same issues rather than erasing history.

# Specification alignment

- Current specification paths: `docs/specs/vehicles/rocket-league-recovery-plan.md`; `docs/specs/vehicles/rl-freeplay-1to1.md`; `docs/specs/vehicles/rocketsim-parity.md`; `config/cameras/vehicle-camera.json` (read only).
- Exact requirements: `R-RL-WALL-GROUND-01` and `R-RL-WHEEL-ADHESION-01` require real wheel contact for wall drive and prohibit zero-contact adhesion; `R-RL-CAMERA-NEAR-BALL-01` requires ball-cam distance/height and car visibility; current powerslide contract routes through `handbrakeVal` steering/friction curves and `vehicle.powerslide`; car-ball solver uses contact-point velocity. User's good-enough/postmortem timing is recorded as a sequencing preference on the recovery issue, not a new physics rule.
- Why the change follows the specification: The issue updates ask for current owner-level evidence and real human driving acceptance, and explicitly avoid replacing real contacts with a wall magnet or using source existence as runtime proof.
- Conflicts or decisions: “No wheels losing contact for any reason” is retained as the creator's concern, but the verification must classify expected individual-wheel changes at geometry transitions separately from unexplained total-support loss; no numerical tolerances were invented.

# Exact implementation changes

- None to source, configuration, or specifications.
- Appended the exact user report and one sequencing/evidence suggestion to `issue-e5a086b0a441`.
- Appended follow-up evidence requirements to `issue-3a955ae11568`, `issue-41547751ca1c`, `issue-326334491b04`, and `issue-2ba48bb85d4a`.

# Changed files and reverse steps

| File | Before | After | Why | Reverse |
|---|---|---|---|---|
| Existing issue records above | Existing append-only discussion | Added this report's follow-up/evidence suggestions | Preserve intent and direct next measurements | Append a correction if the proposal changes; do not delete the immutable quote |
| This changelog | Absent | Investigation record | Required session record | Remove only this file if the session record itself is superseded |

# Diagnostics

- Owner/category: Existing wheel-contact, camera-state, powerslide, and dynamic-contact owners.
- Input: User-described wall climb/travel, overhead ball, handbrake turn, and rotating car-ball contact.
- Decision: Do not change physics before a pinned observation identifies the first incorrect stage.
- Output: Suggestions appended to current canonical issues with trace fields and proposed controlled comparisons.
- Failure or rejection reason: No current game processes were available; no new behavioral claim is proven.
- Rate limiting: No new runtime diagnostics were added.

# Validation

- Focused specs and source read: recovery plan, Rocket League freeplay spec, RocketSim parity, wall issue evidence, camera config/owner, powerslide owner, and dynamic-pair contact solver.
- Runtime query: `python devscripts/evidence-watch.py list --json` returned `{"diagnostics": [], "processes": []}`.
- Build status: no build requested; no compiler or worker invoked.
- Runtime evidence: no run started, attached, or controlled. Existing logs/spec history were read only.
- Changelog validation: pending below.

# Measured evidence

- Ball camera currently configures `distanceM=2.60`, `heightM=1.20`, `minCarDistanceM=1.40`; source chooses these values and applies the vehicle camera collision response. This is source/config evidence only, not proof of the overhead case.
- `src/physics/physical-entity.cpp` computes both bodies' point velocities as linear velocity plus angular velocity crossed with contact offset before calculating normal contact speed. This confirms a code path exists; no matched live impact comparison was run.
- Earlier wall evidence cited in the existing wall issue is route-specific and included extended reach; it does not establish continuous real contact in the newly described path.

# Regression review

- Regression entry appended: no.
- Why this is or is not a confirmed regression: No current before/after runtime was observed; the message reports still-unreliable behavior, while historical routes cover different paths.
- Related regression paths: `docs/specs/vehicles/rl-freeplay-1to1.md` and linked issue discussion.

# Human acceptance

- Visual review: not performed.
- Gameplay review: not performed.
- Multiplayer review: not performed.
- Still unverified: wall climbing/traversal, overhead ball cam, powerslide 360/control feel, angular soft-touch effect, and the creator-defined good-enough postmortem milestone.

# Agent handoff context

- Owner: unassigned existing issue owners; no implementation claim taken.
- Focus: Run one visible, pinned Rocket League slice at a time; inspect event evidence before touching JSON/physics values.
- Files to check: `docs/issues/bug/20261208-rl-car-loses-wheel-contact-at-the-floor-to-wall--issue-3a955ae11568.md`, `docs/issues/bug/20261204-rocket-league-controls-ground-powerslide-dodge-c-issue-326334491b04.md`, `docs/issues/bug/20261125-build-a-rocket-league-style-mode-through-staged--issue-41547751ca1c.md`, `docs/issues/bug/20261126-arena-ball-loses-speed-5x-faster-than-rocket-lea-issue-2ba48bb85d4a.md`.
- What another agent should not redo: Re-prove that source has a handbrake curve, ball-cam JSON distance/height settings, or angular point-velocity arithmetic; those are already confirmed by source inspection.
- Next exact step: Start from `docs/specs/vehicles/rocket-league-recovery-plan.md`, inspect current issue owner/build/run state, then perform the human-driven overhead-camera or wall-contact route with bounded owner diagnostics.

## Coordination reconciliation

- The first edit-commit used PowerShell's uppercase SHA-256 and recorded conflict-2d60826d5dcb. No concurrent content change occurred. The same file's lowercase SHA-256 matched the leased content and committed. Decision decision-aacfbeb4f313 records this false conflict; occurrence appended to issue-98e799cf5be5.

