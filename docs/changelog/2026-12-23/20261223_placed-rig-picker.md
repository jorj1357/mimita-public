# Placed rig picker

## Changes

- R-ANIM-EDITOR-TARGET-01 adds a body picker under Object Explorer > Add Object > Rig.
- A selected placed actor can open Animate rig. The preview uses its avatar and placement.
- The animation panel provides a limb list, viewport picking, and New clip.

## Decision record

The requested workflow needs a visible, selectable body connected to the timeline. The existing animation preview targeted the current avatar and did not create an explorer object.

We considered a separate rig object and a second preview system. Those would duplicate actor placement and pose ownership. We reuse authored actors, the shared avatar preview, and the existing animation draft. Clips are saved per avatar. Editing waits for the model to load.

The falsifiable check is that a picked body appears in the explorer, its limb can be selected and keyed, and the saved clip reopens for that avatar. Runtime proof is recorded below when available.

## Evidence

- Gen 1534, run 20261223_180246, client-01 journal: the picker created an authored actor with the selected avatar. Clicking the viewport selected leftLeg, the timeline scrubbed to tick 29, and Key and Save override produced anim.editor.key.added and anim.editor.override.saved.
- Gen 1535, run 20261223_180714, client-01 journal: reopening the project and choosing Animate rig reported anim.editor.rig.target.ready for the selected avatar.
- Gen 1535 build succeeded in 70.884 s. The postmortem at .dev/build-timings/game-dll-20261223T180549049797Z-cc1fa0.json records 49.922 s in changed-source preflight and no header fanout.
- Test runs were stopped. The viewport and panel were exercised with injected input and framebuffer captures. Human acceptance remains open.
