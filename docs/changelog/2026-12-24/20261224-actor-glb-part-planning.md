# Actor GLB part planning

- Issue: issue-d5ecfe5fe7ec, linked to issue-e449b56a4e8b.
- Rule: R-MAP-EDITOR-AUTHORED-ACTOR-01.
- Scope: specification and implementation handoff only.

## Decision record

Problem: the user reports generic ActorLimb rows, shared positions and missing
icons. Source inspection found six role records matched to the first named
body part. The abusivegirl3 source references a GLB with six named mesh nodes.
The reported UI state has not been reproduced in this session.

Options: a separate mesh database would duplicate loader and attachment
identity. Automatic position-based naming can misclassify posed or mirrored
parts. Reuse existing loader identities and attachment ownership with explicit
mapping where ambiguous. This preserves source assets and saved references.

Falsifiable check: select and transform a named part, save and reopen it,
verify the same geometry and identity, then inspect animation, Play Test and
the visible Explorer icons. Shared origins and duplicate names must remain
distinguishable.

## Changes

- docs/specs/entity-editor/entity-editor.md:2448–2480
  Before: no actor GLB conversion section.
  After: "### Actor GLB part conversion and Explorer presentation — 2026-12-24"
  and the accompanying conversion, selection, icon and proof contract.
- docs/issues/capability/20261224-convert-actor-glb-body-parts-into-selectable-nam-issue-d5ecfe5fe7ec.md
  New generated issue, including the ordered implementation handoff.

## Evidence and limits

- Inspected player-loader.cpp:164–180 and map-editor.cpp:1051–1120,
  14190–14235. The referenced GLB contains six named mesh nodes and no skins.
- No source implementation, build or new runtime proof was performed for
  this plan. Visual acceptance and runtime behavior remain open.
- Stopped only the prior session's owned test run 20261224_211233 through
  the dev-loop; its journal was preserved.
