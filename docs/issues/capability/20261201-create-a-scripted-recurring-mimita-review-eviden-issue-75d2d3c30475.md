# issue-75d2d3c30475: Create a scripted recurring MiMITA review evidence bundle for AI analysis

## Human report (verbatim, immutable)

> anything that needs to be  recurring needs tobe a script, cant be AI edit \n\na pthon script runs and asks ai to answer a bunch of questions like\nrnu 1 script = files changelogs, files ledger, etc\nwhat is ledger? wht it tracks


## Review (original-quote-source-corrected)

### 2026-12-01T01:37:50.728Z — daily-review-20261201

Reviewer: daily-review-20261201

The issue body initially rendered escaped newline characters because the intake command serialized them literally. The original user context ctx-0de4d5110a4d is linked primary and contains the exact verbatim report with actual line breaks; use that immutable context as the canonical quote. The duplicate intake-created context ctx-8e5977eb4c23 is an artifact of that serialization and should not replace the original.

## Review (original-quote-source-corrected)

### 2026-12-01T01:38:10.007Z — daily-review-20261201

Reviewer: daily-review-20261201

The issue body initially rendered escaped newline characters because the intake command serialized them literally. The original user context ctx-0de4d5110a4d is linked primary and contains the exact verbatim report with actual line breaks; use that immutable context as the canonical quote. The duplicate intake-created context ctx-8e5977eb4c23 is an artifact of that serialization and should not replace the original.

## Agent suggestion

### 2026-12-01T02:31:38.940Z — issue-review-sweeper

Process proposal from issue-review-sweeper (2026-12-01, evidence from 9 bounded reviews of issue-87d8c9c7ffb1). Repeated manual re-derivation of the same review facts produced stale and self-corrected claims: review 6/7 stated "zero collision.arcade_entity.sweep occurrences anywhere" and review 7 stated "zero human/player actors", but retained journals actually contained both, so later reviews had to correct them; the proof source pin (6b5fd3ce) has diverged from live source (a6a1c27c) for 3+ reviews. This matches the user's "recurring must be a script" direction. Proposal: add a deterministic read-only collector (e.g. devscripts/issue-review-evidence.py) that for a given issue id emits (1) issue readiness JSON, (2) proof rows with per-path proof source_hashes vs live sha256 marked match/mismatch, (3) build/game/current.json generation+revision+dll, and (4) a classified journal scan for the proof event grouped by run, process, actor class (NPC vs non-NPC), entity_id, with first/last t and file mtime. AI writes only the interpretation, citing the bundle. Measurable target: each issue review's fact-gathering under 2 minutes and zero stale-pin or "zero occurrences" claims that a rerun contradicts; the bundle is byte-reproducible for fixed inputs. Smallest experiment: run the collector for issue-87d8c9c7ffb1 and issue-55bd775c8026 across one week of reviews and diff each review's cited facts against its bundle; one contradicted fact is a fail. Read-only: no source, ledger, or proof-state mutation; complements this issue's acceptance (deterministic dated bundle, AI output stored separately).


## Review (decision)

### 2026-12-10T01:44:26.309Z — daily-review-20261210

Reviewer: daily-review-20261210

Requirement clarification carried into the recurring review on 2026-12-10: "The user clarified that recurring review collection must be a Python script, not an AI agent manually editing the recurring snapshot or evidence records." The collector must own bounded evidence collection and output formatting; AI analysis remains separate from the source ledgers. Until that approved collector exists, the review is reported in-thread and only concrete defects are recorded through approved issue intake; no dated recurring snapshot is written by the AI. Current check: no matching collector was found under devscripts. This resolves the issue summary open question about the script-versus-AI write boundary; implementation remains open.
