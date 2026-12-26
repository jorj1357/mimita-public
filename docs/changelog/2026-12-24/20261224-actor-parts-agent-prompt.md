# Actor parts agent prompt

- Issue: issue-d5ecfe5fe7ec
- Rule: R-MAP-EDITOR-AUTHORED-ACTOR-01

## Decision record

Problem: the earlier plan left arbitrary actor part counts open. The user
confirmed that actors must support any number of parts in ctx-3c330259b08f.

Options: fixed six-part actors simplify initial binding but exclude custom
creatures. Arbitrary named parts with optional humanoid shortcuts preserve the
requested scope. Verify an actor with more than six nested parts survives
selection, transforms, save/reopen and animation.

## Changes

- docs/specs/entity-editor/entity-editor.md:2476,2482–2492
  Before: "mapping policy, pivot generation for merged meshes, arbitrary-part hierarchy and"
  After: "mapping policy, pivot generation for merged meshes, hierarchy presentation and"
  Added: "The user confirmed actors support any number of parts. Six humanoid roles are"
  with the accompanying decision and acceptance criteria.
- Issue discussion issue-d5ecfe5fe7ec now contains the implementation prompt.

## Evidence and limits

Documentation and handoff only. No source code, build or runtime behavior changed.
