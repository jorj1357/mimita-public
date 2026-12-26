# Ground walking direction probe

# Task
- Session ID: work-09accceb2087
- Owner: ground-walk-turn-test
- Focus: Ground walking velocity
- Status: Runtime baseline recorded
- Context: ctx-8b8bcfb2e93c, issue-0192328187b8

# Decision record
- Problem and observed evidence: Grounded turns retain perpendicular velocity in the live run. At tick 333, velocity was approximately (6.667, -14.319, 0) after switching left.
- Options considered: A finite flat fixture was chosen for the runtime measurement. A synthetic physics test alone would not establish live behavior. A truly infinite plane would require additional world support.
- Chosen option: Record the normal input and simulation path on a 2048 m square flat fixture.
- Falsifiable check: The recorded client ticks show grounded state and velocity across all four 300-tick commands.
- Design reference: docs/specs/movement/movement.md. No movement rules changed.

# Exact implementation changes
- assets/maps/ground_walk_probe.glb and config/maps/ground_walk_probe.json provide the flat test fixture.
- No movement code changed.

# Validation
- Isolated run 20261224_191424 used game generation 1555 and EXE source generation 9, with pending unrelated source changes.
- Forward, left, forward, right commands each ran for 300 ticks. Short gaps of 5 to 8 ticks occurred between commands.
- All 1226 recorded client ticks were grounded. At tick 333 velocity was (6.667, -14.319, 0). At tick 641 it was (12.116, -6.667, 0).
- The old perpendicular component took roughly 88 to 92 ticks from the switch sample to drop below 0.1 m/s.
- Recording: devscripts/scenarios/user/scenario-20261224_191438-ground_walk_probe.jsonl
- Journal: logs/2026-12-24/20261224_191424/client-01/events.jsonl
- No airborne or bhop behavior tested.

# Human acceptance
- Grounded direct steering remains unimplemented and needs a separate change.
