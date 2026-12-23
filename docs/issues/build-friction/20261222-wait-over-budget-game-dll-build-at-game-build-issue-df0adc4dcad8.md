# issue-df0adc4dcad8: Wait over budget: game-dll-build at game_build

## Human report (verbatim, immutable)

> game-dll-build wait at game_build exceeded the wait budget


## Agent suggestion

### 2026-12-22T18:56:16.671Z — player-header-reduction

Resource evidence for game-dll-20261222T183021759946Z-4933a8, related to issue-196c3045b4cb. Observed 1301 samples over 1355.235 s on 12 logical CPUs. At 18:48:17.195Z host CPU 100%, available RAM 466374656 bytes (97% used). Top processes at sample: Firefox PID 7276 other 64.130% one CPU / 5.344% host, mimita.exe PID 6804 59.129% / 4.927%, pythonw.exe PID 5876 52.363% / 4.364%, OpenCode.exe PID 24072 50.303% / 4.192%, mimita.exe PID 17000 47.950% / 3.996%. Concurrent game DLL compile, 10 jobs. Runtime journal run 20261222_160357 server-01 performance.server-tick-window identifies funcounterstrike on dust2cyberiav4, 19 NPCs and 0 players in a sampled window; frame cap/FPS at pressure instant unknown. See logs/2026-12-22/20261222_160357/server-01/events.jsonl and .dev/build-timings/game-dll-20261222T183021759946Z-4933a8.resource.jsonl. Pressure and competing processes observed, contribution to elapsed build time unquantified.
