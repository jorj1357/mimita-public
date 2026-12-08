# Manifest snapshot timing in build history

## Problem and evidence

- Natural no-op attempt `game-dll-20261208T094646171806Z-26481c` completed in 3.733 seconds from attempt start to completion. It compiled 0 files, reused 730, had 0 pending, and changed no paths or headers.
- The largest named stage was `manifest_snapshot` at 1.214 seconds. The same attempt recorded `worker_launch_to_first_output` at 1.149 seconds, `source_snapshot` at 0.214 seconds, object-cache scan at 0.044 seconds, and the no-op phase at 0.012 seconds. Stage and phase intervals have different accounting scopes and are not additive.
- The raw timeline already contained the stage duration, but its saved postmortem and dashboard history did not surface it. Resource sampling recorded 83.301% mean CPU, 91.279% peak CPU, and 7,408,017,408 bytes minimum available RAM from five samples; per-process CPU and a matched prebuild baseline were unavailable.
- A separate natural attempt, G1124 (`game-dll-20261208T170307832871Z-707c34`), recorded `manifest_snapshot` at 2.888 seconds when reconstructed from its timeline. G1124 was a one-source edit and is not a no-op comparison.

## Decision

- Considered leaving stage timing only in JSONL. Rejected because the postmortem and recent build history need to explain no-op delay without parsing raw records manually.
- Chosen: preserve the existing stage event, add a typed `stage_durations_seconds.manifest_snapshot` field to the postmortem, and let recent history reconstruct it from the matching attempt timeline when older summaries lack it. This changes reporting only; build behavior and settings are unchanged.
- The falsifiable next check is the next natural no-op: its persisted postmortem or dashboard history should show the same `manifest_snapshot` duration from that attempt’s stage event. No build was initiated for this check.
- Durable decision: `docs/specs/dev-loop/build-why-and-postmortem.md`, Decision log, 2026-12-08, linked to `issue-136d4553ff92`.

## Changes and validation

- `docs/specs/dev-loop/build-why-and-postmortem.md`: added the typed stage map, source field, acceptance, and decision record.
- `devscripts/dev_loop/build_postmortem.py`: extracts the matching attempt's `manifest_snapshot` stage duration and stores the typed seconds map.
- `devscripts/dev_loop/gui.py`: recent history reconstructs missing stage data and displays the duration with its source.
- `python -m py_compile devscripts/dev_loop/build_postmortem.py devscripts/dev_loop/gui.py` passed.
- `git diff --check` passed for the changed spec and Python files.
- Direct payload inspection returned G1109 at 1.214 seconds and G1124 at 2.888 seconds; G1124's dashboard history model marked the latter as reconstructed. Live visual confirmation is still open.
- No build, test harness, build setting, or dev-loop/game process control was initiated in this work.
