# Independent bounded review of issue-5d82fc58a875 (late join to a live team match)

- Task ID: wake-da81203e8ba8
- Agent: issue-review-sweeper
- Focus: one read-only review of "Late join to a live team match has no team, no hostile NPCs, and no team outlines" — readiness, proof status, linked tasks, current target-path source hashes, and the latest late-join journals
- Summary: Appended one independent review (review id 680, verdict `needs-evidence`) to `issue-5d82fc58a875`, one process proposal to `issue-91e3384b219b`, and one issue-linked question (msg-6b7e21c9dd00) to owner `latejoin-team-identity`. No source edit, build request, test run, close, proof exemption, owner change, or fix claim.
- Status: complete (review only)
- Date, time, timezone: 2026-11-30T05:36Z, ISO 8601

# Pre-existing changes

- The shared checkout contains extensive pre-existing modifications from other agents (including uncommitted edits to `src/network/server-gamemode.cpp`). This session edited no source, reverted nothing, and touched only coordination records and this changelog. No compiler, `build.py`, module worker, second dev-loop, or game runtime was invoked.

# Requested behavior

Run one bounded independent review of `issue-5d82fc58a875`: inspect the issue brief/readiness, proof status, linked artifacts, and latest relevant journals; append one evidence-grounded review with observed facts, inference/uncertainty, contrary evidence, and a next discriminating check; then a short development-process review with one specific proposal to the best existing improvement issue (or none if unsupported). Do not edit source, build, close, or claim a fix.

# Specification alignment

- AGENTS.md gates 0b/0c, 2, 3, 4: coordination begin/sync/observe; observed facts separated from inference; no compiler/build/second dev-loop in a review wake; build and runtime proof separated from review evidence.
- `docs/specs/dev-loop/agent-proof-and-verification.md`: no behavior completion claim without a pinned proof; this review cites retained journals but claims no proof and does not close.

# Exact implementation changes

None. No source, specification, or configuration change.

# Changed files and reverse steps

| File | Before | After | Why | Reverse |
|---|---|---|---|---|
| `docs/issues/bug/20261123-late-join-to-a-live-team-match-has-no-team-no-ho-issue-5d82fc58a875.md` | prior reviews | + review id 680 | required independent review record | remove only the appended review text |
| `docs/issues/improvement/20261120-agent-awareness-gaps-and-continuous-issue-progre-issue-91e3384b219b.md` | prior proposals | + one process proposal (named acceptance-scenario harness) | process review for a repeated unexecuted check and a required-event drift | remove only the appended suggestion |
| `.dev/agent-coord/brain.db` | no review id 680 | review id 680 + one suggestion + one question | coordination record | restore from backup if withdrawn |
| `docs/changelog/2026-11-30/20261130_0536-issue-5d82fc58a875-independent-review.md` | absent | new changelog | one changelog per repository-touching session | delete file |

# Contract / ABI changes

None.

# State / schema changes

- `issue review` added review id 680 (verdict `needs-evidence`; state stays `in_review`, owner unchanged, readiness stays ready=true score 8/8).
- `issue suggest` and `ask --issue` added advisory discussion entries; no mechanism, task state, or authority change.

# Diagnostics

