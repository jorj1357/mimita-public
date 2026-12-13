# Changelog: hitfx field coverage and impact tick intake

- Task ID: issue-73e423aeeda7
- Owner: hitfx-json-audit
- Summary: Captured the user's request to explain all hitfx fields, prevent inert/fake fields through a Python checker, and identify the weapon-hit sphere that is difficult to disable. Added source-level observations and a proof-oriented acceptance plan to the issue.
- Status: Issue created. No source/config behavior was changed. Runtime effect behavior remains unverified.
- Date, time, timezone: 2026-12-13T01:25:00Z

## Pre-existing changes

- `config/hitfx.json` and many unrelated files were already modified in the worktree. They were not changed by this intake.

## Decision record

- Problem and evidence: the loader reads `impactTick.color`, `radius`, and `lifetime`; no `impactTick.enabled` exists. `spawnImpactSphereTick` always constructs the effect, and weapon-hit source paths call its config-based helper. Replay also reconstructs `impact_tick`. This is source inspection only, not runtime proof.
- Options considered: silently reinterpret zero radius as disabled (rejected because it hides enable semantics and may be clamped/overridden); patch the sphere without verifying all spawning routes (rejected because other local, network, and replay paths may remain); create one complete issue requiring field inventory, a checker, explicit disable behavior, and positive/negative runtime proof (chosen).
- Why chosen: it gives the next implementation pass a bounded, falsifiable contract while retaining the user's larger requirement that JSON fields correspond to working behavior.
- Falsifiable check: an enabled pinned run shows the impact tick on hit; a matched disabled run shows no impact-tick spawn/render while unrelated hit visuals still work; checker rejects an inert or unknown field.

## Exact changes

- Added issue `issue-73e423aeeda7` at `docs/issues/bug/20261213-make-hitfx-json-fields-documented-and-verifiably-issue-73e423aeeda7.md`.
- Issue tooling regenerated `docs/issues/README.md`.
- No source or configuration changes.

## Validation

- Inspected `src/effects/hit-effects-config.cpp`, `src/effects/effect-part.cpp`, weapon-hit call sites, and replay reconstruction path.
- Confirmed Python's standard `json.loads()` rejects the comments present in the current `hitfx.json` format; checker must preserve string contents and match the game's parser.
- No build or runtime validation was run. The feature issue remains open pending implementation and live proof.
