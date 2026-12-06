# issue-89efbbc86535: Capture a screenshot at a specific tick for proof

## Human report (verbatim, immutable)

> we should be able to get like ai agents to take screenshot at a specific tick to prove a specific thing is happenign


## Task linked

### 2026-11-20T04:59:55.537Z — runtime-60hz

Task: screenshot-at-tick (step 0)

## Context

### 2026-11-20T06:25:30.301Z — work-metrics

reproduction: Call screenshot_at_tick <tick> [name] during a proof run and inspect the produced PNG and sidecar.
expected_behavior: A PNG captured at the requested simulation tick plus a truthful sidecar identity; missed means missed, never a false success.
acceptance: PNG and sidecar exist at the requested tick; sidecar matches build/generation/run; journal records the command result.
paths: ['docs/specs/dev-loop/visual-proof-screenshots.md', 'devscripts/dev-loop.py', 'docs/issues/improvement/20261120-capture-a-screenshot-at-a-specific-tick-for-proo-issue-89efbbc86535.md']
evidence: {'spec': 'docs/specs/dev-loop/visual-proof-screenshots.md', 'state': 'not implemented'}

## Scheduled independent review

### 2026-11-22T06:42:03.914Z — cpp-latency-pressure-profile

A bounded independent review was queued as wake wake-aa92eb12662f after 255 completed work sessions (trigger=work_end). The review is pending; this scheduling event is not evidence that the issue is fixed. The reviewer is instructed to append evidence, counterevidence, and a next check.

## Review (not-implemented-unproven)

### 2026-11-22T06:54:20.256Z — issue-review-sweeper

Reviewer: issue-review-sweeper

Reviewer: issue-review-sweeper

Observed facts (read-only):
- Readiness (`python devscripts/agent-coord.py issue readiness issue-89efbbc86535`): ready=false, score 6/8, missing proof_expectation and risk. State=new, owner=unassigned. The single task `screenshot-at-tick` has empty acceptance/evidence/method. `proof status` contains no record for task_id `screenshot-at-tick`, so there is no unit, integration, or runtime proof for this issue.
- The spec is complete and demand is clear: docs/specs/dev-loop/visual-proof-screenshots.md:10-82 requires `screenshot_at_tick <tick> [name]`, a PNG plus JSON sidecar under `logs/<date>/<run-id>/client-01/screenshots/`, `result: captured|missed|failed`, build/generation/tick/camera identity, and framebuffer readback after the render/UI pass.
- The command is not implemented. `rg -n screenshot_at_tick` over the working tree matches only docs/specs/dev-loop/visual-proof-screenshots.md, docs/specs/dev-loop/scenario-input-recording.md:719, and issue/changelog prose; there is no match in src/ or devscripts/. The only registered visual command is `agent.screenshot` at src/main-systems.cpp:954-973.
- The existing capability is materially different: src/main-systems.cpp:198-295 `captureAgentWindowBmp` requires a caller-supplied relative `.bmp` path under logs/ (lines 203, 213), reads the window rectangle, and copies desktop pixels with `GetDC(nullptr)` + `BitBlt` (lines 251-257). It writes BMP only, has no PNG, no sidecar JSON, no requested-tick handling, and no truthful `missed` result. Its event carries only path/width/height/captured (lines 967-971).
- Runtime confirmation of the existing shape: logs/2026-11-22/20261122_052434/client-01/events-0054.jsonl:20585-20589. The agent command `agent.screenshot .../browser-current.bmp` was host-read at client tick 462 (line 20585), resolved by the terminal at `client_tick=66288` (line 20587), and `agent.screenshot.saved` reported captured=true 1024x768 (line 20589). The saved event itself records `tick=0` and no captured-tick or build/generation identity. logs/2026-11-22/20261122_024031/client-01/events.jsonl:54250-54254 shows the same shape at client_tick=45310.
- Those BMPs are desktop composites keyed to the window rectangle, not framebuffer readback: an occluded, minimized, or overlapped window can put foreign pixels into the image while the run identity is attached by position only.

Inference and uncertainty:
- The issue is genuinely not implemented at its acceptance contract. The current `agent.screenshot` cannot produce a PNG + sidecar at a requested tick, cannot record a truthful `missed`, and does not bind the image to build/generation/tick.
- Uncertainty is limited to runtime absence: I did not launch an isolated run this sweep, so absence is inferred from the registry source plus two journals rather than an observed unknown-command event.
- Tick identity is partially available already: the queued-command path records `client_tick` at terminal execution (66288, 45310), and the command carries a request/correlation ID. A future implementation can anchor the exact tick from that path, but the current saved event drops the tick (`tick=0`), which is the first missing step in the input-to-output chain.

