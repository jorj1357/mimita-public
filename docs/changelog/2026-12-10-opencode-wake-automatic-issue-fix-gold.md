# Changelog: OpenCode wake gold reference

## Decision record

- **Problem and evidence:** The user described a wake-triggered agent investigating an unexplained Rocket League blood effect and asked to preserve the experience as a gold reference, with the direct quote first. Existing issue `issue-d1f8fbc9e984` documents runtime evidence that damage to a seated driver caused the blood feedback and shows coordinated fix/proof work in progress.
- **Options considered:** Add the lesson only to chat, which would not be durable; edit the incident issue with a broad workflow redesign, which would mix the incident record with reusable guidance; or add a focused gold reference. The first two options were rejected because they lose durable discoverability or blur incident evidence and general lessons.
- **Chosen option:** Add `docs/gold/2026-12-10-opencode-wake-automatic-issue-fix-gold.md`, putting the user's direct quote first, then direct evidence, inference, learning, and evidence gaps.
- **Why chosen:** It preserves the success pattern while clearly distinguishing the user's Task Manager/OpenCode observations from facts verified in repository records. It does not claim final runtime proof or attribute the reported PC slowdown to the blood issue.
- **Falsifiable check:** Confirm the document begins with the direct quote, cites the active incident, separates verified evidence from inference, and does not state that the fix is proven. Documentation review should find no broken local reference.

## Files

- Added `docs/gold/2026-12-10-opencode-wake-automatic-issue-fix-gold.md`.
