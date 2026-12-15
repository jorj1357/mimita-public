# Portfolio local review, identity label fix, and deployment blocker

# Task

- Task ID: work-portfolio-wake-6467423cfd09
- Owner: mobile-controls-toggle
- Summary: Verified the existing `/jorj1357/portfolio` page locally at desktop and narrow widths, removed an unverified real-name footer label, and documented why production deployment is blocked on migration approval.
- Status: Local source/visual verification passed; production deployment blocked pending human decision on website release backlog / migration 009.
- Date, time, timezone: 2026-12-15T01:10:00Z
- Branch: current shared checkout branch

# Requested behavior

High-priority context `ctx-df534e089dd9` on issue `issue-26f37e25bb69` (1 distinct linked user message for this requirement): "can u help make mimita.fun/jorj1357/portfolio ... i want black bg just continue same look of the website as it is right now".

# Decision record

- Problem and observed evidence:
  1. The route source already existed from the earlier `portfolio-draft` attempt and was committed in `93fe722d`.
  2. Local Vite build passed and `/jorj1357/portfolio` rendered directly with no console errors, black body background, MingLiU font, seven sections, working anchors/tabs/contact links, and no horizontal overflow at 1000 px and in a 390 px frame.
  3. The footer contained `TYLER "JORJ1357" ALI`, an identity claim with no supporting repository or GitHub profile evidence (GitHub public name is `jorj1357`).
  4. Production `mimita.fun/jorj1357/portfolio` still serves the Sep 7 build (`index-Bup-rt37.js`); VPS git HEAD is `f94b5636`, live nginx root is `/root/mimita-site/website/dist`, and the live bundle lacks `portfolioPage`/`Selected work`.
  5. `python -m deploy.website_release validate --from f94b5636... --to HEAD` fails: `database migration requires separate human approval: website/server/migrations/009_social_features.sql`.
- Options considered:
  1. Deploy HEAD end to end - rejected for this activation because the release crosses the excluded database migration boundary and requires separate human approval.
  2. Hand-copy only portfolio files into the live dist or invent a standalone static page - rejected as an ad-hoc production edit outside the documented SHA-bound release path and a duplicate source owner.
  3. Keep the unverified name label - rejected because the spec forbids unsupported claims.
  4. Replace the footer label with `JORJ1357`, record the deployment blocker, and request a human release decision - chosen.
- Why this option: preserves the single source of truth, avoids unsupported claims and production drift, and keeps the build/live boundary explicit.
- Falsifiable check: local Vite build succeeds; browser route has no console errors, no `TYLER` text, black background, all section links resolve; `website_release.py validate` still returns the migration approval error until a human decides the release path.
- Rollback: revert the edited footer label/spec text; no production files were changed.

# Exact implementation changes

- `website/src/pages/Portfolio.jsx`: footer label changed from `TYLER "JORJ1357" ALI` to `JORJ1357`.
- `docs/specs/portfolio/hiring-portfolio.md`: updated author wording, status, and local review/deployment blocker history.
- `docs/changelog/2026-12-15/20261215_0110-portfolio-local-verification-and-deploy-blocker.md`: this record.

# Changed files and reverse steps

| File | Before | After | Why | Reverse |
|---|---|---|---|---|
| `website/src/pages/Portfolio.jsx` | unverified real name in footer | `JORJ1357` | avoid unsupported identity claim | revert |
| `docs/specs/portfolio/hiring-portfolio.md` | author name/status without review note | neutral author wording + local review and deploy blocker note | keep spec current | revert |
| `docs/changelog/2026-12-15/20261215_0110-portfolio-local-verification-and-deploy-blocker.md` | absent | decision/evidence record | session changelog | delete |

# Validation

- Source/visual: `cd website; npm run build` passed (Vite 8.0.13, 412 modules, built in ~0.7-2.4 s). In-app browser at `http://localhost:5179/jorj1357/portfolio`: direct route loaded, 0 console errors, H1 "I make complex systems playable.", body background `rgb(0, 0, 0)`, font MingLiU, all 4 nav anchors resolve, all 4 workflow tabs switch stages, mobile iframe 386 px inner width with no horizontal overflow, footer now `JORJ1357`.
- Deployment: read-only VPS checks confirmed stale Sep 7 live build; `website_release.py validate` rejected `f94b5636..HEAD` for migration `009_social_features.sql`; no production writes performed.
- Open unknowns: live Postgres migration table state was not queried; full production drift beyond read-only nginx/PM2/dist/git checks is unaudited.
