// 2026-09-06 12:00 EST
/* purpose
* provide one consistent raw-evidence template for AI session changelogs
* preserve branch, commit, timestamp, path, line, and validation facts
* connect work to specifications, skills, tests, logs, features, and regressions
* this file DOES NOT replace the feature record
* this file DOES NOT rewrite historical changelogs
* this file DOES NOT claim human acceptance that did not happen
*/

# Rocket League issue and spec intake

# Task

- Task ID: session-20261207-192616
- Session ID: session-20261207-192616
- Owner: rl-issue-spec
- Focus: Organize Rocket League implementation report
- Summary: Created an unassigned Rocket League parent issue with seven ordered child tasks, placing ball prediction/server reconciliation first. Added the user-reported camera, movement, collision visualization, seat-entry, arena material, and integrated proof requirements to the Rocket League spec as a draft, with explicit open decisions and cross-owner routing. Added exact RocketSim and official Bullet GitHub repositories to the existing credits file.
- Status: Complete; no behavior implementation or runtime test performed
- Date, time, timezone: 2026-12-07T19:26:17+00:00
- Branch: codex/creative-studio
- Base commit: fa2a9e59cb0530a8bb799f1d900e81e32b531f3c
- Final commit: fa2a9e59cb0530a8bb799f1d900e81e32b531f3c

# Pre-existing changes

- `git status --short` could not complete because Git attempted to read the
  restricted `external/libjuice` submodule metadata (`Permission denied`).
  Pre-existing dirty paths therefore cannot be stated reliably from that
  command; unrelated content was preserved.
- Files known to be edited by this session are listed below.

# Requested behavior

- User's first priority: “ball behavior is a big issue tho lets do that frst
  like consistent smooth movement of the ball 100% of thetime.”
- Organize all newly reported Rocket League requirements under a parent issue
  with ordered smaller tasks; retain existing focused issues and specs.
- Add arena-safe and editable camera settings, requested player presets, car
  movement/supersonic behavior, collision and contact debug modes, driver-seat
  input default, boost-pad/wall visuals, and cross-slice proof requirements.
- Preserve the newly improved landing behavior; identify exact RocketSim and
  Bullet repositories in the existing credits document.
- The existing `config/cameras/vehicle-camera.json` already sets distance to
  2.20 m, height to 0.90 m, pitch to -7 degrees, and FOV to 110 degrees. The
  draft records that as verified repository state, not new implementation.

# Decision record (required for every source or config change)

Repeat this block once per change. A source or config change with no rejected
alternative or no falsifiable check is incomplete.

## Change: organize Rocket League work without duplicating its focused issues
- Problem and observed evidence (run/issue link): The user added a broad set of
  camera, ball, movement, collision, seat, and arena-visual observations. The
  repo already has focused physics/control/ball issues, and the accepted-route
  candidate is tracked in `issue-52c98d955e08`.
- Options considered:
  1. Put every behavior under the existing physics issue — rejected because
     camera, seat, and arena visuals cross owners and would blur that contract.
  2. Create a second set of isolated bug tickets — rejected because ball and
     control work already have focused issue records.
  3. Create one coordination parent with ordered tasks linked to the existing
     focused issues — chosen.
- Why this option: one place can sort the new report while existing behavior
  issues remain authoritative for their specific evidence and implementation.
- Falsifiable check: `agent-coord issue readiness issue-76c1a6c2ff82` reports
  ready with score 10/10 and seven tasks; `rl-ball-authority` is the first and
  only high-priority child task; `rl-integrated-proof` depends on slices 1–6.
- Rollback: mark the parent superseded and close its coordination tasks after
  transferring any new context to the existing focused issue; revert the
  documentation/credits edits if the contract is rejected.

# Specification alignment

- Current specification paths: `docs/specs/vehicles/rocketsim-parity.md`,
  `docs/specs/vehicles/rocket-league-recovery-plan.md`,
  `docs/specs/vehicles/rl-freeplay-1to1.md`.
