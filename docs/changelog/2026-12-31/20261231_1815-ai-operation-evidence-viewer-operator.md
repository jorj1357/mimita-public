# AI operation evidence, viewer companion and bounded operator

## Task

Implement the first autonomy slice from `issue-82831e7535e5`: read-only
evidence packets (`issue-e69e3db5d882`), a bounded operator
(`issue-d5ea6b6b7baf`), and an evidence companion in the existing dev-loop
Client windows view (`issue-f0b932e4c206`). Prove them through a real
editor-to-Play-Test workflow. No game-source edit or DLL build was made.

## Changes

- `devscripts/dev_loop/evidence_packet.py`, `devscripts/agent-evidence.py`:
  extract requested/delivered/consumed/state/visible/persisted stages from
  existing journals, bound expected events to the action window, compute
  movement displacement, and preserve raw event references.
- `devscripts/dev_loop/operator.py`, `devscripts/agent-operator.py`,
  `devscripts/operator-plans/editor_playtest_v1.json`: execute declared
  existing commands, wait on evidence, stop at the first missing stage, save
  bounded screenshots/frame samples, and never retry mutating actions after
  state changed.
- `devscripts/dev_loop/gui.py`: read-only evidence strip in Client windows
  showing run/action/stages/recent verdicts, latest screenshot and
  Open run/image/clip buttons. It never sends input or changes focus.
- `devscripts/agent-clip.py`: assemble sampled framebuffer frames into MP4
  plus source/hash manifest.
- `devscripts/quality/test_agent_evidence.py`: four evidence tests,
  including missing widget, prior-state exclusion and movement displacement.
- `docs/specs/dev-loop/dashboard.md`: `R-AGENT-EVIDENCE-01` and clip button.
- `docs/handoffs/2026-12-31-ai-game-operation-plan.md`: proof, limits and
  ordered remaining plan against generation 1755.

## Evidence

- Positive run `20261231_180945`, pinned generation 1752: 10/10 operator
  steps, real pointer context menu -> Add Object -> Block -> shape cycle,
  project save, Play Test, 29.3098 m movement ticks 1095-1184, jump and
  return. Report `logs/2026-12-31/20261231_180945/evidence/operator.json`.
- Clips `logs/2026-12-31/20261231_180945/evidence/clips/play.mp4` and
  `move_forward.mp4`; source frame manifests beside them.
- Viewer `logs/2026-12-31/20261231_180945/evidence/viewer-live.png` shows
  selected client hosted beside the read-only evidence strip. The run was left
  online for the user to watch.
- Negative operator run `20261231_175125` stopped at `consumed` when the
  tracked `mapeditor_play_button` turned out to be editor pause/play, not Play
  Test. Later runs use the existing `mapeditor playtest` command and record
  the missing real-pointer Play Test control as a gap.
- Hosted transition limit: in run `20261231_180749` the selected client
  process exited while the operator opened an editor project; operator stopped
  at `visible`. Completed clients host normally. Added as a finding on
  `issue-f0b932e4c206`.
- Unit tests `python -m unittest devscripts.quality.test_agent_evidence -v`:
  4 passed. Python compile checks passed for edited/new scripts.

## Decision record

- Problem and evidence: command success and separate journals did not show
  which stage of an action succeeded; the dashboard showed a client window but
  not the action's evidence. A real Play Test clicks the wrong meaning of
  "play" unless the target and consuming owner are checked.
- Rejected alternatives: a new automation input stack was rejected because
  existing `agent.gui_button`, `agent.input`, `agent.move` and dev-loop command
  delivery are runtime-proven; a separate viewer was rejected because the
  existing dashboard already hosts the client; full-journal polling in the Tk
  loop was rejected for CPU cost; treating sampled frames as continuous video
  or human acceptance was rejected because samples do not prove motion or
  visual quality.
- Chosen option: read-only packet extraction over existing journals, a bounded
  operator over existing commands, an evidence strip in the existing dashboard
  and ffmpeg assembly of sampled framebuffer frames with manifests.
- Falsifiable check: a missing widget must fail at delivered without state;
  an older same-name state event must not satisfy a new action; a move needs
  start and end displacement; a wrong Play control must stop the operator; the
  dashboard evidence strip must update without sending game input. These were
  observed in unit tests, runs above and the viewer artifact.

## Remaining

Hosted-client lifetime through editor project launch, tracked Play Test UI,
jump/landing state assertions, retry negative branch, and the primitive-part
actor demonstration remain open under the linked owner issues.
