# issue-02d46084c17a: vehicle_freeplay with weapon set 1: client spawns but auto-seat never fires after SpawnAck

## Human report (verbatim, immutable)

> Observed while freezing controls on generation 1007: runs 20261203_223315 and 20261203_223500 (mode 60, rl_arena, profile weapon_set 1) reached server.actor.spawn_activated but logged zero vehicle.auto_seat and zero vehicle.input.local for 120 s; the identical run with weapon_set 2 (20261203_220633) seated immediately.

