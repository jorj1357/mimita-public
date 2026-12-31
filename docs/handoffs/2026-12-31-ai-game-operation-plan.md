# AI game-operation implementation plan and proof

Date: 2026-12-31
Umbrella: `issue-82831e7535e5`
Evidence: `issue-e69e3db5d882`
Operator: `issue-d5ea6b6b7baf`
Latest observed generation: 1760 (`build/game/current.json`, after the primitive actor slice)
Runtime proof generation: 1752 (pinned DLL `d0284707...` build artifact)

## What shipped and what is proven

- `devscripts/dev_loop/evidence_packet.py` and `devscripts/agent-evidence.py`
  extract a read-only stage ledger from the existing client/dev-loop journals.
  Stages are requested, delivered, consumed, state changed, visible and
  persisted. Missing required evidence names the first missing stage; stages
  without a declared expectation stay unchecked. The extractor bounds
  expected events to the action's own command window, so an older state event
  cannot satisfy a later action.
- `devscripts/dev_loop/operator.py` and `devscripts/agent-operator.py` execute
  a declared plan through the existing dev-loop command path. They never
  inject input directly, wait for owner/state evidence, check final movement
  displacement, save bounded screenshots and stop on the first missing stage.
  Retry is opt-in only for safe idempotent request/delivery failures.
- The existing dashboard Client windows view now carries a read-only evidence
  strip: current run/action, six stages, first failure, recent verdicts, raw
  journal location, latest screenshot thumbnail and Open run/image/clip
  buttons. It reuses the existing hosted client and screenshot sidecars.
  `docs/specs/dev-loop/dashboard.md` carries `R-AGENT-EVIDENCE-01`.
- `devscripts/agent-clip.py` assembles bounded framebuffer frame samples into
  an MP4 plus manifest (source PNG hashes, ticks, output hash). It is frame
  sampling, not desktop capture or human visual acceptance.

## Runtime evidence

- Positive operator run `20261231_180945`, generation 1752: 10/10 steps
  evidenced through real pointer context menu, Add Object, Block, shape
  cycle, save, Play Test, 29.31 m movement over ticks 1095-1184, jump and
  return to editor. Evidence:
  `logs/2026-12-31/20261231_180945/evidence/operator.json` and `.md`,
  screenshots under `client-01/screenshots/`, clips
  `evidence/clips/move_forward.mp4` and `play.mp4`.
- Viewer evidence: `logs/2026-12-31/20261231_180945/evidence/viewer-live.png`
  shows the selected client hosted in the existing dashboard beside the
  read-only evidence strip. The run is intentionally left online for the
  user to watch.
- Negative operator run `20261231_175125`: clicking tracked
  `mapeditor_play_button` delivered, but that control is editor pause/play,
  not Play Test. The operator stopped at `consumed` with no Play Test event.
  Play Test was then performed through the existing `mapeditor playtest`
  command in later runs. The missing tracked Play Test control is a gap for
  real-pointer-only operation, not hidden by the operator.
- Hosted live-client limitation: run `20261231_180749` had its client
  selected while the operator launched the editor project; the client
  process exited before the first screenshot, so the operator stopped at
  `visible`. The completed-run client in run `20261231_180945` hosts and
  updates normally. Do not claim uninterrupted live hosting across editor
  transition until this is reproduced and fixed.

## Ordered remaining plan

1. Stabilize hosted-client lifetime during editor project launch; add a
   dashboard-side liveness indicator and regression proof (owner:
   `issue-f0b932e4c206`, linked to `issue-82831e7535e5`).
2. Expose Play Test as a tracked, addressable real UI action if it has a
   visible control; otherwise remove the misleading visible path and make the
   command the documented owner. No duplicate play-test action.
3. Expand operator assertions for jump/landing, stale client and a missing
   widget negative run; record bounded retry evidence without mutating twice.
4. Primitive-part actor MVP was completed through the existing game-authoring
   owner (`issue-e449b56a4e8b`, generation 1760): one Part-assembled editable
   actor, Luau named-part animation with continuity evidence, Play Test reuse
   as NPC, two-client observation and save/reopen — runs `20261231_190242`
   (PASS 27/27) and `20261231_190212` (errors=[]); evidence
   `docs/evidence/primitive-actor/20261231-primitive-actor-playtest-and-two-client.md`.
   Remaining actor gaps (group/Model, `collision=false`, >6 parts, GLB-bound
   runtime scale/skinning, `editor.request` authoring, human visual review) stay
   with `issue-e449b56a4e8b` / `issue-95ed539d592d` and the game-authoring plan.
5. Movement, constraints, ladders, runtime object access, Luau authority,
   mode catalog and TDM remain with their existing owners listed in
   `docs/handoffs/2026-12-30-game-authoring-implementation-plan.md`.

## Limits

Human visual acceptance is still separate. Framebuffer clips prove only the
sampled frames. The operator has not been used yet to edit source or drive a
two-client actor scenario; those are later demonstrations.
