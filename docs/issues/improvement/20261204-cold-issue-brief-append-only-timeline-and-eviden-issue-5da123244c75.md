# issue-5da123244c75: Cold issue brief: append-only timeline and evidence dump

## Human report (verbatim, immutable)

> i also want to try maybe a new workflow where planning + gathering evidence so that the issue tracker in the repo becomes super ultra clear, has evidence, etc like planning ultra mode so we cn do sas much tests as we want in plan mode adn figrue out what is going on


## Resolution

### 2026-12-04T01:06:48.978Z — planning-ultra-mode

issue timeline and issue brief --cold are implemented: ordered append-only history of quotes, reviews, evidence, build requests, work sessions, and task proofs, plus reviews/evidence in the cold brief.

Evidence: devscripts/agent_coord.py issue_timeline/issue_brief(cold); unit evidence evidence-60fa06496e35; test test_issue_time_age_timeline_and_report asserts issue.created, work.start, work.end; live demo: issue timeline issue-397c6c6d0e90 listed created, 4 build requests, 1 evidence row in UTC order. (unit, proven)
