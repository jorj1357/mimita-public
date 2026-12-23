# Simplify portfolio typography

# Decision record

- Problem and evidence. The user requested plain Times New Roman and easy visual editing. The stylesheet used a Courier heading override, shadows and decorative borders.
- Options considered
  1. Override only headings, rejected because shadows and borders would remain.
  2. Consolidate editable CSS settings and remove decoration, chosen.
- Why this option: The user can edit one set of CSS variables and see Vite refresh.
- Falsifiable check: The production build succeeds and portfolio text uses the Times New Roman family without decorative shadows.
- Rollback: Restore the previous portfolio stylesheet.

# Changes

| File | Change |
|---|---|
| `website/src/styles/portfolio.css` | Editable visual settings, plain typography and unadorned controls |
| `docs/specs/website/portfolio-and-local-development.md` | Record the visual decision |

# Evidence

- Production build and git diff checks passed.
- Native keyboard focus indicators remain available.
- Browser appearance was not manually reviewed.
