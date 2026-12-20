# 20 open decisions (ordered by dependency)

Recommendations are proposals. Do not amend existing normative specifications until approved.

1. **Project:** You want one .mproj with 2D/3D/audio/video/code. Folder manifest referencing versioned subdocuments (recommended for efficient edits and migration), or one huge JSON? Can subdocuments open alone?
2. **Identity:** Unique stable IDs per object/clone are intended. Random immutable instance UUID + separate SHA-256 asset/content hash (recommended), or hash-only (identical clones collide)? Separate runtime handles?
3. **Hierarchy:** Folders and models are objects. Should folders organize only and models transform children (recommended), or every parent affect position?
4. **Reparent:** Preserve world transform by default (recommended), or local transform? What about singular scale?
5. **Deletion:** Refuse when referenced, cascade, or leave unresolved links? Recommend preview then cascade dependent constraints and warn/reject other references.
6. **Properties:** A shared registry with type, units, range, default, permissions and replication (recommended) or arbitrary untyped values? How may projects define new typed properties?
7. **Precision:** Physically finite validated values, optional high-precision data (recommended), or multiscale physics research? What smallest object and largest scene actually need to work first?
8. **Transforms:** Multiple objects in local mode use active object's axes or their own axes? Recommend visible pivot mode with selection center default.
9. **Snap:** Grid, surface, vertex simultaneous: which wins? Recommend vertex > surface > grid with visible target.
10. **Placement:** If no direct surface hit, nearest to camera, cursor ray or selected object? Recommend bounded distance from forward ray, then visible camera-forward fallback.
11. **Healing:** Max-health % per tick (changes speed with Hz) or per simulation second (recommended: 60%/s equivalent to 1% at 60 Hz)? Should overlapping pools stack?
12. **Time:** Supported positive tick rates and time scaling (recommended), reverse playback via recorded state, or literal reverse live simulation? What max tick/workload budget?
13. **Play:** Auto-save immediately or pin unsaved draft (recommended)? Stop discard all runtime changes with optional explicit diff apply?
14. **Script failure:** Infinite loop, excessive allocation or bad reload: stop offending script, retain previous valid revision and show reason (recommended), or shut down project server?
15. **Template revision:** Edits affect only future clones (recommended), existing clones, or explicit migration choice?
16. **Inventory:** Global account, project-scoped or both? Recommend project gameplay inventory + distinct global asset ownership.
17. **Material:** Independent physical preset from appearance/material layer and texture asset (recommended), or tied together? Should preset change reset overrides?
18. **Physics fidelity:** Bounded energy/contact model and visual approximation (recommended), or full heat/fracture simulation for every material? What first quantitative benchmark?
19. **Timeline:** Rational seconds with explicit rates/domain conversions (recommended, existing C04), or universal raw ticks? Is a 30-tick clip at 60 Hz 0.5s with end-exclusive key sampling?
20. **Collaboration:** Another user edits the same field after you: undo rejects with visible resolution (recommended), force-overwrites or merges? Are view/selection private or shared presence?
