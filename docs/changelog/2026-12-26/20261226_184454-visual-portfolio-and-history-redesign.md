# Visual portfolio and history redesign

# Task

- Session ID: portfolio-redesign-20261226
- Owner: portfolio-redesign
- Date: 2026-12-26
- Status: implemented locally

# Requested behavior

Use the supplied cyber sigilism mockup for a visual portfolio with immediate gameplay, short summaries, expandable details, contact information and a chronological history with footage.

# Decision record

## Change: Visual portfolio and evidence
- Problem and observed evidence: The previous live preview placed gameplay beside text and exposed many navigation controls. The supplied mockup uses red-bordered black panels over grey ornament.
- Options considered:
  1. Keep the existing layout. Rejected because it hides the video beside introductory text and retains unwanted navigation.
  2. Use the reference layout with responsive panels and real HTML video. Chosen.
- Why this option: It matches the supplied visual direction while keeping text selectable and controls accessible.
- Falsifiable check: The portfolio route renders the new title, video, summary panels and history link; history opens and displays footage.
- Rollback: Restore the previous session content for the files listed below, preserving pre-existing edits.

# Specification alignment

Website ownership follows docs/architecture/website/website-architecture.md. The user supplied the visual direction and content in this session.

# Exact implementation changes

## File: website/src/pages/Portfolio.jsx
- Before: `<button type="button" onClick={() => window.print()}>Print résumé</button>` and a split hero.
- After: `<header className="portfolio-header">` with back and history links, followed by title and gameplay video. Project details use native disclosures.

## File: website/src/styles/portfolio.css
- Before: `--background-color: #000;` and `--background-image: url("../assets/backroomswall.png");`
- After: grey background, ornamental SVG, red-bordered black panels and responsive sizing.

## File: website/src/pages/PortfolioHistory.jsx
- Before: `<section className="history-timeline" aria-label="Creative timeline">` without the supplied footage section.
- After: Added a preceding footage section linking the stream and displaying local clips.

## File: website/.gitignore
- Before: `!public/portfolio-rocketgpu.mp4`
- After: Added exceptions for the multiplayer and creator tools videos.

## File: website/public/portfolio-sigil.svg
- Before: No prior file.
- After: Original decorative vector ornament.

## File: website/public/portfolio-multiplayer-20261226.mp4
- Before: No prior file.
- After: Copy of the user-provided multiplayer recording.

## File: website/public/portfolio-creator-tools.mp4
- Before: No prior file.
- After: Browser-compatible conversion of the user-provided creator tools recording.

# Validation

- Vite production build succeeded in .dev/portfolio-preview-build.
- ESLint passed for both changed JSX pages.
- Local browser preview rendered the portfolio and its video controls.
- Human visual acceptance and deployment remain unverified.

# Pre-existing changes

The portfolio page already had uncommitted changes. Other repository changes belong to their respective owners and were preserved.

