# Professional portfolio mode

# Task
- Session ID: portfolio-mode3-20261226
- Owner: portfolio-blend
- Status: implemented locally

# Decision record

## Change: Professional artwork
- Problem: The user wanted a quieter third mode with a textured backdrop and decorated reading panels.
- Options considered:
  1. Change Mode 1 globally. Rejected because the user wants to compare modes.
  2. Add a separate Mode 3 to the existing cycle. Chosen.
- Why: Existing modes remain available for comparison.
- Falsifiable check: Mode 3 renders ten desktop ornaments, with fixed stretched background art, straight falling paths and slow rotation.
- Rollback: Remove the third-mode settings, cycle branch and mode-specific CSS.

# Exact implementation changes

## website/src/data/portfolio-motion.js
- Before: No Mode 3 settings.
- After: Size multipliers 0.15 and 0.2, count divisor 3, shared initial angle and 0.006–0.012 turns per second.

## website/src/pages/Portfolio.jsx
- Before: Mode button cycled between 1 and 2.
- After: Button cycles through 1, 2 and 3.

## website/src/styles/portfolio.css
- Before: Gray base and existing panel styling.
- After: Fixed stretched artwork, darker falling ornaments, brighter red-bordered panels and translucent text textures in Mode 3.

# Validation
- Focused ESLint and Vite build passed.
- Browser preview showed Mode 3 with ten ornaments.
- Visual preview remains open in Mode 3.
- Physical mobile performance remains unverified.
