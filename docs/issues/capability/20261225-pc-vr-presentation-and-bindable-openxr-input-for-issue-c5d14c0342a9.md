# issue-c5d14c0342a9: PC VR presentation and bindable OpenXR input for Quest Link

## Human report (verbatim, immutable)

> But then we just would kind of expand the input normalization like camera look around would be like the VR or whatever. Your left and right hands would be like how you aim stuff. And then like the triggers, you could bind it stuff.


## Agent suggestion

### 2026-12-25T22:35:21.765Z — quest-vr-spec

Draft R-VR-PC-01 is in docs/specs/vr/pc-vr-openxr.md. Cold prompt: docs/handoffs/2026-12-25-pc-vr-openxr-agent-prompt.md. Proposed proof: session transitions, valid stereo submissions, independent head/hand poses, remapped trigger edges, focus clearing and desktop fallback. Events are proposed and require catalog review. The existing InputRouter owns normalized actions; OpenXR owns session and view presentation. Next agent should trace actual functions, refine event fields and budgets, review owners and build ordered tasks before implementation. No headset rendering or OpenXR runtime proof exists.

## Agent suggestion

### 2026-12-25T23:07:41.206Z — quest-vr-parity

Scope update from ctx-93e866d5e54c: the end goal is seamless launch and complete supported Windows desktop capability parity in PC VR, including creation, settings, multiplayer, terminal, diagnostics and live debugging. The prior stereo/input milestone is only a first slice. Use docs/specs/vr/pc-vr-openxr.md and the updated cold prompt. Require a baseline-to-VR capability matrix, automatic entry when ready, clear fallback and per-capability paired evidence. No full completion claim while supported rows remain unproven.

## Agent suggestion

### 2026-12-25T23:08:46.302Z — quest-vr-parity

The complete seamless desktop parity goal is tracked by parent issue-8109043933b1. This issue remains the presentation and spatial input dependency. The parent adds automatic launch, full creator/player/developer workflow inventory and paired evidence.
