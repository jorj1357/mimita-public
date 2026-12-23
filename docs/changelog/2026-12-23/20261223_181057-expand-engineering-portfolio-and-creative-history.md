# Expand engineering portfolio and creative history

# Decision record

- Problem and evidence. The portfolio needed the user's detailed role, project and history content, with measured evidence.
- Options considered
  1. Put the whole history on the homepage, rejected because it obscures the 15-second engineering pitch.
  2. Link a separate timeline from the homepage, chosen.
- Why this option: The technical pitch stays quick while interested readers can explore the creative history.
- Falsifiable check: The build includes both routes, skill controls, project details and dated evidence.
- Rollback: Restore the portfolio, stylesheet and route, and remove the history page.

# Changes

| File | Change |
|---|---|
| `website/src/pages/Portfolio.jsx` | Skills, projects, evidence and working style |
| `website/src/pages/PortfolioHistory.jsx` | Approximate timeline and linked metric snapshots |
| `website/src/styles/portfolio.css` | Responsive retro layout and charts |
| `website/src/main.jsx` | History route |
| `docs/specs/website/portfolio-and-local-development.md` | Design decisions |

# Evidence

- Production build and focused ESLint passed.
- Engineering measurements come from documented historical runs. The foot diagnostics changed between runs.
- Music numbers are indexed or third-party snapshots checked Dec 23, 2026 and may lag.
- Gameplay remains a replaceable placeholder. The 15-second reading target and visual acceptance remain unmeasured.
- Personal relationship details and unverified gaming ranks were left out of the public timeline.
