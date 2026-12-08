# RPG ideal target and resumable agent work

# Task

- Task ID: session-defae628d4ef
- Session ID: session-defae628d4ef
- Owner: codex-rpg-ideal
- Focus: finish the ideal RPG target and make its work claimable without a permanent assignee
- Status: specifications and issue structure updated; all RPG implementation tasks remain open and unproven
- Date: 2026-12-08

## Decision record

**Problem.** The user described the complete RPG outcome across the in-game
server browser/dev loop, persistent profile, grasslands, healing pool, weapons,
shop, monsters, in-game authoring, and live Luau iteration. The RPG tracker had
no executable task graph. The user also called out that work should not stop
because an assigned agent is no longer active.

**Options considered.** Keep implementation slices as normative spec behavior
(rejected because this makes parts of the ideal appear optional); write only a
feature overview without per-owner contracts (rejected because cold agents
would have no clear routes or acceptance); make the issue itself permanently
owned by one agent (rejected because the user wants interchangeable sessions).
Chosen: write the ideal behavior into the RPG and owner specs, put sequence and
dependencies into 12 unowned/open issue tasks, and record a temporary-session
ownership proposal in the existing agent-awareness issue.

**Chosen action.** Expanded the RPG target and the related Luau, monster,
weapon, animation, profile, shop, and model-editor contracts.
The RPG issue `issue-f671d8d149fd` is triaged and structurally ready (10/10),
with a blank parent owner and 12 open, unowned tasks. It remains incomplete
until task evidence and end-to-end runtime proof exist. Added the user's agent
handoff proposal to `issue-91e3384b219b`: preserve work/task identity and
history, record each active model/session/timestamp separately, and allow
another agent to resume an open task after safe release/reclaim. This remains
a proposal; automatic stale-owner expiry is not implemented by this change.

**Falsifiable check.** `issue readiness issue-f671d8d149fd` reports ready=true,
12 tasks, state=triaged; the task list shows every task open and unowned. The
spec lint has zero errors and reports expected unimplemented Luau event
warnings. A future runtime implementation must prove each acceptance item
using pinned dev-loop journals and separate human gameplay/editor review.

## Files and records changed

- `docs/specs/gamemodes/rpg.md` — recorded the full RPG target and user decision.
- `docs/specs/gamemodes/rpg-vertical-plan.md` — points implementation order to
  the 12-task issue graph.
- `docs/specs/creators/model-and-texture-editor.md` — records the complete
  in-game authoring outcome.
- `docs/specs/creators/monster-authoring.md` — replaced phased delivery language
  with the complete editable monster flow and RPG roster.
- `docs/specs/creator-tools/weapon-authoring.md` — connects the authoring surface
  to the RPG roster and per-tick action cadence.
- `docs/specs/animations/animation-editor.md` — specifies the complete animation
  and attached-weapon authoring outcome.
- `docs/specs/mods/luau-scripting.md` — records full RPG capability composition,
  live edit behavior, and world clock/weather reads.
- `docs/specs/data-saving/rpg-world-profile-sync.md` — records starter data,
  autosave/rejoin, retained default death progress, and optional hardcore loss.
- `docs/specs/creators/npc-dialogue-and-shop.md` — records authored prices,
  contribution-based rewards, editable shop UI, and input recovery.
- `docs/issues/capability/20261129-rpg-vertical-authored-monsters-worlds-economy-ch-issue-f671d8d149fd.md`
  — full acceptance, paths, proof, and 12 claimable dependency-linked tasks.
- `docs/issues/improvement/20261120-agent-awareness-gaps-and-continuous-issue-progre-issue-91e3384b219b.md`
  — proposal for temporary session-based ownership and safe handoff.

## Validation

- `python devscripts/agent-coord.py --agent codex-rpg-ideal issue readiness issue-f671d8d149fd` — ready=true, 10/10, 12 tasks; all 12 are open and unowned.
- `python devscripts/spec-lint.py --changed --json` — 0 errors; Luau missing-event warnings are expected implementation gaps. One stale-review warning belongs to unrelated Rocket League work.
- `git diff --check` on the touched RPG/spec/issue paths — passed.
- No source or config behavior changed. No compiler, game build, or runtime test was run; no implementation or gameplay proof is claimed.
