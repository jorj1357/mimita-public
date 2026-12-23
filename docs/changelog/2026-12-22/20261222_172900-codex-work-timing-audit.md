# Audit workflow time and add Codex timing report

- Task ID: work-4a20835dd7fd
- Session ID: codex-workflow-audit-20261222
- Owner: workflow-audit
- Issue: issue-41a02f3bbd51
- Status: local reporting validated, dashboard and build improvements remain open

## Decision record

- Problem and evidence. The December 21 UTC audit found 28 retained DLL
  attempts, median 42.387 s and maximum 1,562.65 s. Only the received phase
  had completed boundaries in the recorded work phases. A warm coordination
  sync returned 1,244,493 bytes in 1.73 s.
- Options. Immediate header refactoring could miss the identity invalidation
  cost in the longest attempt. Manual phase markers alone cannot reconstruct
  old tool intervals. A dashboard change would require shared UI integration.
- Chosen option. Read selected Codex logs locally and report measured turn
  and tool intervals, leaving the remaining time unattributed.
- Why. This provides an immediate view of observable elapsed time while
  preserving the existing coordination and build owners.
- Falsifiable check. Overlapping intervals of 1–5 s and 3–7 s in a 10 s
  turn must report 6 s with tools and 4 s unattributed.
- Decision log. [Codex work timing](../../specs/dev-loop/codex-work-timing.md).

## Changes and validation

- Added `devscripts/codex-work-timing.py` with rule `R-CODEX-TIMING-01`.
  Pass explicit session JSONL files and use `--timeline` or `--json` for detail.
- Added the report contract in `docs/specs/dev-loop/codex-work-timing.md`.
- The overlap and date checks passed. Three local December 21 session files
  were read successfully. One contained 1,912.46 s of completed turns,
  550.33 s with tools and 1,362.13 s unattributed. File dates are local
  whereas the workflow audit uses UTC days.
- The existing workflow audit found 32 build requests, 95 issue attempts and
  one Level 1 milestone in the UTC day. These counts do not establish coding
  time. The 3,563.1 s sum of retained build durations may overlap.

## Findings and follow-up

- Generation 1448 spent 1,519.8 s compiling 74 units. Its records show 31
  header identity misses and no changed-header attribution. Inspect identity
  and scheduling evidence before assigning the whole delay to one header.
- Generation 1455 compiled 66 units and recorded 57 dependents for
  `src/gamemode/gamemode.h`. The current dependency graph reports 63 for that
  header and 694 for `src/pch.h`, with 25 stale source records. Measure a
  narrow boundary before proposing a wider split.
- Twenty December 22 issues share the game-DLL wait title. Their generations
  vary. Review grouping by cause and attempt while preserving individual
  evidence. See also the oversized sync report in issue-6699a15a865b.
- Markdown file count alone does not establish confusion. The router and
  selective reads matter. The docs tree currently has 5,069 Markdown files.
- The build worker already requests GCC timing reports for changed C++ files.
  Per-function attribution needs further profiling. Existing reports group
  compiler phases and do not prove a specific function caused a delay.
- No game compiler inputs changed. No game build or dashboard change was made.
