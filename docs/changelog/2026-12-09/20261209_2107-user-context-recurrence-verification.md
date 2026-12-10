# 2026-12-09 User-context recurrence verification and completion

## Task

- Task ID: client-ai-plan wake wake-4784185c7f2e (context `ctx-ad8f436c072e`, "can u implement that")
- Agent: client-ai-plan
- Issue: `issue-fdaeea93b8bb` (Investigate repeated spoken requirements missing acceptance or implementation)
- Branch: `codex/creative-studio`
- Base commit: `efe18126ccb1e4bc3b987a2cda47040166220a5d`

## Requested behavior

The user asked (ctx-e6c57e5a9f2a) that saying something once is enough: a later
agent should know it was already mentioned, say how many times (N), and not ask
for a repeat. `ctx-ad8f436c072e` ("can u implement that") asked for that
behavior to be implemented. Contract:
`docs/specs/dev-loop/agent-context-contract.md` (User-context bus, 2026-12-09
decision entries).

## Prior state found on arrival (not this session's edits)

Earlier same-day agents had already implemented most of the mechanism in the
shared uncommitted tree (changelogs `20261209_2045` and `20261209_2055`):
`issue_user_context_recurrence` in `devscripts/agent_coord.py`, recurrence in
`issue brief` (structured + cold prompt), `context add --issue`/`context link`
returns, `sync` brain_check summaries, source_ref occurrence identity (same ref
replay = once, distinct ref = new occurrence, ref reuse with different text
fails), durable one-time `User context` issue-thread append on primary link,
OpenCode plugin forwarding a literal issue ID, wake-prompt prior-mention
section, and the spec contract. Their recorded limitation: "No formal tests
were added or run."

## Decision record

- Problem and evidence: the mechanism existed but was unverified, and two
  surfaces were inconsistent with the spec text present in the tree:
  `context move` did not return `issue_context_recurrence` (link/add did), and
  `brain_check` recurrence covered only the latest 5 contexts, so an agent's
  current issue could disappear from recurrence surfacing after 5+ newer
  unrelated contexts. Also, the prior-mention MUST existed only in the spec,
  wake prompts, and brain_check instructions — a normal (non-wake) agent
  reading `AGENTS.md` gate 0b was not told to check before asking for a repeat.
- Options considered:
  1. Leave the earlier implementation as-is and just report it — rejected:
     the falsifiable checks in the spec decision log (replay counts once,
     distinct refs count separately, cold agent reports N) had no automated
     test, and the move/brain_check inconsistencies were directly observed.
  2. Build a second semantic-matching/recurrence database — rejected: the
     existing context store is the canonical owner; spec decision already
     chose issue-level count + agent-inspected excerpts over guessed semantic
     grouping.
  3. Verify with focused tests, fix the two inconsistent surfaces, and add the
     rule to `AGENTS.md` gate 0b — chosen.
- Why chosen: smallest change that makes every spec falsifiable check
  executable and makes the rule visible at the intake boundary every agent
  reads.
- Falsifiable check: `python -m unittest
  devscripts.quality.test_user_context_recurrence
  devscripts.quality.test_agent_wake` passes; a cold `issue brief --cold` on
  `issue-fdaeea93b8bb` shows `USER CONTEXT RECURRENCE` with 6 distinct linked
  context IDs including `ctx-ad8f436c072e`; replaying one source_ref does not
  change the count while a distinct ref with identical text increments it.
- Rollback: revert this session's `brain_check` source expansion and
  `context move` return field, the `AGENTS.md` gate 0b sentences, and the two
  test files; keep all prior agents' recurrence implementation and every
  user-context/issue record.

## Implementation (this session)

- `devscripts/agent_coord.py`: `user_context_move` now returns
  `issue_context_recurrence` for the destination issue, matching
  `context add --issue` and `context link`. `brain_check` recurrence sources
  now include latest contexts, the agent's unread contexts, and the agent's
  current activity issue, per the spec text in the tree.
