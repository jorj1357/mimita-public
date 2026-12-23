# Simplify Tyler Ali portfolio and add portable website launcher

- Session work-b4451a700c0a, portfolio-web, 2026-12-23 UTC
- Scope website frontend, local launcher, task configuration and documentation

# Decision record

## Portfolio and launcher

- Problem and observed evidence. The portfolio used elaborate panels and the
  user supplied a plain serif reference. The batch launcher only supported
  Windows, and the random-game footer appeared on every route.
- Options considered
  1. Keep the panel design, rejected because it conflicts with the reference.
  2. Keep the batch-only launcher, rejected because it requires Windows.
  3. Use plain typography and a Python launcher, chosen.
- Why this option: It follows the visual reference and reuses the existing Vite
  and SSH workflow across platforms.
- Falsifiable check: The portfolio builds with the simple styles and the
  launcher serves the local page without a tunnel.
- Rollback: Restore the previous portfolio, stylesheet and launcher integration.

# Specification

See docs/specs/website/portfolio-and-local-development.md.

# Changes

| File | Change |
|---|---|
| `website/src/pages/Portfolio.jsx` | Plain portfolio and sound preview |
| `website/src/styles/portfolio.css` | Serif typography and simple colors |
| `website/src/pages/Socials-jorj.jsx` | Portfolio link |
| `website/src/pages/Home.jsx` | Homepage-only game link |
| `website/index.html` | Preserve verification link in hidden HTML |
| `website/src/components/RandomWebGameLink.jsx` | Reusable link |
| `website/src/styles/random-web-game.css` | Link styling |
| `website/run-dev.py` | Portable launcher |
| `website/.vscode/tasks.json` | One-button task |
| `.gitignore` | Allow the website task |
| `website/README.md` | Startup instructions |

- Simplified the portfolio and retained sound previews and expandable details.
- Added the artist-to-portfolio link and homepage-only random-game component.
- Added a Python launcher, VS Code task, README instructions and a scoped
  ignore exception for the task.

# Evidence

- `npm run build` passed.
- The Python launcher served Vite on port 5187 with `--no-tunnel`.
- Python compilation and launcher help passed.
- The full website test suite failed in database and payment-related tests in
  this environment. Those services and tests were unchanged.
- Browser preview connection failed, so visual acceptance remains unverified.
- No production deployment was performed.
