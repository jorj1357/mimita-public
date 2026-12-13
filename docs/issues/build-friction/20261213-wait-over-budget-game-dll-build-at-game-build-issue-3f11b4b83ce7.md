# issue-3f11b4b83ce7: Wait over budget: game-dll-build at game_build

## Human report (verbatim, immutable)

> game-dll-build wait at game_build exceeded the wait budget


## Agent suggestion

### 2026-12-13T20:02:28.417Z — mimita-window-close-continuation

Measured cause for the 2026-12-13T18:49 game-DLL wait overrun (attempt game-dll-20261213T184928955535Z-8876c5, agent mimita-window-close-continuation observer + postmortem, ~20:02Z). Direct observation: attempt started 18:49:28.988Z, did not publish, and was terminated at 19:49:35Z as attempt_timeout: worker_error='whole DLL build attempt exceeded 3600s during worker', total_seconds 3602.922, attempt_timeout_seconds 3600. Postmortem .dev/build-timings/game-dll-20261213T184928955535Z-8876c5.json: last progress phase=compile compiled=458/739 failed=0 errors=0, so this was NOT a compile or link failure; phase_durations_ms was empty; budget note expected 900 s and class over-2x (overrun 2702.922 s). Resource samples: mean host CPU 90.51%, peak 100%, minimum available memory 37.4 MB. Postmortem suggestions: 'Move concurrent builds/tests off the critical path or schedule off-peak' and 'Max per-TU queue wait is 3177.8s' (the progress file also shows a 1,258,528 ms queue wait), i.e. worker-pool starvation/contention under host_saturated_aggressive_jobs. Inference (not proven cause): the 1-job compile rate on a 100%-CPU, <40 MB-free host coupled with concurrent cold build/test runs made 739 TUs exceed the 3600 s hard timeout. A separate telemetry gap is recorded by the coordinator for this attempt: resource sampling raised PermissionError on .dev/build-timings/game-dll-20261213T184928955535Z-8876c5.resource.jsonl (gap_key build-resource-sampling:game-dll-20261213T184928955535Z-8876c5), so the per-process attribution is unavailable; the host-level samples above are the only aligned evidence. Suggested next check: before the next whole-game build, require no concurrent compile/test process and record queued-TU count + available RAM at start; if 739 TUs still exceed 900 s at 2+ jobs on an idle host, raise the note budget instead of the 3600 s timeout. Canonical issue: issue-c260b5d28396.
