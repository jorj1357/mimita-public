# Portfolio video placement

# Task
- Owner: portfolio-video-order
- Status: implemented locally
- Rule: R-PORTFOLIO-VIDEO-02

# Decision record
- Problem: The current hero shows multiplayer footage. The user requested the
  older Dust2 clip at the top and the multiplayer clip under Networking.
- Options considered: A remote embed was rejected because a matching local
  source exists and local playback follows the existing portfolio design.
  The local source was selected by its matching remix filename.
- Why: Local playback preserves the existing controls and works with motion
  preferences. The original video link remains available.
- Falsifiable check: The page has four video elements. The hero uses the Dust2
  source and Networking uses the previous hero source.
- Rollback: Restore GAMEPLAY_VIDEO to the hero and remove the added
  Networking video and new asset references.
- Decision log: docs/specs/website/portfolio-and-local-development.md

# Exact implementation changes
## website/src/pages/Portfolio.jsx
- Lines 9, 131, 200–202, 224–225.
- Before: `src={GAMEPLAY_VIDEO} poster="/portfolio-gameplay-poster.jpg"`.
- After: `src={DUST2_VIDEO} poster="/portfolio-dust2-lucki-poster.jpg"`.
- Added `<SilentVideo motionEnabled={motionEnabled} src={GAMEPLAY_VIDEO} controls`
  after the Networking explanation.

## website/public/portfolio-dust2-lucki.mp4
- Before: No public hero asset for the matching local clip.
- After: 30-second H.264/AAC encode from the local remix-named source.

## website/public/portfolio-dust2-lucki-poster.jpg
- Before: No poster for the new hero.
- After: Frame from the new hero clip.

## docs/specs/website/portfolio-and-local-development.md
- Line 180 onward.
- Before: No R-PORTFOLIO-VIDEO-02 rule.
- After: Added video placement and evidence requirements.

# Validation
- Vite production build passed with the existing chunk-size warning.
- Browser reported four loaded videos with no media errors.
- Networking placement verified after opening the disclosure.
- YouTube metadata was unavailable; the local source was matched by filename.
