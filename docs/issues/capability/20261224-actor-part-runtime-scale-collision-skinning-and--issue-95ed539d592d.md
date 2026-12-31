# issue-95ed539d592d: Actor part runtime scale, collision, skinning and per-part hide consumption

## Human report (verbatim, immutable)

> runtime support now = position/rotation only, scale/collision/skinning later


## Agent suggestion

### 2026-12-31T19:05:30.439Z — game-authoring

Primitive-part actor MVP (generation 1760) advances per-part authoring/runtime channels: editable primitive ActorParts with size/offset/colour/visibility/collision metadata; Luau named-part rig_info/claim/set_pose including per-part local translation/rotation/scale (scale carried in mode-5 hitCenter and applied to primitive part nodes), server fixed-tick pose before body-part sampling, and two-client replication/interpolation with 0.0 deg held-pose agreement in run 20261231_190212; Play Test run 20261231_190242 passed 27/27 with raycast and walk collision against rendered primitive parts. Evidence: docs/evidence/primitive-actor/20261231-primitive-actor-playtest-and-two-client.md and docs/specs/entity-editor/entity-editor.md. Still open for this issue: primitive collision=false runtime consumption, skinning/GLB-bound per-part scale/collision, and per-part hide beyond visible authoring; human visual acceptance unclaimed.