- Exact requirements: ball motion across prediction/server handoff is first;
  protect reported good landing behavior; every behavior pass measures the
  240 FPS client and 60 Hz server targets; behavior requires pinned live proof.
- Why the change follows the specification: the additions are explicitly
  marked DRAFT, preserve existing owner boundaries, and defer disputed numeric
  thresholds until the relevant owners review them.
- Conflicts or decisions: camera, seat, and visual settings cross owners; the
  spec names their routing and requires owner-spec agreement before
  implementation. Preset 2 and several measurable thresholds remain open.

# Exact implementation changes

## File: `docs/specs/vehicles/rocketsim-parity.md`

- Lines/functions/headings: §8.1 and the §11 decision log.
- Old content or behavior: the latest camera, contact-marker, seat, and visual
  requests were only in the transient report; ball handoff remained first but
  was not sorted with these new tasks.
- New content or behavior: adds a draft intake contract, seven ordered task
  links, the verified current camera configuration plus a proposed ball-camera
  extension, dated Lethamyr/Squishy values, proof observations, open decisions,
  and cross-owner routes.
- Reason: cold agents can find and sort the requirements while retaining the
  physics spec's existing authority.
- Why unrelated behavior is preserved: no implementation code or existing
  physics thresholds were changed; landing is called out as a non-regression.

## File: `CREDITS-AND-INSPIRATION.md`

- Added exact RocketSim and official Bullet GitHub URLs, reference roles, the
  existing RocketSim commit pin, and a reminder to pin Bullet's exact revision
  before a comparison/integration decision.

## File: `docs/issues/capability/20261207-rocket-league-end-to-end-implementation-backlog-issue-76c1a6c2ff82.md`

- Added an append-only parent report linked to existing Rocket League physics,
  ball, controls, and all-mode performance issues. Added seven unassigned tasks;
  the integrated-proof task depends on the six feature slices.

# Changed files and reverse steps

| File | Before | After | Why | Reverse |
|---|---|---|---|---|
| `docs/specs/vehicles/rocketsim-parity.md` | Existing creator decisions | Added DRAFT intake and decision record | Durable sorted contract | Revert §8.1 and decision row |
| `CREDITS-AND-INSPIRATION.md` | RocketSim only | Added official Bullet repo link | Keep primary engineering references findable | Remove added link paragraph |
| New issue detail and coordination tasks | None | `issue-76c1a6c2ff82` + seven tasks | Sort requests without duplicating owners | Supersede parent and close/reassign tasks |

# Contract / ABI changes

- None. No runtime or public interface was changed.

# State / schema changes

- None. Example JSON in §8.1 is a draft only; no config schema was edited.

# Deleted paths

- None.

# Diagnostics

- No gameplay diagnostics or code changes were made. Issue intake records the
  direct evidence-watch result; gameplay reproduction remains open.

# Validation

- `python devscripts/evidence-watch.py list --json`: `diagnostics=[]`,
  `processes=[]`; no live RL process existed to inspect. Runtime proof is not
  claimed.
- Verbatim user request is stored once in the coordination brain as
  `ctx-6aa70afae491` and linked to `issue-76c1a6c2ff82`.
- `python devscripts/agent-coord.py issue readiness issue-76c1a6c2ff82`:
  ready, score 10/10, seven child tasks.
- Documentation lint and changelog validation are recorded after execution.
- No build or test run was requested or performed; no behavior was implemented.
- Output: `issue-76c1a6c2ff82`, draft §8.1 in `rocketsim-parity.md`, and the
  upstream links in `CREDITS-AND-INSPIRATION.md`.

# Measured evidence

- Before values:
- After values:
- Timestamps:
- Tick/frame/network measurements:

# Regression review

- Regression entry appended: yes/no
- Why this is or is not a confirmed regression:
- Related regression paths:

# Human acceptance

- Visual review:
- Gameplay review:
- Multiplayer review:
- Still unverified:

# Agent handoff context

