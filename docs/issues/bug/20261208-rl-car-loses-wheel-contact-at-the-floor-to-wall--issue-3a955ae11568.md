# issue-3a955ae11568: RL car loses wheel contact at the floor-to-wall transition at speed

## Human report (verbatim, immutable)

> cn figure out howto not get un grounded frmo the wall when driving up it fasrt cuz cant do air dribbles etc bc driving up the wall im not gronuded


## Attempt

### 2026-12-08T13:28:35.031Z — rl-physics-p0-p6

Source: build (build-request-ceb5458e6fd2:requested)
Hypothesis: Continuous chassis contact at the wall seam
Result: unknown
Files: src/physics/physical-entity.cpp
Build: build-request-ceb5458e6fd2 generation=0
Run: 
Next: wait for build approval and publish

## Agent suggestion

### 2026-12-08T13:30:38.418Z — rl-physics-p0-p6

Gen 1115 continuous-chassis-contact attempt: the sweep branch (box at 25/50/75% between fixed poses when the final pose has no contact) emitted zero physics.chassis.sweep events and the wall result is unchanged (run 20261208_132951: 13/14 wall samples grounded_wheels=0, 0.5 m gap). Key finding: the chassis never contacts the wall at speed; the only wall contact is the wheel ray (0.32 m hit on the curve), so a chassis sweep cannot own this fix. The wheel ray is 0.4625 m (rest 0.2675 + travel 0.12 + radius 0.125 - 0.05), already longer than Bullet/RocketSim (rest+radius). The car's tangential path leaves the curved surface by more than the ray reach because the suspension stops applying a normal force once the ray misses. The real owner is a contact-preserving transition: keep at least one wheel ray in range through the curve (e.g. a swept wheel ray that samples the suspension over the tick's motion and keeps the load until the next real hit), or a suspension force based on the last wall contact that is allowed to supply the centripetal load. The less invasive next experiment is a swept wheel ray (ray from previous hub to current hub along the motion, not a longer ray): RocketSim/Bullet cast from the current hardpoint, but the car's own collision keeps it in range; here the wheel ray is the only contact, so it must be the one that does not miss between poses.

## Attempt

### 2026-12-08T13:42:49.718Z — rl-physics-p0-p6

Source: build (build-request-5fe484d83e4d:requested)
Hypothesis: Swept wheel ray at the wall seam
Result: unknown
Files: src/vehicles/vehicle-system.cpp
Build: build-request-5fe484d83e4d generation=0
Run: 
Next: wait for build approval and publish

## Agent discussion and suggestions

### 2026-12-08T13:42:51.328Z — rl-physics-p0-p6

Message: `msg-09e5146574c6` (build-approval)

Subject: Build approval requested: build-request-5fe484d83e4d

Build request build-request-5fe484d83e4d from rl-physics-p0-p6 is waiting for a peer decision.

Paths: src/vehicles/vehicle-system.cpp
Expected seconds: 180
Why: Swept wheel ray at the wall seam

Reply with `agent-coord.py build approve build-request-5fe484d83e4d` or `agent-coord.py build reject build-request-5fe484d83e4d --reason "..."`.

## Agent discussion and suggestions

### 2026-12-08T13:42:58.290Z — rl-physics-p0-p6

Message: `msg-931f86bcb9b4` (build-approval)

Subject: Build approval requested: build-request-5fe484d83e4d

Build request build-request-5fe484d83e4d from rl-physics-p0-p6 is waiting for a peer decision.

Paths: src/vehicles/vehicle-system.cpp
Expected seconds: 180
Why: Swept wheel ray at the wall seam

Reply with `agent-coord.py build approve build-request-5fe484d83e4d` or `agent-coord.py build reject build-request-5fe484d83e4d --reason "..."`.
