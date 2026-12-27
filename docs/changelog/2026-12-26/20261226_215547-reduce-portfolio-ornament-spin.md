# Reduce portfolio ornament spin

# Task
- Session ID: portfolio-spin-20261226
- Owner: portfolio-spin
- Status: implemented locally

# Decision record

## Change: Ornament rotation range
- Problem: Some background ornaments spin too quickly while others appear stationary.
- Options considered:
  1. Keep the previous range. Rejected because it permits up to three turns per second.
  2. Double the minimum and multiply the maximum by 0.02. Chosen.
- Why: The requested range keeps every ornament rotating with a substantially lower maximum speed.
- Falsifiable check: Generated rates remain between 0.002 and 0.06 turns per second.
- Rollback: Restore the previous rotation calculation and settings.

# Exact implementation changes

## website/src/data/portfolio-motion.js
- Before: `maxTurnsPerSecond: 3` and `rotationBias: 8`.
- After: `minTurnsPerSecond: 0.002`, `maxTurnsPerSecond: 0.06` and `rotationBias: 1`.
- Rotation now interpolates between the minimum and maximum.

# Validation
- ESLint passed.
- Browser preview showed 30 ornaments, the spin animation and Motion on.
- The browser preview remains open for visual review.
