# Rocket League controls and handling clarification

**Date:** 2026-12-02
**Issue:** `issue-e5a086b0a441`
**User report:** appended verbatim to the issue; this decision summary is linked to the same issue.

## Work completed

- Compared the new requirements with `docs/specs/vehicles/rocketsim-parity.md` and the device-normalized input contract in `docs/specs/vehicles/vehicles.md`.
- Added the requested PlayStation controller bindings and device-independent semantic command requirement to the active parity contract.
- Added the user's variable jump-height, four-wheel air-jump eligibility, no-visible-jitter, sustained boost transition, and two-wheel/no-side-rest expectations to the active contract and decision log.
- Kept unconfirmed details open: which surface classes refresh an air jump; exact throttle/steering inputs for the continuous-boost route; and the evidenced shared contact mechanism for wall support. No numeric physics limits were inferred.

## Evidence and limits

- `evidence-watch list --json` returned no live game processes; there was no runtime to inspect or operate.
- Documentation-only changes. No source edits, build, automated tests, or gameplay proof.
- Focused `git diff --check` passed. Human driving is still required to establish feel and verify behavior; no runtime behavior is claimed as proven.
