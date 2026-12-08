// 2026-09-06 12:00 EST
/* purpose
* provide one consistent raw-evidence template for AI session changelogs
* preserve branch, commit, timestamp, path, line, and validation facts
* connect work to specifications, skills, tests, logs, features, and regressions
* this file DOES NOT replace the feature record
* this file DOES NOT rewrite historical changelogs
* this file DOES NOT claim human acceptance that did not happen
*/

# Near-2GB active journal evidence update

# Task

- Task ID: work-f295ee4dabf4
- Session ID: work-f295ee4dabf4
- Owner: agent-mimita-overseer
- Focus: Oversight runtime evidence
- Summary: Appended a fresh evidence-watch measurement to the existing NPC journal-size issue; no source, config, build, or runtime process was changed.
- Status: recorded
- Date, time, timezone: 2026-12-08T09:23:41+00:00
- Branch: codex/creative-studio
- Base commit: b10ab757e193525c8c6cd9db005939e8d58847dc
- Final commit: b10ab757e193525c8c6cd9db005939e8d58847dc

# Pre-existing changes

- Exact status output:
- Files not created or modified by this session:

# Requested behavior

# Decision record

## Change: Append a fresh live-journal measurement to issue-879697346dab
- Problem and observed evidence: the active run 20261208_075749 crossed 2.0 GB combined journal bytes. Evidence-watch recorded client 811,279,847 bytes and server 1,204,526,901 bytes at 2026-12-08T09:21:13Z; the issue needs the measured sample and clear proof limits.
- Options considered:
  1. Create a new issue for this sample - rejected because the existing NPC journal-size issue owns the recurring size-budget problem.
  2. Append only the total - rejected because per-process sizes, run identity, workload, and unknowns are needed to make the sample reproducible and avoid implying NPC acceptance.
  3. Append a dated evidence update to issue-879697346dab - chosen because it preserves the same issue history and the exact live-run identity.
- Why this option: it adds evidence without claiming a cause, changing telemetry, or controlling the live process.
- Falsifiable check: the appended entry contains the two byte counts, their combined total, run/build/generation/map/mode, timestamp, and explicit unknowns; no source/config/build/runtime process was changed.
- Rollback: keep the append-only evidence; correct a factual error with a dated correction entry rather than deleting the measurement.

# Specification alignment

- Current specification paths:
- Exact requirements:
- Why the change follows the specification:
- Conflicts or decisions:

# Exact implementation changes

## File: `path/to/file`

- Lines/functions/headings:
- Old content or behavior:
- New content or behavior:
- Reason:
- Why unrelated behavior is preserved:

# Changed files and reverse steps

| File | Before | After | Why | Reverse |
|---|---|---|---|---|
| `docs/issues/improvement/20261206-compact-npc-observation-telemetry-event-size-bud-issue-879697346dab.md` | No 09:21 UTC sample | Appended `LIVE JOURNAL THRESHOLD UPDATE` with the observed counts and limitations | Keep recurring size evidence in its existing issue | Append a dated correction if any detail is wrong; preserve the original sample |
| `docs/changelog/2026-12-08/20261208_092341-near-2gb-active-journal-evidence-update.md` | File absent | Added this session record | Required durable session record | Append a correction if needed; preserve the original record |
