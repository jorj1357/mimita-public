# issue-60befce68cb5: Wait over budget: game-dll-build at game_build

## Human report (verbatim, immutable)

> game-dll-build wait at game_build exceeded the wait budget


## Agent suggestion

### 2027-01-01T03:37:00.785Z — build-progress

Measured game-dll-20270101T025726724659Z-cdd22b (G1788), 2027-01-01 02:57:38–03:30:59 UTC. Total 1999.385 s, compile phase 1630.53 s, object scan 96.16 s, link 6.43 s. 99 compiled, 707 reused. Header attribution: multiplayer-context.h 83 TUs, luau-script-host.h 12, luau-app-ui.h 4 (may overlap). Host 12 logical CPUs, 1491 samples over 1999 s, mean CPU 80.4%, minimum available RAM 0.375 GiB. At 03:19:51 UTC CPU 96.2%, 528568320 bytes available; FL64.exe PID 8996 90.7% one CPU / 7.56% host, cpptools.exe PID 2148 81.7% / 6.81%, dwm.exe PID 920 79.2% / 6.60%. Runtime context had no reported game mode/map or NPCs; no active runtime journal identified. Worker capacity changed down to 1 repeatedly under pressure. Resource contention plausibly contributed to wall time; per-process causal share is unproven. Evidence .dev/build-timings/game-dll-20270101T025726724659Z-cdd22b.json and matching .jsonl and .resource.jsonl.
