# TDM autonomous proof goal

## Task

Clarify issue `issue-734b62c71cd1` using the user's request for autonomous play and verification.

## Decision record

- Problem and evidence. The TDM issue covers implementation, and the user needs a complete experience the agent can operate and inspect.
- Rejected alternative. Making the full GUI migration a prerequisite would delay TDM proof across unrelated screens.
- Chosen option. Add an ordered autonomous proof plan to the existing issue and link the GUI work separately. The [TDM specification](../../specs/gamemodes/luau-authored-teamdeathmatch.md) remains the behavior contract.
- Falsifiable check. A fresh agent can launch TDM, exercise the normal entry, observe the game and report the first failing step with evidence.

## Evidence

The issue records the proof sequence and remaining visual checks. No runtime behavior was changed or verified in this documentation pass.