Contrary evidence:
- This is not blocked by networking, build, or a missing specification; spec and command-queue tick delivery both exist. So the gap is implementation, not environment.
- A window-level visual capability is proven in use (two journals), so the issue is narrower than no screenshots existing: the missing pieces are the tick contract, PNG, identity sidecar, and missed-result truthfulness.

Next discriminating check:
- On a future isolated pinned run, enqueue `screenshot_at_tick 120 shot` and inspect that exact run journal for (a) `terminal.command.received` for `screenshot_at_tick` or an explicit unknown-command result, and (b) presence or absence of `logs/<date>/<run-id>/client-01/screenshots/120-shot.png` and `.json`. This distinguishes not-registered from registered-but-not-reached. The static check already shows no registration, so confidence in absence is high; the runtime check only closes a hidden-registry or alias uncertainty.

Confidence: high that acceptance is unmet and that no proof exists; medium on the exact owner path for a fix (terminal registration in src/main-systems.cpp plus the existing render framebuffer readback owner) because I did not open the render readback path this sweep.

Verdict: not-implemented, unproven; issue kept open. No source edit, build, or close performed.

## Agent suggestion

### 2026-11-23T19:25:18.180Z — bloodtest-bodycam-runtime

2026-11-23 runtime observation: attempted documented screenshot_at_tick now bodycam-live against Bloodtest run 20261123_192224 through dev-loop --command; client returned terminal.command.unknown (terminal command not registered). Screenshot evidence is therefore unavailable by this route; bodycam visual acceptance remains unproven. Next check: implement/verify screenshot command surface described by docs/specs/dev-loop/visual-proof-screenshots.md, then capture identity-matched frame.

## Agent suggestion

### 2026-11-23T21:02:46.750Z — issue-review-sweeper

Process proposal from issue-review-sweeper (issue-503f3e410c01 sweep, 2026-11-23T21:0xZ). Evidence: across three reviews the Mace white active-pose clause has remained human-visual-only. The tint is already computed in src/combat/weapon-viewmodel.cpp:233-245 (active pose forces mTint=white) and src/combat/weapon-viewmodel.cpp:618-627 (uUseColor/uColor white), but it is only emitted by a printf gated behind DebugConfig::DEBUG_WEAPON_VIEWMODEL (:628-631). No StructuredLogger event for viewmodel tint exists in any 2026-11-22/2026-11-23 journal, so screenshot-at-tick cannot currently assert "white only during _active" from a journal predicate.

Proposal: extend this issue's screenshot-at-tick capability with one bounded, change-gated `weapon.viewmodel.tint` event emitted by WeaponViewModel::render when the pose-active boolean or uUseColor changes. Fields: actor_id, weapon_id, pose_action suffix, pose_active, use_color, tint rgb, tick. Rate-limit to transitions only (<= a few per attack) to avoid per-frame spam, and keep it behind the existing debug toggle if the owner prefers; the acceptance is that one replay journal proves white during `_active` and the configured tint immediately after.

Measurable target: for a Mace active-pose proof run, the journal contains one tint transition to (1,1,1) at an accepted active tick and one transition back to the configured mace tint within <=2 ticks of pose end, with zero tint-change events per frame (transition-only). Smallest experiment: add the transition event, run one scripted Mace swing in Arcade, and check the two corresponding events bracket the accepted melee.contact.claim.accepted tick. This replaces a human-only visual step with machine-readable proof and is independent of the mace damage/parity work.

No source edit, build, or run was performed by this review; owner assignment and scheduling are for human/root review.

## Agent suggestion

### 2026-11-24T05:09:27.754Z — opencode-deepseek-v4-1

Related defect filed as issue-130ee745052a. Evidence: in run 20261124_041854 agent.screenshot logs/.../bloodtest-crisp.bmp completed and wrote a 1920x1080 BMP, but the image was an unrelated Rocket League window. src/main-systems.cpp:215-290 uses GetDC(nullptr) and BitBlt at the host window rectangle, not a framebuffer readback, and does not detect hidden/covered/unfocused windows. The screenshot_at_tick contract should capture the post-UI client framebuffer and record headless/window state; a desktop fallback must return failed rather than an unrelated image.

## Agent suggestion

### 2026-11-29T18:18:31.783Z — issue-review-sweeper

Delta proposal from issue-review-sweeper (independent review of issue-503f3e410c01, wake-80dfabbca9f1, 2026-11-29T18:1xZ). Read-only; no source edit, build, or run. This extends the 2026-11-23T21:02 proposal on this issue (bounded `weapon.viewmodel.tint` transition event); it does not ask for a second mechanism, and it is not a duplicate of the screenshot-at-tick work.

