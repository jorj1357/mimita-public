# Dev-loop launcher build action

## Task

- Session: `updater-stage1-cont`
- Issue: `issue-0bff776475f1`

## Changes

- Added `devscripts/dev_loop/launcher_build.py`, a root-dev-loop-owned action
  that requires an approved/queued coordination build request, refuses to run
  while another build is active, runs `launcher/build.bat`, records output
  under `.dev/launcher-builds/<utc>/`, copies the artifact, and writes
  `build-identity.json` with SHA-256 and size.
- Added the `launcher-build` request choice to `devscripts/dev_loop/cli.py` and
  wired `--build-request` plus requester identity for it.
- Added the `launcher-build` control handler in `devscripts/dev-loop.py` with
  build-idle rejection and completion/failure evidence.

## Decision record

- Problem: launcher code had no authorized root-dev-loop build path, while
  direct compiler use is forbidden.
- Options considered:
  1. Compile the launcher directly with `launcher/build.bat`. Rejected:
     bypasses the root dev-loop build authority and approval audit.
  2. Add a separate build loop. Rejected: violates one-loop authority.
  3. Add a dev-loop control action gated by an approved coordination request
     and existing build-idle guard. Chosen: preserves one builder and records
     evidence without changing game build ownership.
- Falsifiable check: an unapproved request is rejected; an approved request
  with no active build produces `.dev/launcher-builds/<utc>/result.json`,
  `build.log`, `MimitaLauncher.exe`, and `build-identity.json`.

## Verification

- `python -m py_compile devscripts/dev-loop.py devscripts/dev_loop/cli.py devscripts/dev_loop/launcher_build.py`
  passed.
- Build request `build-request-a0950889f2a1` was approved with
  `auto:peers_idle`; the dev-loop was restarted and
  `--request launcher-build --build-request build-request-a0950889f2a1`
  succeeded.
- Evidence:
  `.dev/launcher-builds/2026-12-20T19-39-36.961Z/result.json`,
  `return_code=0`, duration `29.75s`, artifact `MimitaLauncher.exe`
  `1604608` bytes, SHA-256
  `a88093b47b08b757de7ed9497c68a2b64e91f52d4b3f19e60e9f589a7018d521`.
- This proves the authorized launcher build path only. No launcher Stage 1
  channel/signed-manifest/update behavior or game runtime proof was run.

## Remaining

- Auto-approve the pending launcher build request when the active build clears,
  restart the checkout-owned dev-loop to load the new action, run
  `--request launcher-build`, and record the artifact identity.
- Implement exact-commit release build handling in the dev-loop.
- Implement the launcher/game Stage 1 client behavior and A/B/C runtime proof.
