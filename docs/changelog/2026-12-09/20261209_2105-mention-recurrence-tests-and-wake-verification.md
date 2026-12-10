# 2026-12-09 Mention-recurrence tests and wake verification

## Task

- Task ID: rl-physics-evidence (wake-d357eaec6614)
- Status: slice verified with automated tests; broad issue remains open
- Issue: `issue-fdaeea93b8bb` (slice: prior-mention recognition for `ctx-ad8f436c072e`)
- Context: `ctx-ad8f436c072e` ("can u implement that"), linked primary to `issue-fdaeea93b8bb`

## Requested behavior

When the user says "can u implement that" about a previously raised
requirement, the agent must identify the canonical issue from the linked
context, count only distinct user messages about that same requirement
(same stable `source_ref` retries count once), and tell the user the
confirmed mention count with issue/context IDs plus the latest
implementation/proof state — instead of asking the user to repeat it.

## Decision record

- Problem and evidence: the recurrence surfacing (`user_context_recurrence`
  in `issue brief --cold`, `brain_check`, context add/link results; the
  prior-mention section in the agent-wake prompt; the normative rule in
  `docs/specs/dev-loop/agent-context-contract.md`) was implemented in the
  dirty working tree by `codex-mention-lookup-impl-20261209`
  (changelog `20261209_2055-user-context-recurrence-surfacing.md`), which
  states: "No formal test suite, build, or gameplay runtime was run... No
  tests were added or run." Live checks this activation confirmed the
  surfaces work (`issue brief --cold` returned 6 linked messages for
  `issue-fdaeea93b8bb`; `sync.brain_check.user_context_recurrence` was
  present), but the changed dedup semantics (same quote + new source
  reference = new occurrence; same source reference + different quote =
  error) had no automated coverage.
- Options considered:
  1. Rewrite the recurrence implementation — rejected: live surfaces
     already work and match the spec; duplication would add risk in a
     heavily shared dirty tree.
  2. Add focused unit tests for the falsifiable spec checks and verify the
     live surfaces end-to-end — chosen.
  3. Claim and close `issue-fdaeea93b8bb` — rejected: the broad issue also
     owns the RL F-prompt trace and a 10-row pilot audit with pinned
     `rl_arena` runtime proof, neither of which this slice completes.
- Why chosen: smallest change that closes the admitted verification gap
  of the 20:55 implementation without touching shared coordinator code
  owned by other active work.
- Falsifiable check: new tests fail if (a) replaying one stable
  `source_ref` increases the count, (b) the same words under a new
  `source_ref` do not increase it, (c) excerpts exceed 800 chars,
  (d) reusing a `source_ref` for different words does not raise, or
  (e) brief/`brain_check` stop carrying the summary.
- Rollback: revert only the three new tests in
  `devscripts/quality/test_agent_coord.py` and this changelog; keep all
  context records, issue history, and the recurrence implementation.

## Implementation

- `devscripts/quality/test_agent_coord.py`: added
  `test_user_context_recurrence_counts_distinct_messages` (issue_add
  quote = occurrence 1; new message linked = 2; same-`source_ref` replay
  stays 2 and returns the same context ID; same words under a new
  `source_ref` = 3; summary present in `issue_brief` issue dict, cold
  prompt text, and `brain_check`),
  `test_user_context_recurrence_excerpts_are_bounded` (900-char quote →
  800-char excerpt ending `...`), and
  `test_user_context_source_ref_reuse_with_new_quote_fails`.
- No coordinator, wake, plugin, spec, or game code changed in this
  activation. The recurrence implementation from the 20:55 changelog
  remains in the dirty working tree, uncommitted.

## Evidence

- Focused: `python -m unittest` on the 3 new tests plus the 2 existing
  user-context tests — 5 tests OK.
- Full suite `devscripts.quality.test_agent_coord`: 63 tests, 2 failures,
  both pre-existing and unrelated: `test_build_auto_approves_under_idle_host_pressure`
  (`'no_peers' != 'resource_pressure_idle'`, failed before this change at
  60-test baseline) and `test_issue_time_age_timeline_and_report`
  (passes/fails randomly in isolation; 10ms sleeps vs ms truncation).
- Live (this activation repeated the mandatory prior-mention check):
  `ctx-ad8f436c072e` → `issue-fdaeea93b8bb`; issue-wide linked count 6;
  requirement-specific confirmed chain for mention-memory = 4
  (`ctx-70387c4f0a47`, `ctx-e2a98978485b`, `ctx-e6c57e5a9f2a`,
  `ctx-ad8f436c072e`), with `ctx-b00556e4d605` and `ctx-667268510dd9`
  linked for other requirements. `brain_check.user_context_recurrence`
  present in `sync`; context `ctx-ad8f436c072e` acknowledged.
- Build-resource gaps from `brain_check.build_resource_gaps` filed once
  each on `issue-136d4553ff92` (`...8b99d3` gen 1138 and `...7266cd`
  gen 1136, both `rpg-windows-shop-drops`); owner asked by coordination
  message. Missing samples recorded as unknown, not zero.
- No DLL/game build was run: this slice changes only Python tests; no
  whole-game DLL compiler input was touched, so `build-note.py` does not
  apply. Build success would not prove this behavior in any case.

## Limitations / still missing

- `issue-fdaeea93b8bb` stays open: RL F-prompt pilot audit (≥10 rows)
  and pinned visible `rl_arena` runtime proof are not done here.
- Semantic matching (which excerpts refer to the same requirement)
  remains agent judgment; the count shown to the user must label
  uncertain matches uncertain.
- Recurrence implementation is uncommitted in the shared dirty tree;
  committing it is the owning agents'/user's call, not done here.

## Validation

- `python devscripts/changelog.py --validate
  docs/changelog/2026-12-09/20261209_2105-mention-recurrence-tests-and-wake-verification.md`