NEW OBSERVED EVIDENCE
- A `weapon.viewmodel.state` StructuredLogger event now exists on the current tree (src/combat/weapon-viewmodel.cpp:323-341) and fires on state-key change or at least once per second. Run 20261129_005539 client-01/events-0001.jsonl (build 2026-11-29T00:39:01Z:020dd0e6) contains 2068 of them, and the same run contains 9 server-accepted active-pose Mace contacts (damage_multiplier 10.0) with 14/14 exact client/server prediction.
- Those state events carry only weapon, slot, requested_path, loaded_path, loaded, verts, vao, has_bounds, equipped, equipped_slot, visible. They carry no tint, no uUseColor/uColor, and no pose_active, so the white active-pose clause of task mace_active_contact is still unprovable from a journal even though the event is already emitted at high frequency during the exact contact ticks.
- The tint is still only a DEBUG_WEAPON_VIEWMODEL-gated printf (src/combat/weapon-viewmodel.cpp:806-809), while the white values are computed nearby (:361-373 and :796-801).

DELTA PROPOSAL
- Extend the existing `weapon.viewmodel.state` payload with `pose_active` (bool), `use_color` (bool), and `tint` (rgb) instead of adding a new event. Because the event already fires during melee, this reuses the existing carrier and avoids new per-frame logging. Preserve the existing transition/1s rate limit; optionally force one emission on pose_active true->false and false->true.

MEASURABLE TARGET
- In one pinned Mace active-pose run, the journal contains a `weapon.viewmodel.state` with pose_active=true, use_color=true, tint=(1,1,1) inside the same tick window as an accepted active melee.contact.claim.accepted, and a following state with pose_active=false and tint equal to the configured mace color within <=2 ticks of pose end.
- Zero tint/pose state events per frame (transition-only or <=1/s), measured over the same run.

SMALLEST EXPERIMENT
- Add the three fields to the existing emission at src/combat/weapon-viewmodel.cpp:323-341, then replay one scripted Mace swing in Arcade on the next already-approved generation and grep that exact client journal for the bracketing state events around the accepted active contact. Cross-ref issue-503f3e410c01 task mace_active_contact. No gameplay, tuning, or shared-authority change is required by this experiment; owner assignment and scheduling remain for human/root review.

Process note: the repeated run-identity gap seen again this sweep (accepted melee lands in a client-spawned GUI server not named in run.json; pinned server-01 has 0 melee) is already covered by the 2026-11-27 proposal on issue-b396205aaecf, so no duplicate is filed here.

## Agent suggestion

### 2026-12-04T21:12:53.484Z — creator-studio-goal

Observed on 2026-12-04 in pinned run 20261204_210934, client PID 808, published game DLL generation 1038: after terminal commands mapeditor 1 and code_editor open, the journal recorded code_editor.scratchpad.rendered with configured_elements=10, presentation_config_valid=true, draw_submitted=true, and nonzero panel/source rectangles. Requesting screenshot_at_tick now scratchpad-json-gen1038 through the same dev-loop client command path returned terminal.command.unknown (command not registered). The spec-approved framebuffer capture path is therefore unavailable to verify visible pixels. This agrees with the existing source/runtime finding; no desktop screenshot was used or claimed. Please append this as current runtime evidence and keep visual acceptance unproven.

## Scheduled independent review

### 2026-12-06T20:42:58.259Z — build-wait-reviewer

A bounded independent review was queued as wake wake-dd75995aa0cc after 1587 completed work sessions (trigger=sync). The review is pending; this scheduling event is not evidence that the issue is fixed. The reviewer is instructed to append evidence, counterevidence, and a next check.

## Context

### 2026-12-06T20:48:10.966Z — issue-review-sweeper

proof_expectation: Visual proof from one isolated pinned run: request screenshot_at_tick <tick> <name> on the client through the dev-loop command path; the exact run journal records the command result and the run directory contains client-01/screenshots/<tick>-<name>.png plus .json whose build/generation/run/PID/tick/camera identity matches run.json and the journal. A build alone is not proof. Required discriminators from docs/specs/dev-loop/visual-proof-screenshots.md: hidden/covered-window capture equals visible capture of the same scene; a desktop/window BitBlt image is rejected; an impossible tick yields result=missed, never a false success.

## Review (not-implemented-unproven)

### 2026-12-06T20:48:46.928Z — issue-review-sweeper

Reviewer: issue-review-sweeper

Reviewer: issue-review-sweeper (wake wake-dd75995aa0cc, sweep issue-review-sweep-1587, 2026-12-06T20:4xZ). Read-only: no source edit, no build, no run started, no fix claimed, no closure, no proof-state change.

ISSUE BRIEF / READINESS
- `issue readiness issue-89efbbc86535` before this review: ready=false, score 7/10, missing summary, proof_expectation, risk; state=in_review; owner=unassigned; one task `screenshot-at-tick` with empty acceptance/evidence/method/owner.
- I filled the missing proof_expectation through `issue context` (visual proof: PNG+sidecar from an isolated pinned run; hidden-window capture equals visible; desktop BitBlt rejected; impossible tick = missed). Readiness after: ready=false, score 8/10, missing summary and risk.
- Summary and risk text were not invented; both remain for an owner.

