# Stable idle foot plants and firearm pose priority

Date: 2026-12-05 (UTC)
Issue: `issue-7c963343e9bf`
User context: `ctx-cee546a7d93a`

## Work completed

- Recorded the user's report verbatim in the shared issue system.
- Added the animation decision contract to `docs/specs/animations/animations.md`:
  full arm/head aim priority for equipped weapons during ordinary movement,
  persistent idle ground targets, action-pose exclusions, and evidence targets.
- Added the physical barrel-to-screen-target contract to
  `docs/specs/weapons/weapons.md`, retaining barrel-driven shots and the
  existing server-authoritative collision/damage path.
- In `src/entities/animation-gait.cpp`, cache each grounded idle foot target and
  reuse it until horizontal hip drift exceeds 0.20 m. Moving gait invalidates
  the idle cache; existing teleport/avatar resets still clear gait state.
- In `src/entities/player-animation.cpp`, equipped weapons use full arm and
  head aim weight during normal pose composition. Existing selected-clip aim
  exclusions and exclusive action poses remain in force.

## Evidence and validation

- Source review found the idle branch was rebuilding targets from the animated
  foot offset every tick and then clearing `hasPlant`; physical weapon mode in
  `src/combat/weapon-fire-raycast.cpp` fires along the resolved barrel vector.
- `python devscripts/evidence-watch.py list --json` returned no live MiMITA
  processes. The latest dev-loop run was stopped (`20261205_193222`, mode 44,
  artifact `2026-12-05T18:06:42.732797Z`), so it does not prove these edits.
- Build note `37a3a45e8ad8` and approved request
  `build-request-d5f2df9f5147` were recorded. The approval evidence sampled
  94.3% CPU against a 90% cap (`over_limit=true`); a later one-second host
  sample reported 100% CPU and 1124.8 MiB available RAM. The build was not
  started while the resource limit was exceeded.
- No compiler run, test run, pinned runtime, physical-barrel alignment proof,
  or human visual acceptance was completed. The physical aim issue still needs
  visible target/barrel evidence before adjusting weapon sockets or shot logic.
- Focused behavior review followed `docs/skills/spec-behavior-review-v1.md`.

## Remaining proof

After the build request can safely run, publish and launch the exact candidate
through the root dev-loop. Observe a stationary idle stance and armed walking
with a rocket launcher plus another firearm. Capture stable plant targets,
arm/head aim diagnostics, camera target vs rendered barrel vs shot direction,
and authoritative target-hit evidence. Keep visible human acceptance separate
from the journals. Do not close the issue without this proof.
