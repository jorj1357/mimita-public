# issue-09b0becec846: GUI layout overlap and action regression coverage

## Human report (verbatim, immutable)

> User follow-up on environment, scrolling, overlapping text, regression tests and .mproj file explorer


## User context

### 2026-12-20T16:02:59.049Z — codex-creator-ux

<!-- user-context:ctx-ce4f4b24b8fe -->
Context: `ctx-ce4f4b24b8fe`
Source reference: `codex-creator-ux-20261220-1`

> can u add or update etc  an issue about text overlap and we need like a simple automatic method to  etiher catch it and fix it and not have text overlap like , render the text and check if boxes are touching and if too close or toelrance not good then flag it as warning or a preview render of whtever wer are making
> 
> and UV things need sliders
> need more sliders, more intuitive things i want to focus on  the creator things  having intuitiveness minmial effort required to  make things and understand things
> reuse presets, auto flag inefficient methods like dont clone this thing 100 times just  do it 1 time etc

## Agent suggestion

### 2026-12-20T16:04:22.687Z — codex-creator-ux

Proposal — automatic text layout checks for creator previews (ctx-ce4f4b24b8fe).
Use the actual font metrics and final laid-out text bounds in screen space. Check unrelated text rectangles for intersection, insufficient configurable padding, clipping and overflow at the target resolution and UI scale. Exclude intentional overlays or parent/child containment where appropriate. Show a warning with the affected element IDs, bounds, measured gap and a preview highlight. Offer a reversible suggested spacing/wrapping fix where safe, with a preview before applying. Never silently move intentional layouts.
Acceptance: preview a deliberately overlapping pair, a near-touching pair and a correctly spaced pair at multiple resolutions including 1024x768 and high UI scale. Warnings appear only for the first two under the configured tolerance; apply and undo a suggested fix and verify the rendered result and saved layout. Record owner-level diagnostics and visual evidence. Reuse shared GUI layout and font measurement owners. The earlier panel-specific fix remains unverified visually.
