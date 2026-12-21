# Fix movement with replay capture off

## Session

- Session work-0c5e0b7f7db2
- Owner movement-followup
- Issue issue-2d5ecc26fffc
- Rule R-MOVE-SIM-REPLAY-01

## Change

The replay-inactive early return also skipped the fixed gameplay tick. Remove
that return, keep replay updates conditional, and restore the capture setting
after playback. Refresh the generated packet ledger after a stale-line check
blocked the first build. Add the isolated movement regression scenario.

## Decision record

### Change: Separate gameplay ticking from replay capture

- Problem and observed evidence (run/issue link): Payload mode 79 starts with
  replay_record 0. Run 20261221_040806 moved after enabling capture. The user
  confirmed movement after the fix. See issue-2d5ecc26fffc and the decision
  log in docs/specs/movement/movement.md.
- Options considered:
  1. Force recording on. Rejected because it changes the requested capture
     setting and incurs recording work.
  2. Remove the early return and gate replay work. Chosen because the gameplay
     clock must advance independently of capture.
- Why this option: It preserves the existing simulation owner and capture
  setting without a second movement path.
- Falsifiable check (event or metric that proves it worked): The scenario
  observes start and end movement events, positive simulation ticks, and
  distinct positions with capture both off and on.
- Rollback: Revert the replay tick change and scenario together. Restore the
  generated ledger only if its source inputs also revert.

## Evidence

Generation 1441 published successfully in
game-dll-20261221T041351820343Z-7c787f. The postmortem recorded 124.08 seconds
total and a 34.07 second longest compile. The first attempt failed its packet
ledger check before compiling.

Run 20261221_042057 produced 31.30 and 30.22 units of displacement with capture
off, and 29.31 with capture on. All nine canonical scenario assertions passed
against the live journal. A zero-tick, zero-position negative control failed.
The scenario is devscripts/scenarios/movement_replay_capture_v1.json.
The evidence report is .dev/scenario-results/movement-replay-evidence-20261221_042057.json.

The normal scenario CLI could not reach the daemon from this sandbox. The
isolated commands and canonical evaluator were exercised separately. Physical
WASD injection was not verified. The stop command reported a Windows credential
error, and the owned PIDs were absent after the session exited.
