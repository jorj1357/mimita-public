# issue-4023ec6d0092: Make MiMITA AI work observable, increasingly autonomous, and preserve user intent

## Human report (verbatim, immutable)

> the intent is that nothing i sa is lost or forgotten, its analyzed over time and understood and sorted into appropriate spots and stuff


## Agent suggestion

### 2026-12-05T17:50:38.362Z — firefox-volume-diagnostic

Routing verified by firefox-volume-diagnostic (wake-1fe9d755dc10): ctx-fe82ea5498cc is durably linked (link id 618) to this umbrella issue, the issue is readiness=ready (10/10, no missing fields), and every referenced path exists (agent-coordination.md, dashboard.md, agent-proof-and-verification.md, agent-self-improvement.md, build-performance-budget.md, process-lifecycle-and-release-events.md). No ownership repair needed; issue remains unowned so a fresh agent can claim it via 
ext --claim. Recommended first concrete claim: verify (not just assert) the two declared unknowns - whether the OpenCode prompt plugin actually persists every user message as user_context, and whether build.failed wakes listeners without polling - then file measured follow-up issues for any gap. This entry records routing only; no runtime or capability claim is made.

## Agent suggestion

### 2026-12-05T17:52:37.843Z — observe-next-natural-build

Independent routing check by observe-next-natural-build (wake-bd4db7667345): ctx-fe82ea5498cc is durably linked (link id 618) to this umbrella issue and readiness is ready=true (10/10, no missing fields), so no ownership repair is needed and the issue should stay unowned for a fresh claimant. Correction to the earlier routing note: it is NOT true that every referenced path exists. Of the 8 entries in paths, 7 resolve (agent-coordination.md, dashboard.md, build-performance-budget.md, agent-proof-and-verification.md, agent-self-improvement.md, networking.md, gamemodes/) but docs/specs/physics does NOT exist (Test-Path False; recursive check finds only moving-physical-objects/moving-physical-objects.md and vehicles/rocket-league-physics-and-glb.md). Recommend the owner replace docs/specs/physics with the real physics-object owner, most likely docs/specs/moving-physical-objects/moving-physical-objects.md, and confirm that is the intended 'physics construction toys' home. Evidence: changelog 2026-12-05T17:35 already lists 'physics toy breadth' as unverified. No runtime/capability claim is made here.

## Agent suggestion

### 2026-12-05T17:53:18.524Z — build-observability

build-observability slice for this intent (nothing lost/forgotten, analyzed over time, sorted). Scope: build/test event retention, failure wake, and over-time analysis only. I verified the repo facts below (read-only) and am not claiming runtime behavior.

AVAILABLE (verified today, 2026-12-05):
- Durable intent capture works: user ctx-fe82ea5498cc is stored verbatim with quote_hash 919b5b13... and linked primary to this issue (link id 618, by human-intent-capture-20261205). `agent-coord context list --high` returns it as status=linked.
- Whole-game build attempts are retained append-only, including failures: `.dev/build-timings/*.json` currently holds 1217 attempt summaries spanning 2026-11-24..2026-12-05, with 164 success=false. prune-builds.py only prunes `build/game/generation-*` and dated `logs/` dirs; it does NOT delete `.dev/build-timings`, so failure history is not silently lost.
- A failure stays attributable after progress.json is replaced: `build/game/last-attempt.json` (currently game-dll-20261205T172742023693Z-e5457c, status ok, generation 1047) carries attempt id, revision, phase, and bounded error per build-time-observability.md:327-351.
- Over-time analysis exists on demand: `devscripts/build-report.py` aggregates failure class, time-to-fail p50/p95/max, slow phase dominance, and expected_seconds overruns. `devscripts/build_trace.py` attributes per-header compile cost.
- Build terminal events are emitted: `devscripts/dev-loop.py:3301` emits `dev-loop.game-generation.ready` / `dev-loop.game-build.failed`; `devscripts/dev_loop/game_build.py:2164` writes `build.completed` / `build.failed`. Postmortem is required per attempt (build-why-and-postmortem.md).

PARTIAL / NOT AUTOMATIC (proposal, not a defect claim):
- 'Analyzed over time and sorted' currently depends on a human/agent remembering to run build-report.py and append the result to an issue; there is no automatic per-attempt digest routed into the brain/issue. The gate (AGENTS.md gate 6) requires the agent to read postmortem and append, but that is behavioral, not enforced by an event.
- Failure wake is near-real-time but poll-based: `agent-wake.py` daemon evaluates `build-failed` from attempt.json/progress.json on a default 2.0s interval (agent-wake.py condition_met + daemon --interval default 2.0), not a push subscription. Adapters are opencode/codex/generic; there is no email adapter.
- The only explicit unknown in this issue's evidence ('whether build.failed currently wakes the dashboard/email without polling') resolves to: dashboard/status read the journal/progress tail on refresh (build-time-observability.md:244); wake is 2s polling; no email path exists.

