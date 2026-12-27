# Static portfolio panel artwork

# Task
- Owner: portfolio-mode4
- Status: implemented locally
- Rule: R-PORTFOLIO-ART-04

# Decision record
- Problem: Mode 3 repeats the same artwork on every reading panel.
- Options considered: Repeating a CSS background was rejected because it gives
  panels the same artwork. Per-panel random parameters were chosen for variety.
- Why: Two fixed layers allow independent placement and rotation without animation.
- Falsifiable check: Mode 4 panels each have two distinct assets, with widths
  between 35% and 105%, and the header and footer are decorated.
- Rollback: Remove the Mode 4 hook and styles and restore the three-mode cycle.
- Decision log: docs/specs/website/portfolio-and-local-development.md

# Exact implementation changes
## website/src/pages/Portfolio.jsx
- Lines 10–52 and 150–188.
- Before: `current % 3 + 1`.
- After: `current % 4 + 1` and a static two-layer panel artwork hook.

## website/src/styles/portfolio.css
- Lines 426–465.
- Before: Mode 3 used `url("/portfolio-ornaments/ornament-3.webp")` on reading panels.
- After: Mode 4 uses two independently positioned layers with `opacity: .32`.

## docs/specs/website/portfolio-and-local-development.md
- Line 146 onward.
- Before: No Mode 4 rule.
- After: Added R-PORTFOLIO-ART-04 and its decision and evidence contract.

# Validation
- Vite production build passed with the existing chunk-size warning.
- Browser preview showed the header and footer artwork.
- Browser inspection found 38 panels, two distinct assets per panel and
  21 distinct asset pairs. Placement, size and rotation vary per panel.
- Physical mobile appearance remains unverified.
