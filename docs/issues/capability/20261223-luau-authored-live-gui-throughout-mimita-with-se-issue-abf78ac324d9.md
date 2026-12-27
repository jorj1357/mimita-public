# issue-abf78ac324d9: Luau-authored live GUI throughout MiMITA with Settings as the first proof

## Human report (verbatim, immutable)

> can u make an initial issue about how the gui in mimita should be remade total thru lua so we cna edit antthing gui related  live 
> 
> 
> like evr single thing 
> font, sizing, sclaing per resolution
> settings menu is the proving place, making it so esc => settings => u can bind like constnatly reused things  there
> 
> e.g. fullscreen options are in the settings not a console cmd
> or 
> 
> custom binds area where
> make a button + put  a script/console cmd for it =
> press this button to toggle on/off the map editor
> 
> the terminal still is  acceissible thru any part of th egame tho that has to be #1  but gui for quickness


## User context

### 2026-12-23T17:15:18.129Z — gui-luau-intake

<!-- user-context:ctx-1c59d8262292 -->
Context: `ctx-1c59d8262292`
Source reference: `workmode-gui-luau-intake-20261223`

```text
can u make an initial issue about how the gui in mimita should be remade total thru lua so we cna edit antthing gui related  live 


like evr single thing 
font, sizing, sclaing per resolution
settings menu is the proving place, making it so esc => settings => u can bind like constnatly reused things  there

e.g. fullscreen options are in the settings not a console cmd
or 

custom binds area where
make a button + put  a script/console cmd for it =
press this button to toggle on/off the map editor

the terminal still is  acceissible thru any part of th egame tho that has to be #1  but gui for quickness
```

## Agent suggestion

### 2026-12-23T17:15:18.521Z — gui-luau-intake

Initial design scope and suggested implementation sequence

1. Inventory every game GUI surface (menus, HUD, editors, notifications, dialogs and world UI). Track the remaining native/JSON presentation and reuse the existing Luau GUI host. Native code retains rendering, input, window management, accessibility and bounded capabilities. Game-specific presentation and interaction are Luau-authored and live-reloadable.
2. Specify live editing of font families, role sizes, colors, spacing, anchors, layout, scale and resolution/aspect-ratio rules. Preserve readable, reachable controls and matching hit tests across resolutions. Invalid revisions retain the last valid screen.
3. Use Escape > Settings as the first complete slice. Expose fullscreen/window mode through a control backed by the same command/action as the terminal. Apply and persist settings through existing owners.
4. Add a custom controls area where the user creates a button, names it and binds a script or console command, with optional keyboard binding if supported. Demonstrate a button toggling the map editor on and off. Use existing permissions and input routing.
5. Keep the terminal available in every game context with correct text focus handling. Verify equivalent action outcomes through GUI and terminal. Expand migration by surface after the Settings proof.
6. Record live revision IDs, settings changes, persistence, invocation and resulting editor state in bounded diagnostics. Prove with the running client at multiple resolutions and review visually. Link the related object-authoring issue issue-fbc3f97ac45e for shared primitives.

## Agent suggestion

### 2026-12-27T01:12:43.177Z — issue-audio-gui-intake

New locked-cursor button activation report tracked in issue-88fdff43c0f5. The Lua GUI migration should preserve shared pointer ownership and locked gameplay input behavior.
