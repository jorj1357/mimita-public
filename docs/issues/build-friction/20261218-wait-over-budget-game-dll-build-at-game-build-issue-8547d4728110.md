# issue-8547d4728110: Wait over budget: game-dll-build at game_build

## Human report (verbatim, immutable)

> game-dll-build wait at game_build exceeded the wait budget


## Agent suggestion

### 2026-12-19T04:43:36.865Z — projectile-variants

Resource observation 2026-12-19T04:43Z, instantaneous dev-loop status: game DLL build phase building, 786 sources, jobs=1, host-saturated-aggressive-jobs, cpu=65%, available RAM=1004.4 MB; 12 logical CPUs. Prior 2 s process sample at 04:40:23Z: mimita.exe PID 7920 297.7% per logical CPU / 24.8% machine, FL64.exe PID 3676 283.6% / 23.63%, pythonw.exe PID 4836 213.3% / 17.77%, Code.exe PID 3900 138.3% / 11.52%. Dev-loop reports client 7920 on rl_arena, mode and NPC count unverified; runtime journal C:/mimita-v9/logs/2026-12-19/20261219_015012/dev-loop/events.jsonl. No attribution of pressure to this build; sample predates build. Feature issue issue-262045b7fd88.

## Agent suggestion

### 2026-12-19T05:13:32.344Z — projectile-variants

Build-friction evidence: game-dll-20261219T045657281724Z-0b80b4 started 04:56:57Z, still compiling at 05:12:45Z (>948s vs 300s note). Snapshot includes peer map-config.h and map-editor.h changes plus server-npcs.cpp. Timeline .dev/build-timings/game-dll-20261219T045657281724Z-0b80b4.jsonl; resource capture unavailable (PDH counter failure). Host sample 05:13:08Z, per-process 4.8–5.9s on 12 logical CPUs, available 2581 MB: FL64.exe PID 3676 114.3% per core / 9.5% machine; mimita.exe PID 4144 86.6% / 7.2%; pythonw.exe PID 4836 86.1% / 7.2%; MsMpEng PID 6944 67.1% / 5.6%; Code PID 3900 62.2% / 5.2%. PID 4144 is an unverified server, command line says team_deathmatch, map mimita-pipes, npcs 1; evidence-watch found no journal, so live mode, workload and tick rate remain unknown. No attribution of delay to this server. Related issue-262045b7fd88.
