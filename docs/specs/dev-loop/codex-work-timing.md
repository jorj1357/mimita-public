# Codex work timing report

## Intent and owner

The workflow audit should show where observable time went during a Codex turn.
The local report reader in `devscripts/codex-work-timing.py` complements
`devscripts/workflow-audit.py` and the coordination work clocks described in
[Change-to-evidence latency](change-to-evidence-latency.md). It reads explicitly
selected Codex JSONL sessions without modifying them or the coordination database.

## Contract

For completed turns, report the recorded turn duration and paired tool-call
intervals, grouped by tool name. Match calls and outputs by call ID.
For Codex's orchestration tool, include recognized nested tool names when
they can be identified in its input. Treat these as labels from the recorded
call, without retaining the input. Compute
the union of tool intervals within each turn so overlapping calls count once
when reporting elapsed time with tools. Report the remaining elapsed time as
unattributed. It can include model work, scheduling and other overhead.
Unpaired calls and incomplete turns are reported as gaps. Do not infer hidden
reasoning or claim the tool interval is CPU time. Do not print prompts, tool
arguments or tool results.

## Acceptance

R-CODEX-TIMING-01 — Observable elapsed time

For a turn lasting 10 seconds with overlapping tool intervals [1, 5] and [3, 7],
report 6 seconds with tools and 4 seconds unattributed. Preserve individual
tool durations separately. Missing endpoints must remain unknown. A completed
report and its interval values are the good evidence. Double-counted overlap
or missing endpoints presented as zero are bad evidence.

## Decision log

2026-12-22, `ctx-38e3278c6aad`, `issue-41a02f3bbd51`. Use recorded Codex
events for a local report. Manual phase markers alone cannot recover missing
historical intervals. A dashboard integration can follow once the event
coverage is measured. Check the interval-union example and a real session.
