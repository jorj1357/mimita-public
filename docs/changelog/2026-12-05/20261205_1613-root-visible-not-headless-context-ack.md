# Root acknowledgement: visible (not headless) test requirement

## Changes

- Acknowledged high-priority user context `ctx-6d7b7de88a7c`
  ("ensure u test visible not headless") and confirmed it is already routed to
  its owning issue `issue-8bfc1ca56222` (Juggernaut 67-NPC 60 Hz / 240 FPS).
- Recorded a `proof_expectation` on `issue-8bfc1ca56222`: runtime proof must use
  a visible rendered client (normal window, no `--test-headless`), pinned to the
  exact EXE build and game-DLL generation with the run journal retained; headless
  or offscreen runs are supplemental only and cannot prove the 240 FPS render
  target.
- Appended the requirement and rationale to the issue discussion.

## Evidence

- `python devscripts/agent-coord.py context list --high --agent root` showed
  `ctx-6d7b7de88a7c` with `canonical_issue_id issue-8bfc1ca56222`.
- `docs/specs/dev-loop/agent-proof-and-verification.md` already separates visual
  acceptance from runtime proof and forbids claiming visible behavior from a
  hidden/headless window, so the requirement aligns with the existing contract.
- Isolated test runs already default to visible: `devscripts/dev_loop/cli.py`
  documents `--test-headless` as "hide isolated test windows (default: visible,
  so a human can watch and interact)".
- Prior visible diagnostic run `20261205_160249` (rendered 1024x768, no
  `--test-headless`, HUD observed) already satisfies the visibility instruction;
  its remaining residual is a quiet-host visible pinned run and an
  owner-reviewed raw-sample event contract, not a headless/visible dispute.

## Gate status

- Source: no source edited in this activation.
- Build: none requested or performed.
- Runtime: no new run started; referenced existing visible run.
- Proof: visibility requirement recorded; 240 FPS / 60 Hz acceptance remains open
  under the owning agent.
