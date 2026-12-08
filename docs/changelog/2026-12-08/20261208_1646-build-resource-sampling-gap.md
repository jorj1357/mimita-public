# Build resource sampling gap: generation 1122

## Observation

- Attempt `game-dll-20261208T160726165921Z-3a2670` ran from
  `2026-12-08T16:07:26.166Z` through `2026-12-08T16:09:43.934Z` (137.768 s,
  133 one-second resource samples). The machine reported 12 logical CPUs,
  99.047% mean host CPU, 100% peak CPU, and 2,271.8 MiB minimum available
  physical RAM.
- The attempt changed two `.cpp` files, compiled 3 translation units, reused
  729, and ended with 0 pending. Worker capacity fell from 7 to 2 and then 1
  during the preflight/compile interval.
- Compiler process samples included `cc1plus.exe` PID 28520 at a maximum
  43.581% per logical CPU (3.632% of whole-host capacity) with 711,839,744
  bytes RSS, and PID 8224 at 24.145% per logical CPU (2.012% whole host) with
  527,564,800 bytes RSS. Other peak samples included `remoting_network.exe`
  PID 7072 at 15.459% whole-host CPU, `FL64.exe` PID 21912 at 11.871%, and the
  MiMITA client PID 21480 at 11.119%. These are maxima from separate sample
  intervals and are not additive or causal evidence.
- Near completion, the server journal reported RPG mode, 4 NPCs and 1 player;
  its 61-tick window totaled 184.831 ms, including 155.844 ms AI time. The
  client frame window reported 57.63 FPS, p95 28.02 ms, with 59/59 frames over
  the 4.167 ms budget. Client mode was not independently verified.

## Missing evidence

- The resource sidecar marks matched pre-build CPU/RAM baseline and host commit
  charge/limit unavailable. The client mode is stale or unreported.
- No evidence ties host pressure to the 109.802 s `whole-game-entry.cpp`
  compile. The attempt measured high host CPU and memory use during the build,
  but the causal contribution is unknown.

## Follow-up

- The evidence and missing fields were appended to
  `issue-136d4553ff92`; the issue-linked question asks the build coordinator to
  review a typed attempt-start baseline and commit-charge/limit capture for a
  future natural build.
- No build was started, no process was stopped, and no build settings changed.
- Evidence files: `.dev/build-timings/game-dll-20261208T160726165921Z-3a2670.json`,
  `.dev/build-timings/game-dll-20261208T160726165921Z-3a2670.resource.json`,
  and `.dev/build-timings/game-dll-20261208T160726165921Z-3a2670.resource.jsonl`.
