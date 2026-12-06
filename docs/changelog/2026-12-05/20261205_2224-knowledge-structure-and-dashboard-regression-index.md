# MiMITA knowledge map and regression indexing

## Findings

- `.dev/agent-coord/brain.db` is the local SQLite store for current coordination
  state, user context, issue discussions, attempts, messages, and proof state.
  `.dev/` is gitignored, so the database is operational state, not the durable
  project wiki by itself.
- `docs/issues/README.md` is generated from that database. Issue detail files
  retain the discussion and original report in readable Markdown.
- Durable project knowledge is already split by responsibility: `docs/specs/`
  records desired behavior; `docs/regressions/` records confirmed failure
  lessons; `docs/issues/` tracks reports, work, attempts, and evidence;
  `docs/features/` provides stable feature landing pages; `docs/changelog/`
  records sessions; source and quality tests show implemented behavior.
- `docs/ROUTER.md` directs agents to relevant records. `issue brief --prompt`
  supplies a cold-start implementation brief, and the attempt ledger records
  hypotheses, results, first errors, evidence, and lessons.
- `docs/specs/dev-loop/event-driven-runtime.md` proposes a knowledge graph view
  over issues, specs, builds, runs, and proofs. A universal linked search/index
  projection is not yet implemented.

## Changes

- Added the stale dashboard progress incident to the dev-loop regression index
  and linked it from the dashboard spec. It records the observed mismatch,
  exact attempt, cause, correction, regression tests, and remaining unknown
  about the daemon/build interruption.
- Appended a proposal to `issue-4023ec6d0092`: build a generated, read-only wiki
  and search index over the canonical Markdown, code, and tests. A cold issue
  prompt should surface related issues, regressions, specs, owner functions,
  test commands, attempts, and proof links before an agent edits.
- The proposal explicitly keeps the SQLite brain for live coordination and
  avoids creating a second manually maintained copy of project facts. A future
  website JSON index should be generated from canonical source records.

## Validation

- Checked local Markdown links in the changed regression, index, and dashboard
  spec; no broken links found.
- `git diff --check` passed for the changed tracked paths.
- The five dashboard status regression tests had already passed in the prior
  session; this session made documentation and knowledge-index changes only.

## Persistence note

The coordination database is ignored by Git. Durable lessons should be written
to the versioned Markdown issue/spec/regression/changelog records and committed
with the code/tests they describe. The current working-tree additions remain
uncommitted.