- Owner: rl-issue-spec
- Focus: Organize Rocket League implementation report
- Files to check:
- What another agent should not redo:
- Next exact step:

# Automatic evidence

- Branch/base/final: codex/creative-studio / fa2a9e59cb0530a8bb799f1d900e81e32b531f3c / fa2a9e59cb0530a8bb799f1d900e81e32b531f3c
- Git status: captured below
- Diff stat: captured below
- Build identity: {"dev_loop": {"build_authority": "dev-loop", "build_status": "published_stale", "latest_build_stale": true, "latest_successful_build": "2026-12-06T19:03:00.569282Z", "latest_successful_build_id": "2026-12-06T19:03:00.569282Z:932e6f5d13b5e7eb074e3fa18d83c02a8a72de1b80bf014ce6ef738165faed2f", "latest_successful_source_generation": 5}, "game_current": {"build_mode": "debug", "code_hash": "91e441a40e180d394fecedae16d37a24ccc5aaa4d1596b007795221709046ea8", "dll": "build\\game\\generation-1092\\game-g1092.dll", "generation": 1092, "revision": "6963dee4d827d72d72740440d9825a67018bb98477b4b253af7a5735d9a58cc0", "status": "ok"}, "game_ready": {"dll": "build\\game\\generation-1092\\game-g1092.dll", "generation": 1092, "published_utc": "2026-12-06T23:20:42.429Z", "revision": "6963dee4d827d72d72740440d9825a67018bb98477b4b253af7a5735d9a58cc0", "status": "ready"}, "progress": {"compiled": 20, "elapsed_s": 262.01, "phase": "build_complete", "result": "success", "skipped": 67, "updated_utc": "2026-12-06T19:02:57.551Z"}}
- Generation: 1092
- Artifact: build\game\generation-1092\game-g1092.dll
- Journal path: C:\mimita-v9\logs\2026-12-07\20261207_190347_01\server-01\events.jsonl
- Session ID: session-20261207-192616

# How to reverse

- Uncommitted source file: `git checkout -- <file>`
- Deleted file: `git restore --source=<base> -- <file>`
- Committed change: `git revert <commit>`
- Generated file: rerun its generator
- ABI/state/schema change: restore the old generation and state backup; do not
  assume a migration reverse is automatic.
- Reverse only files touched by this session. Preserve pre-existing changes.

# Related feature record

- Feature path:

## Captured git state

```text
(clean)
```

## Captured diff stat

```text
(no unstaged diff)
```

## Captured changed paths

```text
(no unstaged diff)
```

## Captured build identity

```json
{
  "dev_loop": {
    "build_authority": "dev-loop",
    "build_status": "published_stale",
    "latest_build_stale": true,
    "latest_successful_build": "2026-12-06T19:03:00.569282Z",
    "latest_successful_build_id": "2026-12-06T19:03:00.569282Z:932e6f5d13b5e7eb074e3fa18d83c02a8a72de1b80bf014ce6ef738165faed2f",
    "latest_successful_source_generation": 5
  },
  "game_current": {
    "build_mode": "debug",
    "code_hash": "91e441a40e180d394fecedae16d37a24ccc5aaa4d1596b007795221709046ea8",
    "dll": "build\\game\\generation-1092\\game-g1092.dll",
    "generation": 1092,
    "revision": "6963dee4d827d72d72740440d9825a67018bb98477b4b253af7a5735d9a58cc0",
    "status": "ok"
  },
  "game_ready": {
    "dll": "build\\game\\generation-1092\\game-g1092.dll",
    "generation": 1092,
    "published_utc": "2026-12-06T23:20:42.429Z",
    "revision": "6963dee4d827d72d72740440d9825a67018bb98477b4b253af7a5735d9a58cc0",
    "status": "ready"
  },
  "progress": {
    "compiled": 20,
    "elapsed_s": 262.01,
    "phase": "build_complete",
    "result": "success",
    "skipped": 67,
    "updated_utc": "2026-12-06T19:02:57.551Z"
  }
}
```
