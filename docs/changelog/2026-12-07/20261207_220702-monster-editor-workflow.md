# Integrated monster creator workflow

# Task

- Task ID: session-0bcf99057399
- Session ID: session-0bcf99057399
- Owner: codex-monster-toolchain
- Focus: connect Map Editor, Monster/Avatar Editor, Animation Editor, weapon/attack editing, and Luau
- Summary: Specified one versioned project dependency graph and an end-to-end
  edit/validate/play-test loop; appended the integration proposal and current
  source evidence to the RPG tracker. No source or config changed.
- Status: target behavior recorded; full editor implementation/runtime proof pending
- Date, time, timezone: 2026-12-07T22:07:02Z
- Issue/context: `issue-f671d8d149fd`, `ctx-4e793ac1e736`

## Decision record

**Problem and evidence.** The monster-authoring spec already described the
individual editors, attacks, weapons, spawn previews, and project ownership,
but did not give one explicit handoff connecting Map Editor, animation/weapon
pose, attack definitions, Luau behavior, and Play Test around the same project
revision. Source inspection found an in-game animation preview tab and editor
commands, a Luau compiler/runtime harness without gameplay bindings, and no
complete monster-editor or cross-tool runtime acceptance proof.

**Options considered.** Build a separate monster editor/runtime (rejected
because it duplicates the existing Avatar, Map, Animation, weapon, and project
owners); keep each editor's contract separate and rely on manual coordination
(rejected because component revisions can drift); define a single dependency
graph with owner-specific editor views and whole-project validation (chosen).

**Chosen behavior.** Map Editor owns placement and spawn references; Avatar and
Monster views own rig/assets; Animation Editor owns clips and poses; attack
authoring binds those stable IDs to per-tick hit shapes and shared damage/effect
owners; Luau references IDs and calls registered capabilities. A save validates
and applies one whole project revision, and local Play Test loads that exact
revision through the authoritative server. Invalid dependencies preserve the
last valid revision.

**Falsifiable check.** A future live run must show one project/revision across
the editors, matching preview and runtime pose at the same tick, exact attack
active-window/hit-shape agreement, an accepted server-side attack/reward, and
save/reopen hash equality. A broken asset or script must reject the candidate
without partial apply. This spec-only work does not claim these checks passed.

## Files changed

- `docs/specs/creators/monster-authoring.md` — added the cross-editor workflow,
  integration rule, proof indicators, and decision record.
- `docs/issues/capability/20261129-rpg-vertical-authored-monsters-worlds-economy-ch-issue-f671d8d149fd.md` — appended the integration proposal and current source gaps.

## Validation

- `python devscripts/spec-lint.py --changed --json`: the new draft rule parses;
  the command reports one unrelated error in `docs/specs/dev-loop/agent-
  coordination.md` (`active rule has no Falsifier field`), 17 warnings, and one
  unrelated pending input rule.
- `git diff --check` on changed paths: passed.
- `python devscripts/changelog.py --validate` and `--check --session-id
  session-0bcf99057399`: passed.
- No source/config edit, build, or live gameplay test was performed.
