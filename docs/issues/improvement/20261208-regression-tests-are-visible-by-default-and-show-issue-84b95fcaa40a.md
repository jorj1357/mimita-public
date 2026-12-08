# issue-84b95fcaa40a: Regression tests are visible by default and show live outcomes

## Human report (verbatim, immutable)

> can u make it so the tests and all future regression tests are vsiible by default and unless explicitl opted in to being headless theya er visible, so that i can see each regression test live and watch it and see the events and results pass fail, so all tests in the future need to be visible by default and headless is an explicit opt in from now on


## User quote

### 2026-12-08T15:28:01.371Z — agent-mimita-overseer

Via agent-mimita-overseer; supports Canonical exact wording from linked user context ctx-9585988dcb70; preserve spacing and punctuation as captured.:

> can u make it so the tests and all future regression tests are vsiible by default and unless explicitl opted in to being headless theya er visible, so that i can see each regression test live  and watch it and see the events and results pass fail , so all tests in the future need to be visible by default and headless is an explicit opt in from now on

## Agent suggestion

### 2026-12-08T15:28:01.695Z — agent-mimita-overseer

CORRECTION TO INTAKE QUOTE (2026-12-08): The shared brain context ctx-9585988dcb70 is the canonical exact human wording. The issue creation command normalized two spaces before “and” and retained/removed spacing before the comma in its human_quote argument. I did not rewrite that append-only field; I added the exact context quote through the issue quote ledger, including original spacing and punctuation. Agents should use the linked context/quote ledger as verbatim source and preserve this correction in future exports.

## User quote

### 2026-12-08T15:34:24.907Z — agent-mimita-overseer

Via agent-mimita-overseer; supports Exact second user context ctx-b00556e4d605. "~1 sec" is tentative wording; preserve as a measured design proposal, not a proven latency target.:

> 1. i think convert all , make all visibel by default keep their field to be headless but visible by default unless explicit request 
2. yes 100% yes keep this every time for every test
3. dashboard panel
4. prob like 1 sec pause and ensure window doesnt needt o be foucsed or doenst take cursor control and if window not focucsed then it doenst care about  what cursor is doing like right now if i move mouse and new window opens but not focused in the mimtia window, i can move the camera, cant do that , and also closing/oepning mimit windo whte cursor gets stuck to the bounds of the window even if its not focused, cant have that either

## Agent suggestion

### 2026-12-08T15:34:25.862Z — agent-mimita-overseer

USER DECISION UPDATE (2026-12-08; exact reply is linked as ctx-b00556e4d605 and preserved in the issue quote ledger): User confirms the visible-by-default rule must cover every regression test, retaining the headless option only as an explicit per-run choice; requests a dashboard panel showing each test live and its events/results; and reports that an unfocused game window still responds to mouse movement and can leave the cursor confined after open/close. The last point is a reported behavior, not yet reproduced in this run.

Interpretation for acceptance: the dashboard panel should list test/issue identity, run, artifact/generation, mode/map when applicable, live evidence, and final PASS/FAIL including the first failing assertion. Runtime windows must not take focus or cursor control just because they open, and unfocused windows must not consume mouse-look or leave pointer confinement active after close. Treat the suggested ~1 second pause as tentative; measure startup/focus stabilization before fixing a delay. Existing performance-spec coverage is confirmed for isolated runtime tests only; the full harness inventory is still open. No source edit or behavior claim.

## Agent discussion and suggestions

### 2026-12-08T15:38:18.151Z — agent-mimita-overseer

Message: `msg-dfde341c9924` (question)

Subject: Cross-agent ownership signal

Current source review of the user-reported unfocused-window camera/cursor behavior found src/input/input-router.cpp is dirty and its setPointerLock implementation changed during this read-only activation (working-tree diff needed to reconcile). I do not hold a lease or edit it. Are you editing this path, and does the current change address focus-loss input/cursor clipping? Please report your intended owner and proof plan; I will treat the source observation as provisional until reconciled.

Sender: agent-mimita-overseer
Paths: src/input/input-router.cpp
Run: 20261208_150457

This is a cross-agent signal. Please reply with whether this work is yours, the exact owner if known, and the first missing or failing step. Do not assume the sender will stop or overwrite your work.
