# issue-c182417b64c2: Long-lived MiMITA server journal consumes 1.48 GiB with 8.0 GiB free on C:

## Human report (verbatim, immutable)

> Observed at 2026-12-01T01:33:35.719Z: active run 20261130_072103 had 16 server journal segment files totaling 1,518.4 MiB, after starting at 2026-11-30T07:21:03.588Z; C: had 8.0 GiB free of 475.8 GiB. Server PID 22412 was running Counter-Strike on dust2cyberiav4 with 9 NPCs and 0 players. A 2.018-second sample measured 4.84% whole-host CPU and 353.6 MiB private memory. A nearby 1-second server tick window reported actual_hz 30.57, 4/31 ticks over 16.667 ms (12.9%), 0/31 over 100 ms, and 17 ms skipped by catchup cap. This is one observed run/window; growth rate, cause, disk reserve policy and causality between logging and tick misses are unknown.

