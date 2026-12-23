# Center portfolio and add wall background

# Decision record

- Problem and evidence. The user requested centered text, the wall texture at 50% brightness and a choppy game-like visual.
- Options considered
  1. Dim the whole page, rejected because it would also dim text.
  2. Dim a separate background layer, chosen.
- Why this option: Text stays readable while the requested image remains visible.
- Falsifiable check: The build contains the wall image and the background layer uses brightness(0.5).
- Rollback: Restore the portfolio stylesheet and remove the added preview and image.

# Changes

| File | Change |
|---|---|
| `website/src/styles/portfolio.css` | Center text and add dimmed background and stepped animation |
| `website/src/pages/Portfolio.jsx` | Add a pausable jump illustration |
| `website/src/assets/backroomswall.png` | Copy requested texture for website builds |

# Evidence

- Production build passed and emitted the background PNG.
- Portfolio ESLint and git diff checks passed.
- Visual review and reading-speed measurement remain unverified.
