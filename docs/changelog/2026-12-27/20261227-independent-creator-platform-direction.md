# Independent creator-platform direction

# Task
- Session ID: session-platform-roadmap-20261227
- Owner: codex-platform-roadmap
- Status: design direction recorded
- Context: ctx-79c5aab7e59b, issue-35736d408bd4

# Decision record

## Independent-first planning
- Problem and observed evidence: The user wants creative freedom and optional creator income, while avoiding unnecessary centralization.
- Options considered: A mandatory Steam launch was rejected because the product and distribution decision are still open. The chosen option is independent development first with Steam later.
- Why this option: It preserves the existing local creator workflows and allows a staged review of payouts.
- Falsifiable check: The specifications retain local export and identify paid credits, payouts and Steam as future decisions.
- Rollback: Revise the direction with the owner before implementing a storefront.

# Evidence and limits
- Documentation only. No game mode, payment, Discord integration or release was implemented in this pass.
- Existing Creator Studio, distribution and real-world-value specifications remain authoritative for their respective scopes.

# Changed files

## File: `docs/specs/monetization/monetization.md`

Before, no text after line 450.

After, lines 451–468
````text


## Independent creator platform direction — 2026-12-27

Decision: Keep MiMITA independent first and consider Steam later. Explore optional
cosmetics, server hosting and creator payouts as potential revenue paths.
The owner mentioned a personal goal of USD 20,000 per month, after the
platform can cover its own costs. This is a planning goal, not a revenue forecast.

The user proposed buying gold and using it to buy another creator's hat.
The exchange rate, fee allocation, redemption rights and payout model remain
open. Compare direct fiat checkout with prepaid credits and an explicitly
funded creator earnings balance. Do not promise a cash redemption rate or
enable transfers or payouts until payment-provider, legal, tax, refund and
fraud requirements have been reviewed. Preserve local creation and independent
hosting where possible. Existing real-world-value proposal gates still apply.

Context: ctx-79c5aab7e59b, issue-35736d408bd4.
````

## File: `docs/specs/creator-tools/creator-studio.md`

Before, no text after line 508.

After, lines 509–521
````text


### 2026-12-27 — Independent creator-platform direction

Decision: Continue toward Luau-authored game modes such as Zombie, Tower and
TDM, alongside the integrated map, audio and video workspaces. Keep Steam
as a later distribution option. Explore local clipping and optional publishing,
and opt-in Discord notices for MiMITA uploads and streams. Reuse the focused
editor, distribution and website notification owners. The exact rollout,
automatic upload permissions and notification scopes remain open for review.
Local creation and export must remain usable without a central service.

Context: ctx-79c5aab7e59b, issue-35736d408bd4.
````

