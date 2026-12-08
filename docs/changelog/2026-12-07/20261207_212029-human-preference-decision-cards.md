# Human preference cards and direct file opening

# Task

- Task ID: session-c539dae69eb5
- Session ID: session-c539dae69eb5
- Owner: codex-rpg-explain
- Focus: explain RPG issue state and document human non-goal navigation
- Summary: Checked RPG issue readiness, Luau/editor implementation, and
  Chainsaw Boss assets. Extended the existing self-improvement spec with
  scoped preference cards, principle evidence, lifecycle, and one-action file
  navigation. Appended the proposal to the existing agent-awareness issue.
  No code, config, build, or gameplay behavior changed.
- Status: current repo evidence explained; preference-card behavior specified;
  UI implementation and RPG runtime behavior not claimed
- Date, time, timezone: 2026-12-07T21:20:29Z
- Related issues: `issue-f671d8d149fd`, `issue-91e3384b219b`
- Context: `ctx-555147e6b69e`

## Decision record

**Problem and evidence.** The user asked for a plain-language explanation of
the RPG work, a one-action way to open the exact file, and a durable way to
record rejected/deferred work with reasons, measurable behavior, and reusable
principles. The existing self-improvement spec already requires exact messages
and human accept/reject/defer/modify decisions with outcomes, but lacks an
explanation card and direct open-file behavior. Source contains a Luau
compiler/runtime harness, partial animation editor UI/commands, and no
standalone monster-editor source module. Chainsaw Boss GLBs and four imported
animation clip JSON files are present; a Blender `.blend` source was not found
by the repository path scan. Explicit runtime assignment of these clips to the
Chainsaw Boss actor was not established.

**Options considered.** Tell the user to search the tree (rejected because it
adds the exact friction described); create a separate preference tracker
(rejected because it duplicates the existing decision ledger); extend the
existing ledger with explanation, direct navigation, evidence, scoped
principles, and superseding (chosen).

**Chosen behavior.** Human decisions retain exact context, scope, rationale,
affected issue/behavior links, evidence, and review conditions. A card explains
the decision and provides one direct open action for the selected issue/spec/
source target. Candidate principles cite at least two independent records and
remain labeled as inferences until review. Stale recommendations leave the
active queue by superseding them; append-only history remains intact.

**Falsifiable check.** A future card must open the exact selected file in one
action; missing targets remain visible with a path-specific failure. Every
record links to its source and scope. No inferred principle silently blocks an
issue. This document-only change does not claim those UI/runtime checks passed.

## Files changed

- `docs/specs/dev-loop/agent-self-improvement.md` — decision card, direct-open,
  principle evidence, retirement, events, metrics, and acceptance requirements.
- `docs/architecture/naming/canonical-names.md` — preference event names.
- `docs/issues/improvement/20261120-agent-awareness-gaps-and-continuous-issue-progre-issue-91e3384b219b.md` — appended the workflow gap proposal and a correction linking the actual context ID.

## Validation

- Repository source search found the current Luau harness, partial animation
  editor implementation, Chainsaw Boss models and imported clip data.
- The source/asset search is not a gameplay/runtime acceptance test; no game
  build or run was requested or performed.
- `python devscripts/spec-lint.py --changed --json`: the edited specs add no
  lint errors; the command reports one unrelated error in
  `docs/specs/dev-loop/agent-coordination.md` (`active rule has no Falsifier
  field`) and 17 warnings.
- `python devscripts/changelog.py --validate` and `--check --session-id
  session-c539dae69eb5`: passed.
- `git diff --check` for the edited specification/changelog paths: passed.
