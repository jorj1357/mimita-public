# Vehicle regressions

Domain regression index. Each linked record owns its chronology and evidence.

Entries: 2

---

## Entry 1 - Vehicle client mirror chassis box lost its collision offset

- Recorded: 2026-12-02
- Status: FIXED in game generation 982; human driving acceptance pending.
- Summary: The client mirror chassis box was centered at the entity origin while
  the server used the authored RocketSim hitbox offset.
- Detail:
  [vehicle-client-mirror-box-offset-REG-2026-12-02.md](vehicle-client-mirror-box-offset-REG-2026-12-02.md)

## Entry 2 - Vehicle trigger calibration learned a pressed trigger as rest

- Recorded: 2026-12-03
- Status: OPEN - controller triggers decode to 0 while held.
- Summary: Live R2/L2 raw axes reach 1.0 while normalized throttle/brake stay
  0.0. The trigger rest value is updated every poll, so a pressed value becomes
  the rest value.
- Detail:
  [vehicle-trigger-calibration-REG-2026-12-03.md](vehicle-trigger-calibration-REG-2026-12-03.md)
