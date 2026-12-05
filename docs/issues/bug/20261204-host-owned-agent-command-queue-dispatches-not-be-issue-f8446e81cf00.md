# issue-f8446e81cf00: Host-owned agent command queue dispatches not_before_ms commands immediately instead of at their scheduled time

## Human report (verbatim, immutable)

> Observed while scripting an RL dodge sequence (not a user report): 19 vehicle_input/vehicle_teleport commands with not_before_ms offsets from 0 to 11.5 s were all read and dispatched in one host frame at 2026-12-04T04:59:46.06Z; the car received jump, dodge, three teleports, and an upside-down teleport in the same tick.