- Readiness: `issue readiness issue-5d82fc58a875` -> ready=true, score 8/8, state=in_review, owner `latejoin-team-identity`; the 3 tasks (`latejoin-team-capacity-spawn`, `latejoin-team-identity-server`, `latejoin-team-outlines`) remain state=open with empty evidence/method.
- Proof: task rows id74 (unproven), id75 (unproven), id76/id77/id78 (stale) unchanged since 2026-11-23; `proof list --issue` returns []. Global `proof status` proven=10, stale=58.
- NEW retained evidence: six late-join runs (20261129_233759, 20261129_234512, 20261130_000419, 20261130_001110, 20261130_025418, 20261130_030053) on artifact build 2026-11-29T23:30:59.272025Z (EXE sha256 3bda0f53...), map atdm, mode goblin_test. Server `match.actor.late-join-assigned` actor 2 team=0 role=elite_fighter; `match.actor.late-join-spawn`; `gamemode.team-roster-npc.replaced`; roster [5,5].
- Joining-client half now demonstrated: client-02 `client.gamemode.local-actor-identity` found=true local_player_id=2 team=0 role=elite_fighter; `player_visuals.outline` team_identity_known=true teammate+enemy. First client client-01 sees actor 2 teammate=true. Hostile NPC: 000419 has 60 target-changed->2 and 5 damage->2; 030053 has 27 target-changed->2 and 1 damage->2.
- Currency: build snapshots gen ~911..925 contain server-gamemode.cpp `c3f19970...`, render-player.cpp `23941197...`, community-match-client.cpp `87998479...`, server-npcs.cpp `a73291512...`, server-gamemode.h `20dcc176...`, byte-identical to the current working tree.
- Remaining gap: `gamemode.spawn-new-actor` is 0 occurrences in all six runs although the acceptance/proof_expectation requires it; source emits it at `src/network/server-gamemode.cpp:2973` on new-player connect, but the joiner took the generic `spawn.server-selected` first spawn then the team spawn ~3 s later. FFA/teamless late join is still not demonstrated. No owner reply on record to the 2026-11-29 event question.

# Validation

- `agent-coord.py begin/sync/observe`, `issue readiness`, `issue show`, `proof status`; `git status --porcelain` and `git log`; SHA-256 of target sources and of the build-snapshot copies; direct JSONL parse of server/client/dev-loop events.
- No compiler, build request, module worker, second dev-loop, or game runtime was invoked.

# Findings

1. The joining-client identity/outline gap and the first-client-sees-joiner gap that blocked five prior sweeps are now demonstrated with retained journals at bytes identical to the current tree.
2. The required `gamemode.spawn-new-actor` event does not appear on the live-join path; this needs an owner reconciliation (intentional event substitution vs. connect-path defect) and an acceptance update if intentional.
3. The tested profile is `goblin_test` managed team mode, not the literal `tdm-validation` profile named in acceptance; same generic live-team-join branch, so strong but not literal-profile evidence.
4. No proof rows have been recorded for the three tasks against current hashes; FFA/teamless "no assignment" is still unverified.

# Confidence

High on the journal event values (multiple independent runs agree) and on target-path hash identity to the current tree. Moderate that these runs fully represent the literal TDM acceptance profile. No proof claim.

# Proof

No proof claim. Read-only review; evidence is source/journal-tier. No behavior change introduced.

# Regression review

- Regression entry appended: no
- Why: no code change or fix; observations recorded on the issue.

# Human acceptance

- Visual, gameplay, multiplayer review: none performed by this session
- Still unverified: literal `tdm-validation` two-client run, FFA/teamless no-assignment, human outline/visual confirmation, and recorded task proof rows.

# Agent handoff context

- Owner: `latejoin-team-identity`.
- Next exact step: run one `tdm-validation` two-client late join on current generation 925 (client B after ACTIVE), retain and SHA-256 server-01 plus both client journals, reconcile `gamemode.spawn-new-actor`, run one FFA/teamless late join, then record proof rows for the three tasks against `c3f19970`/`23941197`/`87998479`/`a73291512`.
- What another agent should not redo: do not re-review without executing the literal-profile run; do not treat the purged gen565/gen569 journals or the stale task proof rows as current proof.

# Automatic evidence

- Git status: shared dirty tree preserved; this session added one issue review, one process suggestion, one issue-linked question, coordination DB changes, and this changelog.
- Build identity: game generation 925, status ok (from `build/game/current.json`); unrelated to this review; no build requested.
- Journal paths checked: `logs/2026-11-29/20261129_{233759,234512}/*`, `logs/2026-11-30/20261130_{000419,001110,025418,030053}/*`, `.dev/build-snapshots/game-dll-2026112*/source/src/...`.

# How to reverse

- Remove only the appended review (id 680) from the `issue-5d82fc58a875` doc; do not rewrite prior text.
- Remove only the appended process suggestion from the `issue-91e3384b219b` doc and the issue-linked question from `issue-5d82fc58a875`.
- Restore `.dev/agent-coord/brain.db` from backup if the review is withdrawn.
- Delete this changelog. No commit to revert.
