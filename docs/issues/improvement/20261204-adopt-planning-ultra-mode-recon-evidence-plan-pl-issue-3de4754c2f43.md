# issue-3de4754c2f43: Adopt planning ultra mode: recon, evidence, plan, plan_ready handoff

## Human report (verbatim, immutable)

> i also want to try maybe a new workflow where planning + gathering evidence so that the issue tracker in the repo becomes super ultra clear, has evidence, etc like planning ultra mode so we cn do sas much tests as we want in plan mode adn figrue out what is going on


## Resolution

### 2026-12-04T01:06:41.809Z — planning-ultra-mode

Planning ultra mode is defined, routed, and claimable: recon/evidence/plan activation, allowed isolated tests on published artifacts, forbidden source/build actions, planning packet template, plan_ready gate, cold brief, and time/age reports.

Evidence: docs/specs/dev-loop/planning-ultra-mode.md (agreed 2026-12-04); docs/ROUTER.md planning row; docs/specs/dev-loop/agent-coordination.md time/age/plan_ready sections; docs/workflows/issue-intake-and-triage.md planning + aging sections; unit evidence evidence-59029d4da0db; test test_plan_ready_requires_ready_issue_packet_and_next_check passes. (unit, proven)
