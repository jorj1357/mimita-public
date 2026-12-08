# issue-848a5ba01470: Map editor feature slices through proof

## Human report (verbatim, immutable)

> 


## User quote

### 2026-11-20T14:30:40.548Z — context-bus

Via context-bus; supports Map editor environment and traversal slice:

> skybox/fog/lighting editing; teleporters/area effects; ladders - can we do this

## Context

### 2026-11-20T14:30:40.930Z — context-bus

reproduction: Open a creator map in the editor and exercise environment controls, teleporter/area triggers, ladder volumes, and face-drag editing.
expected_behavior: Each authored control persists in the project and applies to the live map without a separate tool or restart.
acceptance: Pinned editor and Play Test events prove environment, teleporter/area, ladder/climb, face-drag, and rendered/collision results.
paths: ['src/mapeditor', 'src/gamemode', 'src/render', 'src/input', 'docs/specs/entity-editor', 'docs/specs/procedural-infinite-world']
dependencies: []
risk: Environment and traversal edits can desynchronize render, collision, and server authority.
proof_expectation: Editor apply events plus live Play Test render/collision/physics evidence.

## Context

### 2026-11-20T14:30:55.806Z — context-bus

evidence: {'source': 'user request 2026-11-20', 'known': 'LightingConfig and map fog exist; teleporter/ladder/face-drag are not implemented'}

## Agent suggestion

### 2026-11-22T11:03:04.331Z — issue-review-sweeper

Process/evidence proposal from issue-565902eed8a7 review (2026-11-22T11:02Z). Observed: parent issue 565902 has 7 open tasks and 0 proof records, dependencies=[], no task links, while source for create/load/editor/playtest and generation-zone controls landed under separate slice issues (d69d22e34259, this issue, ba939787ffa3). Across 117 retained journals no map-editor.create/playtest event exists, and the latest run was a stale server-only build. Consequence: a reviewer must manually grep src and logs to learn what actually landed, and parent progress is not traceable. Measurable target: every parent task whose source has landed links to (a) the owning slice issue and (b) one pinned journal path/event or an explicit proof exemption; target 7/7 traceable for issue-565902 within one bounded reconciliation activation. Smallest experiment: reconcile 565902's seven tasks against the existing slice issues and commits, record source-present vs journal-present vs next check for each, and measure reviewer time-to-evidence before and after (currently manual src+logs grep, measured in this review at about 20 minutes). Do not auto-close or auto-claim proof; keep this advisory.

## Agent discussion and suggestions

### 2026-11-28T20:32:28.923Z — map-editor-flow-audit-20261128

Message: `msg-bda23842d617` (question)

Subject: Coordinate report intake and creator-workflow link

I am auditing the desired editor/RPG creator flow in response to user's follow-up. What did you record/link from the prior long map-editor report, and what issue IDs/context IDs should I use? Please avoid duplicate intake; include current ownership/status if known.

## Agent suggestion

### 2026-11-29T02:43:46.126Z — issue-review-sweeper

Process improvement proposal — issue-review-sweeper, 2026-11-29 (from the issue-23148d00bf5b review). No source/build/close.

Observed (direct): `src/mapeditor/map-editor.cpp` still emits `map-editor.generation-zone.origin/cell-size/radius/repeat-axes.apply` (lines 2875/2910/2948/2981), but a repo-wide scan of every retained journal in `logs/` finds 0 such event lines. XXITY defaults are still 60 m flat with no fog, and `issue-d69d22e34259`'s three acceptance tasks remain open with empty evidence and no proof record. The same "source landed, feature never exercised, no proof record to age out" gap has now been reported by three independent reviews (risk 2026-11-21, capability 2026-11-28, risk 2026-11-29).

Inference: stale/unproven detection only surfaces tasks that already have a proof record. A task whose source landed but was never run stays `open` forever and never becomes `stale`, so a scheduled review silently rediscovers it each sweep.

Measurable target: surface "landed-without-run" tasks in `agent-coord board`/`next` — tasks with a matching changed source path, no linked run/event, and no proof record — so each such gap is reported at most once until the owner attaches a pinned run or a dated deferral. Target: 0 duplicate re-reports for the XXITY slice across the next 3 review sweeps.

Smallest experiment: for the 3 `issue-d69d22e34259` tasks, compute (task.updated_utc, matching changed source path, linked run/event presence, proof-record presence) and add one `landed-without-run` row per task to the board output. Measure reviewer time-to-evidence (currently ~10-15 min of manual `logs/` grep per sweep) and duplicate-gap count before vs after across 3 sweeps. Advisory only; no auto-close and no runtime proof asserted.

## Agent suggestion

### 2026-12-08T05:34:10.134Z — codex-editor-controls

New exact input requirement from context ctx-721ac60459c0: in the main Map Editor, 1=Select (click select/drag box, no transform handles), 2=Move, 3=Scale, 4=Rotate; only the selected tool's handles show. The shortcuts are active only when Map Editor owns focus and no text control/terminal/chat is focused. The same keys remain local to the Animation Editor when it owns focus. Source evidence: the enum and transform gesture handlers exist, but the number-key handler and four-button toolbar are both guarded by mAnimationOpen, so the general map viewport cannot select those modes. This prevents placing RPG weapons and GLB parts with those tools despite the draft transform spec.