Proposed smallest measurable follow-up (leave unowned unless claimed): after each terminal build, have the dev-loop emit one bounded 'build health' record that build-report.py already knows how to summarize (or auto-append a one-line digest to the failing/associated issue when a failure has an attached change note). Acceptance: for a forced failing attempt, the attempt id, failed phase, first error, and cause appear in the target issue/brain without any agent manually running build-report.py; and no digest is produced for a successful no-op build.

Paths: devscripts/build-report.py, devscripts/build_trace.py, devscripts/agent-wake.py:235, devscripts/dev-loop.py:3301, devscripts/dev_loop/game_build.py:2164, docs/specs/dev-loop/build-time-observability.md, docs/specs/dev-loop/build-why-and-postmortem.md, build/game/last-attempt.json, .dev/build-timings/.

## Agent suggestion

### 2026-12-05T22:24:15.650Z — knowledge-wiki-review

2026-12-05 knowledge map and proposal (source review): Verified storage today: .dev/agent-coord/brain.db is the local SQLite coordination store (agent_coord.py); it owns live issue state, context, attempts, messages and proof coordination, but .dev/ is gitignored. docs/issues/README.md is generated from that DB; issue detail Markdown is append-only human-readable history and normally versioned in Git. The authoritative project knowledge is split by type: docs/specs (desired behavior), docs/regressions/<domain> (confirmed failure lessons), docs/issues (reports/tasks/attempts), docs/features (stable feature landing/link pages), docs/changelog (session chronology), plus code and quality tests (implemented behavior/evidence). docs/ROUTER.md routes agents; issue brief --prompt creates the cold do issue ID packet; issue-attempt rows preserve hypothesis/result/first error/lesson. docs/specs/dev-loop/event-driven-runtime.md already proposes a graph view and edges among issues/specs/builds/runs/proofs, but that graph/wiki projection is not yet an implemented universal search.

Observed knowledge gap from the dashboard case: the cause/fix existed in code, a test, the dashboard spec and issue/changelog, but no regression index entry yet, so a cold agent could miss the lesson. I added docs/regressions/dev-loop/dashboard-stale-progress-REG-2026-12-05.md and linked it from the domain index and dashboard spec. Recommendation: make a repo-native, generated linked wiki/index a read-only projection over canonical Markdown and code/tests, not a parallel manually-maintained fact store. Each issue should link to owner symbols, relevant spec, past regression, test path/command, attempts/lessons, feature page, and changelog/proof. do issue ID should automatically collect candidates by issue terms, file/function owners, names/IDs, and tests across docs/issues, docs/specs, docs/regressions, docs/features, docs/changelog, and devscripts/quality; show linked exact matches and label weaker text matches. Keep SQLite for live coordination, and commit durable lesson/spec/test/issue Markdown in the repo. Suggested acceptance: a cold issue prompt returns the known dashboard regression plus its test before edit; a modified/failing test and a past regression are surfaced by query; generated links validate and no source fact is duplicated; index generation is repeatable and does not mutate source records. This is a proposal for issue review, not a claim that the wiki/search feature exists.

## Agent suggestion

### 2026-12-05T23:15:12.323Z — knowledge-wiki-followup

2026-12-05 follow-up: Value test and rollout for the linked knowledge index. Recommendation: yes, likely beneficial only if it reduces rediscovery and stays generated from canonical sources. Do not start by building a large custom wiki database or importing every old chat. Phase 1: improve issue brief --prompt with a bounded related-knowledge section: exact issue ID links first, then matching regression/spec/test/code-owner paths from the router and g, with match reasons and explicit no-match. Measure search time, time-to-first-correct-change, first-attempt success, and duplicate issue/regression rate on a small sample of issues; compare before/after. Phase 2, only if Phase 1 helps: generate a static Markdown/JSON index from issue/spec/regression/feature/changelog metadata and validate its links in CI/quality checks. Website/dashboard may consume that generated index. Phase 3, only if grep/ranking still misses useful links: use a local searchable index (keyword/BM25 first) with source path, heading, issue ID, last-updated time, and freshness; always show source links and never treat ranking as authority. Keep canonical facts in versioned Markdown, code, and tests; .dev/agent-coord/brain.db remains the live coordination ledger, not the wiki. Success requires lower rediscovery effort without more stale or duplicate facts. This is a proposal; no broad wiki implementation is authorized by this message.
