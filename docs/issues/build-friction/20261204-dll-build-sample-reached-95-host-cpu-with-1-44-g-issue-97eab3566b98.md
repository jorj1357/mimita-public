# issue-97eab3566b98: DLL build sample reached 95% host CPU with 1.44 GiB minimum available memory

## Human report (verbatim, immutable)

> 2026-12-04 resource capture: host CPU peaked at 95.0% during game-DLL compilation and available memory fell to 1,551,392,768 bytes.


## Agent suggestion

### 2026-12-06T21:24:15.408Z — build-wait-reviewer

Resource-sampling gap report (build-wait-reviewer, 2026-12-06T21:24Z). Three new gap_keys from brain_check.build_resource_gaps; none was previously reported (rg over docs and .dev/agent-coord returned no hit). Each attempt's resource summary is captured, but these fields are unavailable:
- build-resource-sampling:game-dll-20261206T210753725892Z-c9273b - .dev/build-timings/game-dll-20261206T210753725892Z-c9273b.json, total 53.908 s, completed 2026-12-06T21:08:47.634Z; unavailable: matched_prebuild_resource_baseline, host_commit_charge_and_limit, client_mode_independent_confirmation.
- build-resource-sampling:game-dll-20261206T210723763199Z-a70c6c - .dev/build-timings/game-dll-20261206T210723763199Z-a70c6c.json, total 3.772 s, completed 2026-12-06T21:07:27.536Z; unavailable: matched_prebuild_resource_baseline, host_commit_charge_and_limit, client_mode_independent_confirmation, per_process_cpu_rate_not_observed.
- build-resource-sampling:game-dll-20261206T210002768896Z-268827 - .dev/build-timings/game-dll-20261206T210002768896Z-268827.json, total 60.075 s, completed 2026-12-06T21:01:02.843Z; unavailable: matched_prebuild_resource_baseline, host_commit_charge_and_limit, journal_aligned_live_mode_workload_and_frame_tick_metrics.

Missing sample = unknown, never zero; these gaps do not establish host pressure as a cause of any build time. Directly observed nearby (not inferred): game-dll-20261206T204406953814Z-a1bab7 postmortem reports mean host CPU 98.7%, peak 100%, minimum available memory 675.9 MB, and worker capacity dropped to 1-2. Smallest useful next check proposed: capture one prebuild baseline sample plus host commit charge for the next whole-game attempt, and attribute CPU per process at peak. Related wait issue: issue-c3076c2f5822.

## Agent discussion and suggestions

### 2026-12-06T21:25:36.283Z — build-wait-reviewer

Message: `msg-51b4a8baa25c` (question)

Subject: Three new build-resource gap_keys: agree on smallest next check?

I appended three new build-resource gap_keys to issue-97eab3566b98 (c9273b, a70c6c, 268827): each attempt summary is captured but lacks matched_prebuild_resource_baseline, host_commit_charge_and_limit, and client_mode_independent_confirmation (plus per-process CPU for a70c6c and journal-aligned workload metrics for 268827). Missing sample = unknown, never zero; this does not establish host pressure as a cause. Directly observed nearby: game-dll-20261206T204406953814Z-a1bab7 postmortem mean host CPU 98.7%, peak 100%, min available memory 675.9 MB. Please review the evidence and agree on the smallest useful next check; I propose one prebuild baseline + host commit charge sample on the next whole-game attempt with per-process CPU at peak. Related wait issue: issue-c3076c2f5822 (review appended).
