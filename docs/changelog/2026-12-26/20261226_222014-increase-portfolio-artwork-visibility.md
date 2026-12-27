# Increase portfolio artwork visibility

# Task
- Session ID: portfolio-brightness-20261226
- Status: implemented locally

# Decision record
- Problem: Mode 3 artwork was barely visible in dark reading panels in the supplied screenshot.
- Options considered: Raising the existing black artwork opacity was rejected because it remains dark against the panel. Switching to the white line artwork with a lighter overlay was chosen.
- Why: The white lines remain visible while the left side stays dark for reading.
- Falsifiable check: In Mode 3, the header artwork should be clearly visible and the text should remain readable.
- Rollback: Restore the previous Mode 3 artwork and overlay declarations.

# Exact implementation changes
## website/src/styles/portfolio.css
- Lines 404–407 and 417–422.
- Before: body panels used `url("/portfolio-ornaments/ornament-0.webp")`.
- After: body panels use `url("/portfolio-ornaments/ornament-3.webp")` with `linear-gradient(90deg, rgba(12,12,12,.88) 10%, rgba(12,12,12,.28) 85%)`.
- Header overlay now uses `linear-gradient(90deg, rgba(5,5,5,.9) 25%, rgba(5,5,5,.12) 85%)` and artwork size `auto, auto 180%`.

# Validation
- Vite production build passed.
- Browser screenshot confirmed visible white artwork in the Mode 3 header.
- Physical mobile appearance was not checked.
