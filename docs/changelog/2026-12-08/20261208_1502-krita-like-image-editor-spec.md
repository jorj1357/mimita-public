// 2026-12-08 15:02 UTC
# Draft Krita-like image editor specification

## Task

- Session: `session-b7ee7d563634`
- Owner: `image-editor-spec`
- Issue: `issue-2fdc23e19756`
- Status: Draft delivered for review; no implementation authorized.
- Summary: Added the desired behavior contract for a standalone, Krita-like raster editor and a reusable paint surface. Defined how model/texture editing can reuse the same image document while retaining UV/model ownership, and routed image-editor work to the new spec.

## Direct evidence

- Existing model/texture spec owns image texture import, material assignment, UV transforms, model preview, and 3D texture painting: `docs/specs/creators/model-and-texture-editor.md`.
- Existing materials spec owns material identity and explicitly excludes per-texel painting: `docs/specs/creators/materials-and-surface-sounds.md`.
- Existing image-related source owners include host image decode, avatar editor image, world texture storage, and map texture management. No complete layered raster document/paint owner was identified in the focused search; see the new spec's reuse map.
- New spec is explicitly DRAFT, includes proposed evidence events, accuracy measures, ownership rules, failure behavior, open decisions, and phased migration. No source code, runtime, or visual behavior was changed or verified.

## Decision record

- Problem: MiMITA has a model-and-texture authoring target for UVs and model texture painting, but no standalone image editor contract or shared paint-surface ownership.
- Options considered:
  - Put all pixels, brushes, UVs, and materials under one model editor. Rejected because ordinary 2D artwork has no model and material identity already has a separate owner.
  - Add a separate Krita-like editor with its own texture-only painting path. Rejected because it would duplicate document state and paint behavior.
  - Define one raster document and reusable paint surface, with the model editor providing UV projection context and materials retaining material identity. Chosen because it supports direct 2D art and model texturing through one pixel/document owner.
- Chosen option: create `docs/specs/creators/image-editor.md` as a draft and add a route in `docs/ROUTER.md`; leave companion specs unchanged pending their owners' review.
- Falsifiable check: open one model texture in 2D and 3D views, paint once in each, and confirm both views resolve one document id/revision and corresponding texels while UV coordinates and material identity remain unchanged.
- Durable decision: `docs/specs/creators/image-editor.md`, Decision log, 2026-12-08; context `ctx-4356cb690a3b`; issue `issue-2fdc23e19756`.

## Validation and limits

- Reviewed the routed documentation/spec-first guidance, existing model/texture and material specs, Creator Studio reuse map, image-related source paths, and universal date/path standard.
- No build or gameplay test was run because this change only adds a draft specification and a documentation route.
- Blender interchange formats, color management, image limits, collaboration semantics, exact UV seam/overlap policy, and measured performance targets remain open decisions in the draft.