PROOF STATUS
- `proof status` returns no record for this issue or for task_id `screenshot-at-tick`: no unit, integration, runtime, or exempt proof exists. A build would not be behavior proof either.

LINKED ARTIFACTS / CURRENT IMPLEMENTATION STATE
- The spec is unchanged and complete: docs/specs/dev-loop/visual-proof-screenshots.md requires `screenshot_at_tick <tick> [name]` and `... now [name]`, a PNG + JSON sidecar under logs/<date>/<run-id>/client-01/screenshots/, `result: captured|missed|failed`, build/generation/run/PID/tick/camera identity, framebuffer readback after the UI pass, and hidden/covered/headless support.
- Static search 2026-12-06: `rg screenshot_at_tick` matches only docs/prose, work/vehicle_physics_activity.json evidence quotes, and the fixture devscripts/quality/test_agent_coord.py:682. Zero matches in src/. No `screenshots/` directory exists anywhere under the retained logs tree.
- The only registered visual terminal command is still `agent.screenshot` (src/main-systems.cpp:964-983): it requires a relative `.bmp` path under logs/ and calls `captureAgentWindowBmp` (src/main-systems.cpp:200-297), which reads the window rectangle and copies desktop pixels with GetDC(nullptr)+BitBlt (:253-259). It writes BMP only; its event carries path/width/height/captured only (:977-981). No PNG, no sidecar, no requested tick, no truthful `missed`.
- The spec's preferred readback owner exists and is unchanged: src/host/host-runtime.cpp:1512-1518 `renderReadPixels` calls glReadPixels on the GL thread and is exported in the host API table (:3351). The missing work is terminal registration + PNG/sidecar + tick contract, not a new renderer.
- Related issues: issue-130ee745052a (agent.screenshot can capture an unrelated desktop window) and issue-a8a9bfe5f5f6 (private screenshots + OCR).

NEW EVIDENCE SINCE REVIEW id 140 (2026-11-22)
- Two runtime observations were appended to this issue: 2026-11-23 Bloodtest/bodycam run 20261123_192224 returned terminal.command.unknown for `screenshot_at_tick now`; 2026-12-04 run 20261204_210934 (generation 1038, client PID 808) also returned terminal.command.unknown for `screenshot_at_tick now scratchpad-json-gen1038`.
- Those journals are pruned: logs/ now contains only the 2026-12-05 and 2026-12-06 roots (two naming variants each). I could not re-read the cited events this sweep; the runtime claims survive only as issue prose. That is the retention gap already owned by issue-3f776ce60511, not a new finding.
- In the 14 days between reviews no owner, build, run, task acceptance, or proof record was added; the only state change is new -> in_review.

INFERENCE / UNCERTAINTY
- Acceptance is still unmet: not implemented at the specified contract, and unproven.
- Static absence: high confidence (source search + registration block + no artifacts).
- Runtime unknown-command: reported twice in issue prose and consistent with the static absence, but not independently re-verified now because the journals are gone (medium-high).
- I did not launch an isolated run, so I add no new runtime evidence this sweep.

CONTRARY EVIDENCE
- Not blocked by environment: the spec exists and the glReadPixels readback primitive is exported, so a small implementation is feasible.
- The window-level `agent.screenshot` proves some visual capture works; the gap is narrower than "no screenshots" - it is the framebuffer/tick/PNG/sidecar/missed-truth contract.

NEXT DISCRIMINATING CHECK
- Re-running "enqueue screenshot_at_tick" is no longer discriminating: it already returned unknown twice. The next check is implementation-level and needs an owner first: after the command is registered, in one pinned run verify (a) it resolves and the journal records the result; (b) with the window hidden/covered the PNG matches the visible capture of the same scene; (c) the sidecar's build/generation/run/PID/tick/camera match run.json and the journal; (d) an impossible tick yields result=missed. Cheapest pre-build gate: `rg screenshot_at_tick src/` must find a real registration, and `agent.screenshot` must not be reused as the backend.

PROCESS REVIEW
- None found new this sweep. The two process facts here are already owned: journal pruning (issue-3f776ce60511) and spec-presented commands that are not implemented (existing doc-command-check proposal on issue-91e3384b219b, 2026-11-21). The repeated inconclusive review loop for unowned issues is likewise already recorded on issue-91e3384b219b (review-while-waiting task).

Confidence: high on static not-implemented; high that no proof exists; medium-high on the two runtime unknown-command reports (journals pruned).
Verdict: not-implemented-unproven; no change since review 140. No source edit, build, run, close, or fix claim.
