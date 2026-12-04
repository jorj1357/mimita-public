# issue-15e7e3e87186: Per-issue time, wait, age bucket, and estimate-vs-actual ledger

## Human report (verbatim, immutable)

> so we should also get AI to track the time it sepnds on a given task/given issue and then expadn teh issue tracker to be like track how long in hours day weekes month eyars a issue might exist and what we did to track it like getting more generalized issue tracking i think would be nice


## Resolution

### 2026-12-04T01:06:41.871Z — planning-ultra-mode

Per-issue time, wait, age bucket, estimate and actual hours, builds/runs, and begin --issue attribution are implemented; issue report --aged and time report expose them read-only.

Evidence: devscripts/agent_coord.py issue_time/issue_age/issue_report/time_report/_issue_time_summary and begin --issue; unit evidence evidence-e00f5ca37bb4; test test_issue_time_age_timeline_and_report passes (active_ms>0, wait_ms>0, activation_count=1); spec docs/specs/dev-loop/planning-ultra-mode.md. Observed before: issue-397c6c6d0e90 activation_count=0, total_ms=0 with 4 build requests and 1 evidence row. (unit, proven)
