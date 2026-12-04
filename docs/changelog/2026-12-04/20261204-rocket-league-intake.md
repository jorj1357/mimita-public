# Rocket League issue intake

Recorded five user-reported follow-ups:
- issue-52c98d955e08: pin the improved current behavior as a gold baseline before further changes.
- issue-9fcd3d35c0bc: powerslide, wheel friction, landing, wall grip and collision snagging.
- issue-326334491b04: ground powerslide, dodge cancellation and directional dead zones.
- issue-2beb0d13af90: client-visible ball hits missing server acceptance.
- issue-d5b0387a6b1c: investigate car NPC navigation and RLBot integration.

Linked the intake to existing Rocket League umbrella issue issue-e5a086b0a441 and recovery plan docs/specs/vehicles/rocket-league-recovery-plan.md. Existing recovery criteria already include zero wheel-ground bounce and smooth contact; new reports remain user-reported until measured.

Evidence: user says they are currently driving and that the mode has improved, with air roll working. `python devscripts/evidence-watch.py list --json` returned no processes, so the intake could not pin the active build/run or attach runtime journals. No code or behavior was changed and no build was requested.
