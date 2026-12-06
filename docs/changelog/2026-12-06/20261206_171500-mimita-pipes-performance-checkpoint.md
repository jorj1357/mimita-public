# MiMITA Pipes anti-hitching checkpoint reference

- Task ID: gold-pipes-perf-checkpoint
- Session ID: work-19e17241d852
- Owner: gold-pipes-perf-checkpoint
- Focus: `docs/gold/2026-12-06-mimita-pipes-anti-hitching-checkpoint.md`
- Summary: Preserve the user's report of a much smoother, nearly hitch-free
  MiMITA Pipes session as a human-approved checkpoint; reconstruct observable
  performance work and link pinned evidence without assigning an unproven cause.
- Status: Documentation complete; user's specific smooth session remains
  unpinned, and available runtime samples are mixed.
- Date, time, timezone: 2026-12-06T17:15:00Z, ISO 8601
- Branch: `codex/creative-studio`
- Base commit: `3f73dd6f2cd66568c8627c0e46a86a2fe88794b1`
- Final commit: working tree (not committed)

## Pre-existing changes

- Exact status output at final review: existing shared modifications in
  `docs/issues/README.md`, four issue pages under `docs/issues/bug/` and
  `docs/issues/improvement/`, and the untracked
  `docs/changelog/2026-12-06/20261206_170933-runtime-verification-contract.md`,
  alongside this session's two new documentation files. Earlier in the task,
  unrelated config edits were also visible; they were not changed by this work.
- Files not created or modified by this session: all shared issue pages, the
  runtime-verification changelog, any config files, and all gameplay/source
  files.

## Requested behavior

Document a strong MiMITA Pipes anti-hitching checkpoint, explain the observable
agent work and recent changelogs, and preserve runtime/build proof. The gold
reference records the human report separately from measured evidence and does
not expose private chain-of-thought.

## Decision record

- Problem and observed evidence: user reports that hitching “seems much better
  and not present” on MiMITA Pipes. Run `20261206_141602` has a client p50 of
  4.613 ms but 145/201 frames over 4.167 ms; run `20261206_170635` has 79/79
  over budget and 76 hitch events. No live process was discoverable, and the
  user's exact session is unpinned.
- Options considered:
  1. Claim GPU/CPU threading caused the improvement — rejected because the
     work-distribution changelog marks later phases as planned, and no matched
     A/B ties a threading change to the user's experience.
  2. Discard the user's experience because available runs do not match it —
     rejected because human feel is valuable checkpoint evidence even while
     quantitative proof is incomplete.
  3. Preserve the human-observed checkpoint and reconstruct auditable actions,
     commits, and run evidence while labeling cause and gaps — chosen.
- Why this option: it honors the user-visible improvement and makes future
  comparisons reproducible without overstating what the repository proves.
- Falsifiable check: a future pinned run under the same Pipes map, mode,
  camera, actor workload, and hardware conditions must reproduce the smooth
  checkpoint and publish frame/tick distributions; later candidates can then be
  compared against it. The 240 FPS gate remains every frame <= 4.167 ms.
- Rollback: remove the new gold reference and this documentation-only
  changelog.

## Specification alignment

- Current specification paths: `docs/specs/performance/performance.md`,
  `docs/specs/performance/server-tick-budget.md`,
  `docs/specs/performance/magic-wand-computational-architecture.md`.
- Exact requirements: distinguish client frame and server tick evidence;
  report every-frame tails and spikes rather than average FPS alone; don't claim
  multi-core benefit without profiling; preserve deterministic state ownership.
- Why the change follows the specification: the reference separates felt
  smoothness, frame budget, server cadence, and causal attribution.
- Conflicts or decisions: none. This task changes documentation only.

## Exact implementation changes

### `docs/gold/2026-12-06-mimita-pipes-anti-hitching-checkpoint.md`

- Added the human-reported checkpoint, an observable work timeline, pinned run
  table, known facts versus hypotheses, and a preservation/reproduction plan.
- Cross-links the performance specs, work distribution handoff, relevant
  changelogs, audit, and issue.

### `docs/changelog/2026-12-06/20261206_171500-mimita-pipes-performance-checkpoint.md`

- Records the documentation task and its decision/evidence trail.

## Validation

- Focused review: `docs/skills/documentation-checker-v1.md`,
  `docs/architecture/time-and-formatting/time-and-formatting.md`,
  `docs/specs/performance/performance.md`.
- Tests and exact commands: no tests or build run; documentation-only task.
  Required changelog validation: `python devscripts/changelog.py --validate
  docs/changelog/2026-12-06/20261206_171500-mimita-pipes-performance-checkpoint.md`.
- Build status: not applicable; no source or config files changed.
- Runtime evidence: read-only inspection of `logs/2026-12-06/20261206_141602`
  and `logs/2026-12-06/20261206_170635`; `python
  devscripts/evidence-watch.py list --json` returned no discoverable processes.
- Output files: gold reference above; this changelog.

## Measured evidence

- Run `20261206_141602`, map `mimita-pipes`, client PID 16300, build ID
  `2026-12-06T01:10:15.187977Z:b012973942226ceace217dba012d3ad80ac476411ff4eefcdeeb282e68af08a6`:
  201 frames; 145 over 4.167 ms; p50 4.613 ms; p95 6.974 ms; max 10.243 ms;
  hitch_count 2. Client journal:
  `logs/2026-12-06/20261206_141602/client-01/events.jsonl`.
- Run `20261206_170635`, map `mimita-pipes`, client PID 29064, 24-actor server
  profile, build ID
  `2026-12-06T14:16:35.666221Z:904e74fb391e11b342242e6b6c1e4ab201a005945b599ca9eb2e2359b31ce6b4`:
  latest inspected gate 79/79 over 4.167 ms; p50 12.332 ms; p95 17.377 ms;
  max 21.074 ms; hitch_count 76. Adjacent FPS event reported `npcs_active=0`.
  Client journal: `logs/2026-12-06/20261206_170635/client-01/events.jsonl`.
- No matched comparison or causally isolated GPU/CPU/threading change was
  established. The user's unpinned session remains human-reported acceptance.

## Regression review and human acceptance

- Regression entry appended: no; this records a positive human report and mixed
  evidence, not a confirmed regression.
- Human visual/gameplay acceptance: user's report preserved as the positive
  felt-performance checkpoint; the exact run and identity were not available.
- Still unverified: exact cause; stable no-hitch reproduction; matched before/
  after comparison; client 240 FPS; server 60 Hz.

## Related feature record

- `docs/gold/2026-12-06-mimita-pipes-anti-hitching-checkpoint.md`
- `docs/handoffs/2026-12-06-performance-program-master.md`
