# Rocket League recovery plan draft

**Date:** 2026-12-02
**Issue:** `issue-e5a086b0a441`
**User context:** `ctx-182fb433a5a0` (persistent agent plan); `ctx-bdd201dc32c1` (visible window/controller review request)

## Work completed

- Added `docs/specs/vehicles/rocket-league-recovery-plan.md` as a DRAFT, review-gated entrypoint for agents. It explains the reported symptoms, distinguishes current user reports from last-known pinned runtime evidence, requires visible creator/controller reproduction, prescribes one behavior and one hypothesis per pass, and directs fixes to the shared owner where evidence supports it.
- Kept `docs/specs/vehicles/rocketsim-parity.md` as the sole authority for detailed handling values and physics evidence. The new playbook links the mode, collision, performance, networking, runtime validation, and dev-loop owners.
- Added a Router entry so an agent receiving the problem can start with the recovery plan path.
- Linked the user context to `issue-e5a086b0a441` and added an issue discussion proposal.

## Findings and limits

- `evidence-watch list --json` found no MiMITA process on 2026-12-02, so no live runtime was inspected or controlled.
- The latest cited direct RL collision evidence remains the 2026-11-30 gen918 wall-drive run: cycles completed, but the server journal recorded chassis penetration in high-speed and low-speed corner cases. The run did not include human acceptance.
- The behavior order, initial visible test setup, and reconciliation of older contradictory parity proposals remain open in the DRAFT for creator review.
- Documentation review: referenced Markdown links resolve and the focused `git diff --check` is clean. No build, test, code change, or gameplay proof was performed.
