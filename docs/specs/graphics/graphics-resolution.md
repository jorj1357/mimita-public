# Graphics Resolution and Fullscreen

## Purpose

Define the available window and fullscreen modes, including Counter-Strike-style
stretched game resolution.

## Audience

This specification is for the graphics settings, window-management, and
rendering owners.

## Scope

This specification covers the game image and display mode, including whether
the GUI is included in stretched output. GUI element layout is defined by
[the GUI specification](../gui/guiv2.md).

## Does not define

This specification does not define GUI element layout. It does define whether
the completed GUI image is included in the stretched frame for modes 5 and 6.

## Fullscreen modes

The `fullscreen` setting uses these values:

| Value | Mode | Behavior |
| --- | --- | --- |
| `0` | Windowed | Run in a normal window. |
| `1` | Exclusive fullscreen | Use exclusive fullscreen at the selected game resolution. |
| `2` | Borderless fullscreen | Fill the display with a borderless window, without the stretched-resolution behavior below. |
| `3` | Exclusive fullscreen stretched | Use exclusive fullscreen and stretch the game image to fill the display. |
| `4` | Borderless fullscreen stretched | Fill the display with a borderless window and stretch the game image to fill it. |
| `5` | Exclusive fullscreen stretched, full frame | Render the entire game frame, including GUI, at 1024x768 and stretch it to fill the display. |
| `6` | Borderless fullscreen stretched, full frame | Render the entire game frame, including GUI, at 1024x768 and stretch it to fill the display. |

## Stretched fullscreen

In modes `3` and `4`, render the game image at the selected game resolution and
scale it to fill the display, even when their aspect ratios differ. For
example, render the game at 4:3 on a 16:9 monitor, then stretch the image
horizontally to fill the 16:9 display. Characters and other objects therefore
appear wider, like stretched-resolution play in Counter-Strike.

Modes `3` and `4` render the game world at the selected game resolution and
stretch that world image to fill the display. GUI and HUD elements, including
the 2D crosshair, are drawn afterward at the display resolution and keep their
normal display aspect ratio.

Modes `5` and `6` always render the complete game frame at exactly 1024x768,
regardless of the selected resolution setting. The world, GUI, HUD, and 2D
crosshair are composed together at that resolution, then the whole image is
stretched to fill the display. GUI and HUD elements therefore appear wider on a
16:9 display, just like the game world. Mode `5` uses exclusive fullscreen;
mode `6` uses borderless fullscreen.

All stretched modes fill the display without adding black bars or cropping the
game image. Modes `3` and `4` differ only in exclusive versus borderless
fullscreen. Modes `5` and `6` use the same full-frame stretch behavior and
differ only in exclusive versus borderless fullscreen.

## R-FULLFRAME-01 — full-frame presentation contract

For modes 5 and 6, compose world, menus, GUI, HUD, console and the
2D crosshair in one 1024x768 scene, then map the entire scene to the
entire framebuffer independently on each axis. Do not add bars, crop,
or draw a second crisp copy at output size. This applies at every display
size and after a live mode change or resize. Mouse hit testing must map
window coordinates back into the same scene space. The crosshair follows
the active aim rule in that space.

Disabling visual effects must preserve scene composition and scaling.
Modes 3/4 keep their separate output-resolution HUD behavior.

Proof requires a scene-size and output-size record, the actual presentation
viewport and source target, a GUI/crosshair coordinate check, and a visible
pixel comparison across 4:3 and widescreen outputs with PostFX full, minimal
and off. A missing target or a mismatched size must fail the verdict.

### Decision log

2026-12-18 — issue-8237d36d84d0. Keep modes 5/6 at 1024x768 for any
output size. The user requested the complete frame stretch consistently.
Effects may be disabled independently of scaling, because bypassing the
scene target otherwise changes the visible geometry.

2026-12-18 — Runtime run 20261219_052659, generation 1386, reported
mode 6 applied but the game-side mode accessor returned 1920. The resident
renderer and replaceable game DLL must not share private C++ layout for
presentation policy. Read the applied mode from the game-owned VideoSettings
owner, updated from the resident apply result. A mode 6 verdict must agree
with the applied mode and the UI scene dimensions in the same run.

## R-FULLFRAME-01 regression verification

Run `python devscripts/dev-loop.py --scenario-file devscripts/scenarios/fullscreen_full_frame_v1.json --visible`
after changes to video mode, UI composition, PostFX or crosshair projection.
The scenario checks the applied mode, scene UI, crosshair space, effects-off
blit and shader viewport, and rejects failed presentation verdicts.

Generation 1390 passed all seven assertions in run 20261219_055804.
Evidence is in `docs/evidence/fullscreen-full-frame-1390.json`. The observed
output was 1920x1080. A physical 4:3 display and human visual review remain
unverified. Matching-size output retains the scene target for the same
composition contract.

The renderer layout changed in commit da7febb64 when window lifetime and
thread ownership fields were added. The December 17 resident EXE and newer
game DLL disagreed on the private mode field offset. Game presentation now
uses the applied VideoSettings mode.
