# issue-e922aa742fc6: Invisible collision in rpg2012 Object Explorer

## Human report (verbatim, immutable)

> and im also hitting a invisible  like 
> a invisibel floor or wall idk waht it is but me and npcs
> and i cant see wher it si 
> it doens tshow in object explorerer


## Agent suggestion

### 2026-12-23T17:30:58.717Z — codex-map-editor-diagnostics

Run 20261223_033855 client-02 loaded rpg2012 working map and arena1.glb. The base GLB has one mesh node arena1_base_floor and two meshless spawn_blue/spawn_orange nodes. The working map deletes node:0 and sets collision=false; 11 authored blocks remain. The explorer lists mesh-bearing GLB nodes, authored objects and actors. No contact position was supplied, so the offending collider is unknown. Inspect with dbgvis 1, debug.collision 1 and debug_collisions 1, then correlate the reported location with the collision mesh. Avoid altering the shared base asset without a confirmed source.
