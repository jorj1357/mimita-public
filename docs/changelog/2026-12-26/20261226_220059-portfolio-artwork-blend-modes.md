# Portfolio artwork blend modes

# Task
- Session ID: portfolio-blend-20261226
- Owner: portfolio-blend
- Status: implemented locally

# Decision record

## Change: Size and contrast
- Problem: The ornaments needed to overlap and the user wanted to test full-page color inversion.
- Options considered:
  1. Render a second copy of the page. Rejected because it duplicates interactive content.
  2. Use CSS difference blending with a mode toggle. Chosen.
- Why: CSS blends the transparent artwork directly with its backdrop and preserves interaction.
- Falsifiable check: Mode 1 keeps artwork behind content. Mode 2 uses difference blending above content and the same button restores Mode 1.
- Rollback: Restore the previous size settings and remove the mode toggle and overlay rules.

# Exact implementation changes

## website/src/data/portfolio-motion.js
- Before: `sizeMin: 0.5`, `sizeMax: 1.5`.
- After: `sizeMin: 1.5`, `sizeMax: 6`.

## website/src/pages/Portfolio.jsx
- Before: No blend mode toggle.
- After: Mode 1 / Mode 2 button and overlay class.

## website/src/styles/portfolio.css
- Before: Artwork used normal compositing.
- After: Difference blending between ornaments and optional full-page difference blending.

# Validation
- Focused ESLint and Vite build passed.
- Browser preview displayed Mode 2 over the title and gameplay video with 30 ornaments.
- Browser computed the overlay blend mode as difference.
- Mode 2 can reduce text readability while artwork crosses it.
