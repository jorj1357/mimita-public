# Record intermittent rocket launcher input report

- Task ID: rocket-report-intake
- Session ID: codex-rocket-report-20261222
- Owner: rocket-report-intake
- Issue: issue-2a3d87a70aa6
- Status: recorded, awaiting reproduction

## Summary

Created the issue through `devscripts/agent-issue.py` with the user's
verbatim report, expected behavior, acceptance, risk and proof expectation.
Linked user context `ctx-d6a9327ce622`. Existing issue
`issue-8e48cd0bc786` concerns explosion marks and is a different symptom.

## Validation

`agent-coord.py issue readiness issue-2a3d87a70aa6` returned
`ready: true` and an empty missing-field list. This establishes field
completeness, with reproduction and cause still unverified. Live run
`20261222_160357` was discovered during intake and has not been tied to
the user report. No game code or runtime was changed.
