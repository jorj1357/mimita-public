# Dashboard button outlines and hover

- Session: codex-dashboard-buttons
- Date: 2026-12-24
- Status: implemented, visual acceptance pending

# Decision record

The dashboard section toggles lacked outlines and the default hover color was dark red. The user requested visible red borders and RGB (40, 40, 40) on hover.

1. A separate style for each button was rejected because duplication would leave multiple owners to maintain.
2. The chosen option uses the existing button helper and theme palette, including for section toggles.

Why this option: one shared helper covers the dashboard buttons and restores the normal theme background on pointer exit.

Falsifiable check: in the default theme, a button has a red outline, its background is #282828 on pointer entry and #000000 on exit. Disabled buttons do not change on hover.

Rollback: reverse the changes to the shared helper, toggle and process selector styling, and the default theme hover color while preserving unrelated edits.

# Specification

R-DASHBOARD-BUTTON-01 in docs/specs/dev-loop/dashboard.md records the decision. The existing theme selection remains available.

# Changes

| File | Change |
|---|---|
| `devscripts/dev_loop/gui.py` | Shared pointer feedback, outlined section toggles and process selectors |
| `config/dev-loop/dashboard-themes.json` | Default hover color #282828 |
| `docs/specs/dev-loop/dashboard.md` | Button behavior contract |

# Validation

Python compilation, JSON parsing and git diff whitespace checks passed. Live visual verification remains pending because Windows UI automation could not initialize. The dashboard must reload its Python code using Restart GUI. No game build is needed.

The specification and behavior review found the section toggle bypassed the shared button helper. Existing unrelated changes in the shared files were preserved.