- `AGENTS.md` gate 0b (USER CONTEXT IS SHARED): added the prior-mention check
  (count only same-requirement excerpts, same source_ref retries count once,
  label uncertain matches, cite issue/context IDs and proof state) so
  non-wake agents see it without relying on a wake prompt.
- `devscripts/quality/test_user_context_recurrence.py` (new): 5 tests —
  same-ref replay counts once / distinct ref same text counts again;
  source_ref reuse with different text and wrong-issue retry fail loudly;
  recurrence surfaces in brief (structured + prompt), add/link/move returns,
  and sync brain_check; current-activity issue stays in brain_check after 6+
  newer unrelated contexts and all acks; primary link appends the durable
  `User context` entry exactly once and issue creation does not duplicate its
  immutable human-report quote.
- `devscripts/quality/test_agent_wake.py`: added
  `test_full_prompt_requires_prior_mention_recognition`.
- Spec: no edit by this session. The one-line alignment ("context link,
  context add --issue, and context move return...") and the brain_check
  current-issue wording were already present in the working tree when this
  session checked (spec file was under another agent's lease; a disjoint
  patch was prepared and `git apply --check`-validated, then found already
  applied).

## Evidence and limitations

- New tests: `python -m unittest devscripts.quality.test_user_context_recurrence
  devscripts.quality.test_agent_wake` — first run against an isolated
  temporary CoordStore via a probe script, then as committed tests: PASS
  (5 recurrence + wake suite tests; combined focused run of the three
  agent-coord/wake/recurrence modules: 86 tests, 1 failure).
- The single failure, `test_build_auto_approves_under_idle_host_pressure`
  (expects reason `resource_pressure_idle`, code returns `no_peers`), is
  pre-existing: it failed identically in the baseline run before this
  session's edits (76-test run) and concerns build-approval policy in the
  shared dirty tree, not user-context code. Not fixed here (other owner's
  in-flight build policy change); recorded here so it is not mistaken for a
  recurrence regression.
- Live read-only verification (no live DB mutation by this session):
  `issue brief issue-fdaeea93b8bb --cold` returns
  `user_context_recurrence.linked_user_message_count = 6` with recent IDs
  including `ctx-ad8f436c072e`, and its prompt contains the
  `USER CONTEXT RECURRENCE` block. Issue-wide count is 6; the
  same-requirement count for "implement prior-mention recurrence" is the
  matching subset (ctx-e6c57e5a9f2a + ctx-ad8f436c072e, with ctx-70387c4f0a47
  and ctx-e2a98978485b as the broader repeated-requirement reports) — agents
  must count excerpts, not quote 6 as one requirement's count.
- `node --check .opencode/plugins/mimita-user-context.ts` passes (plugin
  unchanged by this session).
- Known limitation left open (recorded on the issue): replaying an
  issue-creation quote through `context add --issue` with that context's
  generated source_ref appends a `User context` entry in addition to the
  immutable human report (quote appears twice in the doc, traceable by
  context_id). Issue creation itself does not duplicate. Fixing this needs a
  creation-context marker that distinguishes it from legitimate legacy
  backfill appends; not attempted to avoid breaking the backfill path.
- No C++ build or gameplay runtime is applicable: this is Python coordination
  tooling plus instructions, proven by unit tests against an isolated store.
  A build is not claimed as behavior proof.

## Validation

- `python -m unittest devscripts.quality.test_user_context_recurrence devscripts.quality.test_agent_wake` — PASS.
- `python -m unittest devscripts.quality.test_user_context_recurrence devscripts.quality.test_agent_wake devscripts.quality.test_agent_coord` — 86 tests, 1 pre-existing unrelated failure (above).
- `python devscripts/changelog.py --validate docs/changelog/2026-12-09/20261209_2107-user-context-recurrence-verification.md`
- Issue `issue-fdaeea93b8bb` remains open: this slice completes/verifies the
  recurrence mechanism; the issue's wider acceptance (pilot audit of RL
  acceptance rows, first-failed-handoff trace, pinned rl_arena proof) is
  separate work not claimed here.
