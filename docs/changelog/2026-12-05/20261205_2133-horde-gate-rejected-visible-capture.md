# Task

- Task ID: Juggernaut Horde performance continuation
- Session ID: session-f45834d6bee8
- Owner: juggernaut-horde-performance
- Focus: Evaluate a continuous visible client window and matched server performance gate on the pinned Horde run.
- Summary: Captured 65.313 seconds of visible-window checks and evaluated the run against the 60-second goal gate. Gate rejected the candidate on focus, frame budget/sample sufficiency, server tick rate, late ticks, dropped steps, and incomplete raw tick coverage. Appended the result to issue-8bfc1ca56222.
- Status: FAIL; goal remains active.
- Date, time, timezone: 2026-12-05T21:37:06Z
- Branch: current shared checkout (not changed)
- Base commit: not recorded in this activation
- Final commit: none

# Pre-existing changes

- Exact status output: shared checkout had numerous pre-existing modified and untracked files; none were reverted or claimed here.
- Files not created or modified by this session: all source/config files and the persistent goal attachment.

# Requested behavior

Continue the persistent Horde performance goal; prioritize visible rendered 240 FPS and matched 60 Hz on `dust2cyberiav4`, with geometry/network regression required before release.

# Specification alignment

- Current specification paths: `devscripts/perf-goal-gate.py` (tool); persistent goal attachment `goal-objective.md`.
- Exact requirements: continuous visible-window proof, all frames <=4.167 ms and at least 14,400 frame samples; server per-second rates 59.9–60.1 Hz with raw tick evidence.
- Why the change follows the specification: this activation records the measured gate failure without weakening thresholds or claiming acceptance.
- Conflicts or decisions: no new decisions.

# Exact implementation changes

## File: `docs/issues/bug/20261120-juggernaut-67-npc-runtime-misses-60-hz-and-240-f-issue-8bfc1ca56222.md`

- Lines/functions/headings: appended coordination issue discussion via `agent-coord issue suggest`; exact new line not captured in command output.
- Old content or behavior: did not contain this activation's 20261205_211256 visibility/gate result.
- New content or behavior: records run/build/DLL identity, 142 visible checks over 65.313 seconds, gate failures, insufficient client frames/raw ticks, and report paths.
- Reason: preserve reproducible measured failure evidence for the next diagnose/change cycle.
- Why unrelated behavior is preserved: no source, config, or spec code was changed.

## File: `docs/changelog/2026-12-05/20261205_2133-horde-gate-rejected-visible-capture.md`

- New file; there was no prior text. This entry records the failed gate evidence and scope.

# Changed files and reverse steps

| File | Before | After | Why | Reverse |
|---|---|---|---|---|
| `docs/issues/bug/20261120-juggernaut-67-npc-runtime-misses-60-hz-and-240-f-issue-8bfc1ca56222.md` | Previous issue discussion | Appended measured run evidence | Durable diagnosis history | Preserve append-only history |
| `docs/changelog/2026-12-05/20261205_2133-horde-gate-rejected-visible-capture.md` | Absent | Session record | Required work history | Remove only if policy permits |

# Diagnostics

- Run: `20261205_211256`; EXE build `2026-12-05T18:06:42.732797Z:c35c94ba93ff3647865232197772c317b858f479a9e48e710c9dce0778dd6fbd`; DLL generation 1048 SHA `92267d470f9cd847a9f8fabc1e622cc38b85cd834ad032631194965c402e3218`.
- Mode/map: Juggernaut Horde / `dust2cyberiav4`; visible rendered client. Display reported 144 Hz; software throughput remains separate from presentation.
- Visibility: 142 checks, 65.313 seconds, maximum sample gap 0.61 seconds; visible and non-minimized throughout.
- Gate: common window 64.631 seconds; client focus false; only 1,025 frame samples and all 1,025 over 4.167 ms; server had 889 ticks over 16.667 ms and 2,720 dropped fixed steps; sampled per-second server rates ranged approximately 4.5–20.33 Hz; raw tick coverage was insufficient.
- Evidence: `logs/2026-12-05/20261205_211256/visible-window-checks.jsonl`; `logs/2026-12-05/20261205_211256/perf-goal-gate-visible-window.json`; client/server journals under `logs/2026-12-05/20261205_211256/`.
- Validation: `python devscripts/perf-goal-gate.py 20261205_211256 --json` returned exit 1 with the failures above.
- Remaining: candidate stopped; performance and collision/network regression gates are not passed. Do not mark release-ready.

