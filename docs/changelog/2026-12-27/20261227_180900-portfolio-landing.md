# Portfolio landing

## Decision record

- Problem: The portfolio opens in Mode 1, links to history twice and contains
  letterboxed hero video. The user requested a single-page opening.
- Option 1: Crop the video with object-fit: cover. Rejected because it removes
  the sides of the gameplay footage.
- Option 2: Stretch the existing video into a square and fit the opening to
  the mobile viewport. Chosen to retain all footage and match the request.
- Check: Fresh page has Mode 4, zero history links, a square video with
  object-fit fill, and its caption fits in the mobile viewport.
- Rollback: Restore the previous mode initializer and links, remove the
  landing wrapper and the CSS and specification additions.
- Decision log: docs/specs/website/portfolio-and-local-development.md,
  R-PORTFOLIO-LANDING-05.

## Exact changes

### website/src/pages/Portfolio.jsx

- Line 153 before `const [mode, setMode] = useState(1)` after
  `const [mode, setMode] = useState(4)`.
- Lines 183 and 204, no prior text. Added `<div className="portfolio-landing">`
  and `</div>` around the opening.
- Removed the former line 192 `<Link to="/jorj1357/history">History ↗</Link>`.
- Removed the former line 276 `<p><Link to="/jorj1357/history" onClick={() => window.scrollTo(0, 0)}>Explore the history and evidence →</Link></p>`.

### website/src/styles/portfolio.css

- Lines 462–488, no prior text. Added the following.

```css

/* R-PORTFOLIO-LANDING-05. Fill the square hero and fit the mobile opening. */
.portfolioPage .portfolio-feature video {
  width: 100%;
  height: auto;
  max-height: none;
  aspect-ratio: 1;
  object-fit: fill;
}
@media (max-width: 600px) {
  .portfolio-landing {
    min-height: calc(100svh - 6px);
    display: flex;
    flex-direction: column;
    justify-content: center;
  }
  .portfolioPage .portfolio-feature {
    width: min(100%, max(160px, calc(100svh - 210px)));
    align-self: center;
    margin-bottom: 0;
  }
  .portfolioPage .portfolio-feature figcaption {
    font-size: 13px;
    line-height: 1.25;
    padding: 5px 8px;
  }
}
```

### docs/specs/website/portfolio-and-local-development.md

- Lines 201–225, no prior text. Added the following.

```markdown

## Single-page portfolio landing

### Rule R-PORTFOLIO-LANDING-05

Open the portfolio in Mode 4. Keep history available by its existing route for
later work, and remove links to history from the portfolio. Fill the square
hero video frame by stretching the footage. On mobile, fit the navigation,
title, video and caption in the first viewport without scrolling to see them.
The remaining portfolio sections stay on the same page below the opening.

Evidence contract

- Good: a fresh visit shows Mode 4, no history links on the portfolio, and a
  filled square video with the opening visible at mobile viewport sizes.
- Bad: a history link remains, the hero letterboxes, or the opening requires
  scrolling on a typical mobile viewport.
- Check rendered layout at narrow and desktop widths and run the frontend build.

### Decision log

- 2026-12-27, user request, R-PORTFOLIO-LANDING-05. Make Mode 4 the default
  and defer history navigation. Stretch the hero to fill its square frame,
  keeping the opening within the mobile viewport. Preserve the remaining
  content on the portfolio page and retain the history route for later.
```

## Validation

- Vite production build and focused ESLint passed.
- Edge browser at 390×844 and 320×568 showed Mode 4, zero history links,
  square video and the caption within the viewport. Video readyState was 4.
- Desktop browser checks at 768×1024 and 1440×900 also passed.
- Full website tests failed in unrelated database and payment tests.
- Live deployment remains blocked. The VPS uses the legacy checkout and
  the documented release preflight rejects database migrations 009 and 010.
  No production files or services were changed. Issue issue-260667351e04
  records the release blocker.
