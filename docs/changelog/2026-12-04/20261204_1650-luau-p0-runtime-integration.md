# Luau P0 runtime integration

## Goal

Start the Creator Studio code-editor path with the pinned Luau compiler and VM
inside the existing hot-reloadable game generation, then prove it through the
root dev-loop and that executable's canonical runtime journal.

## Changes

- Pinned Luau 0.748 at `3d91c9d5c280c95bfc4be63aac46012cf861d394` as
  `external/luau`.
- Assigned only Luau Common, Ast, Bytecode, Compiler, and VM C++ sources to the
  game owner and added their public include roots to the root game worker.
- Included the Luau submodule pointer in the source identity fingerprint.
- Added `LuauRuntime::execute` with a 256 KiB source cap, 8 MiB allocator cap,
  and 100,000 VM safepoint cap; registered the `luau_eval` in-game terminal
  command. No MiMITA game API is exposed to these scripts yet.
- Updated the Luau spec with P0 harness events and current pin/source ownership
  facts.

## Evidence

- Approved request `build-request-75139a414e2d` published
  `game-dll-20261204T173050798662Z-31ca4c`, generation 1030, DLL SHA256
  `77ee915ec611310e41de93d98fb4b8d5e484e9fe382a02593a26a9fb0ebfd15a`.
  The postmortem reports 727 source TUs, 300 compiled, and 428 skipped (the
  counters sum to 728, so their domains need reconciliation). It took 388.734
  seconds wall time (385.125 worker; 377.640 compile, 3.359 link, 0.328
  publish). Resource sampling captured 351 points over 388.718 seconds, with
  80.313% mean CPU, 100% peak CPU, and 689.32 MiB minimum available RAM. The
  retained per-attempt postmortem is
  `.dev/build-timings/game-dll-20261204T173050798662Z-31ca4c.json`.
- Isolated dev-loop run `20261204_174051` pinned generation 1030, as recorded
  in `run.json` and `build_identity.source_validation`. In
  `client-01/events.jsonl`, `luau_eval return 1 + 2` compiled and executed;
  malformed syntax emitted `luau.runtime.execution.failed`; and an infinite
  loop was stopped at 100,001 safepoints against the 100,000 limit. The proof
  task is `task-proof-f063b20b7621` (verified). The run was stopped and its
  journals retained. The dev-loop startup later reported that the test client
  never produced `vehicle.input.local`, so this run is not accepted as a full
  test-run lifecycle or gameplay proof.
- The same idle client journal reported 240 FPS target with two adjacent
  60-frame windows: first max 3.8365 ms and 0/60 over budget; second max
  4.4790 ms and 1/60 over budget. The server recorded 60.0 Hz. There was no
  seated local driver, so this is diagnostic idle evidence only and does not
  prove 240 FPS under the requested workload.

## Limits

This is the interpreter/harness stage only. The Luau API has no game bindings,
world-project persistence, tick scheduler, editor UI, or generation state
transfer. No audio editor, video editor, sandwich-shop game, full code editor,
240 FPS workload acceptance, or human acceptance is proven here.
