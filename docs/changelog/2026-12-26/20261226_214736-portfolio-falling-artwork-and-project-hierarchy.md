# Portfolio falling artwork and project hierarchy

# Task
- Session ID: portfolio-motion-20261226
- Owner: portfolio-motion
- Status: implemented locally

# Requested behavior
Make the artwork fall continuously, provide editable motion settings, autoplay RocketGPU, expand MiMITA credits and engineering explanations, organize projects into numbered sections, and simplify the footer.

# Decision record

## Change: Motion and portfolio content
- Problem and observed evidence: The prior artwork only swayed in place. The browser preview reported reduced motion, which stopped video and artwork autoplay.
- Options considered:
  1. Force motion for every visitor. Rejected because visitors need a way to stop continuous animation.
  2. Use configurable CSS animation and a persistent motion toggle. Chosen.
- Why: The browser preference supplies the initial default and the visitor can explicitly enable or disable motion.
- Falsifiable check: With motion on, desktop renders 30 falling ornaments and the RocketGPU video plays when in view. With motion off, artwork is static and automatic video playback stops.
- Rollback: Restore previous portfolio source and CSS, removing the motion settings import and file while preserving unrelated changes.

# Exact implementation changes

## website/src/data/portfolio-motion.js
- Before: No prior file.
- After: Editable count, fall duration, speed range, size range, drift, rotation and opacity settings.

## website/src/pages/Portfolio.jsx
- Before: Artwork swayed in place and the contact section linked GitHub and history.
- After: Continuous falling artwork, a motion toggle, shared video playback, expanded credits, numbered projects and a simple footer.

## website/src/styles/portfolio.css
- Before: `animation: portfolio-drift var(--duration) ease-in-out var(--delay) infinite alternate;`
- After: Linear falling and rotation animations, static paused styling and crisp red borders.

## website/src/pages/PortfolioHistory.jsx
- Before: Route navigation could retain the previous scroll position.
- After: History scrolls to the top on mount.

# Validation
- Focused ESLint and Vite build passed.
- Browser preview confirmed 30 ornaments and the falling animation with motion enabled.
- RocketGPU video advanced to 3.3 seconds while in view.
- History navigation reached the history route.
- The preview browser initially requested reduced motion. Motion can be enabled with the header toggle.
- Physical mobile performance and public deployment remain unverified.

