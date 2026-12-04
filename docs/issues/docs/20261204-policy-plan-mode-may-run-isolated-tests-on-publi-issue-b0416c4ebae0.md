# issue-b0416c4ebae0: Policy: plan mode may run isolated tests on published artifacts, never builds

## Human report (verbatim, immutable)

> i also want to try maybe a new workflow where planning + gathering evidence so that the issue tracker in the repo becomes super ultra clear, has evidence, etc like planning ultra mode so we cn do sas much tests as we want in plan mode adn figrue out what is going on


## Proof exemption

### 2026-12-04T01:06:49.045Z — planning-ultra-mode

Reason: Documentation-only policy: plan mode may start isolated test runs on already published artifacts and may not edit source, start builds, approve builds, or start a second dev-loop. There is no game runtime event for a documentation rule; acceptance is review of the spec and routed workflow.

Paths: docs/specs/dev-loop/planning-ultra-mode.md, docs/specs/dev-loop/agent-coordination.md, docs/workflows/issue-intake-and-triage.md

## Resolution

### 2026-12-04T01:06:53.489Z — planning-ultra-mode

Plan-mode evidence policy is agreed and routed: read and isolated published-artifact test runs allowed; source/config edits, builds, build approval, and a second dev-loop forbidden.

Proof exemption: Documentation-only policy: plan mode may start isolated test runs on already published artifacts and may not edit source, start builds, approve builds, or start a second dev-loop. There is no game runtime event for a documentation rule; acceptance is review of the spec and routed workflow.
