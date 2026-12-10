# 2026-12-09 User mention recurrence acknowledgment

## Task

- Task ID: codex-mention-memory-flow-20261209
- Session ID: session-7954649b1383
- Status: completed
- Scope: define how agents use existing immutable user context to remember prior
  mentions and tell the user a supported recurrence count.
- Branch: `codex/creative-studio`
- Base commit: `efe18126ccb1e4bc3b987a2cda47040166220a5d`
- Final commit: `efe18126ccb1e4bc3b987a2cda47040166220a5d`

## Requested behavior

The user wants to mention a requirement once and have agents retain it, avoid
asking them to repeat it, and say how many times it was previously mentioned.
The exact user report is stored as context `ctx-e6c57e5a9f2a` and linked to
`issue-fdaeea93b8bb`.

## Decision record

- Problem and evidence: the context bus records exact quotes, stable source
  references, and issue links; `issue brief` includes linked user contexts.
  The user-context contract already makes same-source retries idempotent and
  distinct messages separate occurrences. At this audit, the existing
  repeated-requirements issue had five linked user-context records. No required
  response behavior guaranteed that agents inspect this history and acknowledge
  the count/status to the user.
- Options considered:
  1. Keep context capture as a passive archive — rejected because it does not
     prevent repeated asks or show the user that earlier requests were retained.
  2. Require a linked-context check before acting/replying on possibly repeated
     requirements, with evidence-backed counts and uncertainty labels — chosen.
- Why chosen: it builds on the existing canonical context/issue store rather
  than creating a second memory database or counting approximate text matches.
- Falsifiable check: a cold agent given an issue with N linked matching context
  IDs reports N and the latest implementation/proof state; replaying an
  identical stable source reference does not increase N; separate linked
  messages remain separate occurrences.
- Rollback: revert the added normative paragraph and decision log entry in the
  spec; no context records or issue history need removal.

## Specification alignment

- Updated `docs/specs/dev-loop/agent-context-contract.md` under User-context bus
  and Decision log.
- Normative requirement: check matching linked context IDs, report confirmed
  mention count and latest evidence state, avoid claiming uncertain semantic
  matches, and do not ask the user to repeat a requirement already available.
- Workflow issue `issue-fdaeea93b8bb` has the new context and an appended
  acceptance proposal for cold-agent mention-count and acknowledgment behavior.

## Changed files

| File | Change | Reverse |
|---|---|---|
| `docs/specs/dev-loop/agent-context-contract.md` | Added recurrence-check and user-facing count/status contract and decision entry. | Revert only the new paragraph and decision entry. |
| `docs/changelog/2026-12-09/20261209_2045-user-mention-recurrence-acknowledgment.md` | Recorded this session. | Delete the changelog only if reverting the full session record is permitted. |

## Validation

- Read the issue-intake workflow and the context contract before editing.
- Checked `issue brief issue-fdaeea93b8bb`; it returned five distinct linked
  context IDs, including `ctx-e6c57e5a9f2a`.
- No gameplay, build, or runtime validation applies to this documentation/spec
  behavior; no tests were added or run.
- Changelog validation: `python devscripts/changelog.py --validate
  docs/changelog/2026-12-09/20261209_2045-user-mention-recurrence-acknowledgment.md`.
