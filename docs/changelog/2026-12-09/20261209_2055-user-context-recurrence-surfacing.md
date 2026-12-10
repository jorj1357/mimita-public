# 2026-12-09 User-context recurrence surfacing

## Task

- Task ID: codex-mention-lookup-impl-20261209
- Session ID: session-d816f85870fe
- Status: implemented in coordinator surfaces; formal tests not run
- Issue: `issue-fdaeea93b8bb`
- Branch: `codex/creative-studio`
- Base commit: `efe18126ccb1e4bc3b987a2cda47040166220a5d`
- Final commit: `efe18126ccb1e4bc3b987a2cda47040166220a5d`

## Requested behavior

For a request mentioned before, agents should inspect recorded history, avoid
asking the user to repeat it, and report how many times that same requirement
was raised plus the latest implementation/proof status. User message
`ctx-ad8f436c072e` is linked to the existing repeated-requirements issue.

## Decision record

- Problem and evidence: stable user contexts and issue links already existed,
  but `sync` and the cold issue prompt did not surface a compact recurrence
  summary or instruct awakened agents to acknowledge previous matching mentions.
- Options considered:
  1. Automatically treat every message on an issue as a mention of one
     requirement — rejected because broad issues can contain distinct requests.
  2. Surface an issue-level count and bounded quotes, then require the agent to
     count only semantically matching quotes and report uncertainty — chosen.
- Why chosen: this preserves exact occurrence identity and avoids false
  precision from lexical or broad-topic grouping.
- Falsifiable check: issue brief, context link/add output, and sync brain_check
  expose distinct linked messages with their IDs and bounded excerpts; the
  agent-wake prompt requires matching-quote review before responding. Replaying
  one stable source reference should not change the count.
- Rollback: revert only the recurrence helper/fields, response instructions,
  spec additions, and this changelog; keep all user context and issue history.

## Implementation

- `devscripts/agent_coord.py` now provides an issue-level
  `issue_user_context_recurrence` summary with the total distinct linked user
  messages, the last ten context IDs/excerpts, and an explicit warning that the
  issue count is not a semantic count for each requirement.
- `issue brief` includes the summary in structured output and in its cold-agent
  prompt. `context link` and `context add --issue` return the updated summary.
- `sync`/`brain_check` includes bounded recurrence summaries for issues linked
  to recent user contexts, with instructions to inspect quotes, count only the
  same requirement, and report current implementation/proof state.
- `devscripts/agent-wake.py` now tells awakened agents to inspect linked context
  history before asking for repetition, state a supported count, cite issue and
  context IDs, and keep uncertainty explicit.
- `docs/specs/dev-loop/agent-context-contract.md` documents these output fields
  and the intended behavior.
- The existing issue `issue-fdaeea93b8bb` received the implementation note and
  acceptance follow-up.

## Evidence and limitations

- Direct intake of this turn returned `issue_context_recurrence` with six
  distinct linked user-context IDs for `issue-fdaeea93b8bb`, including the
  current context `ctx-ad8f436c072e`. This is the issue-wide total, not a claim
  that all six refer to one narrowly defined requirement.
- No formal test suite, build, or gameplay runtime was run. The code paths were
  reviewed, but cold-agent response behavior and stable-source replay remain
  unverified by an automated test.
- `git diff --check` could not complete because Git attempted to enter
  submodule `external/libjuice` and received permission denied. The command
  emitted line-ending warnings for the edited Python and Markdown files.
- The first small spec patch in this activation preceded acquisition of its
  edit lease; the lease was then acquired and released, and no conflicting
  owner was observed. Remaining edits followed their active leases.

## Validation

- Changelog validation: `python devscripts/changelog.py --validate
  docs/changelog/2026-12-09/20261209_2055-user-context-recurrence-surfacing.md`.
- No tests were added or run.
