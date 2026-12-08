# Per-translation-unit build timings in recent history

## Problem and evidence

- Natural attempt `game-dll-20261208T164554824346Z-4f41a6` published generation 1123 in 864.819 seconds from accepted request to ready. It changed two `.cpp` files and no headers; 3 translation units compiled, 729 were reused, and 0 remained pending. `changed_source_preflight` took 760.412 seconds. The HUD translation unit compiled in 750.915 seconds with 40.372 ms queue wait. `main-systems.cpp` compiled in 65.411 seconds after 693,379.073 ms in queue. The summary's `slowest_translation_units` field was absent even though the raw attempt timeline contained completed rows.
- The attempt had 748 one-second resource samples: mean host CPU 95.889%, peak 100%, and minimum available physical memory about 486 MiB. The matched prebuild resource baseline and host commit charge/limit were unavailable; aligned runtime mode and workload were unverified. These observations do not establish causal contribution.
- The next natural one-source attempt `game-dll-20261208T170307832871Z-707c34` published generation 1124. The request was accepted at `2026-12-08T17:03:03.474Z`; the attempt started at `17:03:07.832Z`; and the ready event arrived at `17:05:04.780Z`, for 121.306 seconds accepted-request-to-ready. The 115.925-second summary duration covers attempt start to summary completion. It changed only `vehicle-system.cpp`, had no header fanout, compiled 2 translation units, reused 730, and ended with 0 pending. `vehicle-system.cpp` compiled in 95.962 seconds with 3.945 ms queue wait; the generated identity provider compiled in 0.527 seconds with 0.244 ms queue wait. Changed-source preflight was 96.293 seconds; object-cache scan 0.067 seconds; link 5.684 seconds; coherence validation 2.373 seconds; publish 1.965 seconds. The separate driver compile phase was 0.864 seconds and excludes per-TU compile work; worker compile total 97.112 seconds includes it. The summary included typed per-TU rows.
- G1124 resource capture had 112 one-second samples, 89.246% mean host CPU, 100% peak, and 1.64 GiB minimum available RAM. Its matched prebuild baseline, host commit charge/limit, and independent client-mode confirmation were unavailable.

## Decision

- Considered relying on future build summaries to populate the dashboard. Rejected because generation 1123 would remain unexplained in recent history.
- Considered adding a second parser in the GUI. Rejected because it would duplicate the existing build-postmortem owner.
- Chosen: recent history reuses `build_postmortem._read_timeline_compile_details` only when a successful summary lacks `slowest_translation_units`, then marks the rows as reconstructed. This changes reporting only; it does not affect build scheduling or compilation.
- Durable decision: `docs/specs/dev-loop/build-why-and-postmortem.md`, Decision log, 2026-12-08, linked to `issue-136d4553ff92`.

## Changes and validation

- `docs/specs/dev-loop/build-why-and-postmortem.md`: added the typed per-TU row schema, source enum, dashboard acceptance, and decision record.
- `devscripts/dev_loop/gui.py`: recent successful build history reconstructs missing per-TU rows from its own timeline and labels those rows; persisted postmortem rows are used as-is.
- `devscripts/dev_loop/build_postmortem.py`: records `slowest_translation_units_source=postmortem` when typed rows are saved, and `null` when no rows exist.
- `python -m py_compile devscripts/dev_loop/gui.py` passed.
- `python -m py_compile devscripts/dev_loop/build_postmortem.py` passed.
- `git diff --check -- docs/specs/dev-loop/build-why-and-postmortem.md devscripts/dev_loop/gui.py` passed.
- Direct recent-history payload inspection returned the three reconstructed G1123 rows and the two saved G1124 rows. Live visual confirmation of the dashboard remains open.
- No build, test, setting change, or process control was initiated in this work. The natural builds above are separate evidence. Neither met the warm single-`.cpp` target of 10 seconds; no sub-1-second build was observed.
