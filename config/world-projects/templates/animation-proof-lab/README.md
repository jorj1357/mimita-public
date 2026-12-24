# Animation Proof Lab

This is a reusable creator template for authoring and checking animation work
inside MiMITA. It opens as a regular project with a small floor and a Luau goal
board. The board guides the workflow; it does not create editor assets or
declare goals successful by itself.

## Open it

In MiMITA's console, run:

```text
creator_template animation_lab animation-proof-lab
```

Start Play Test to see the current goal. Use the interaction prompts near the
spawn to view the previous/next goal, confirm that you personally observed the
current result, or clear that confirmation. Progress is stored in the project
as `animation_proof_goal_<number>.txt` and reloads when the script starts.

## Goals

1. Make and save a sign using the in-game GUI tools. Reopen it and inspect it.
2. Place a rig and inspect/select its parts.
3. Put a custom body model on a rig and confirm its parts remain editable.
4. Make a convincing walk with keys at ticks 0, 15, 30, 45 and 60. Scrub every
   key, play it, save it, and reopen it.
5. Attach a weapon to a limb and author a sword animation.
6. Animate that weapon's position, orientation/rotation and scale.
7. Change its model and color during the animation.
8. Bind the saved animation to an actor and verify playback for its state.
9. Make the weapon hit volume separate from the visible weapon and inspect it
   while scrubbing.
10. Author an original Captain Falcon-inspired moveset with authored poses,
    move windows, movement effects, and hit volumes.
11. Add sounds timed to the animation and verify their world position. Build an
    actor from arbitrary parts and give it a distinct Luau movement mode.

The exact current editor flow and file owner are in
[`docs/specs/animations/animation-proof-project.md`](../../../../docs/specs/animations/animation-proof-project.md).
General animation editor commands and asset paths are in
[`docs/specs/animations/animation-editor.md`](../../../../docs/specs/animations/animation-editor.md).

## Proof rule

Only confirm a goal after the in-game result is visible and saved data can be
reopened. If a step is unavailable in the current build, leave it unconfirmed
and record the missing UI/action/event. A confirmation records your attestation
in this project; runtime and asset evidence still need separate review.
