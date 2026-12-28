# Task

- Owner: crash-summary-deploy
- Issue: issue-99d779b91335
- Status: deployed and verified

# Changes

- Deployed website receiver source 9a468def1f2fad3f3eb7df066b4c95812ebc0a04.
- Added a scoped backend release helper to preserve the existing runtime and avoid unrelated schema changes.
- Helper revision 768cd88133002942adb8ad729fe0f1c643692f13 isolates generated files and uses curl for public readiness.

# Decision record

Problem and evidence. Automatic crash posts were unwanted. The live runtime predates unrelated social and schema changes, and free space was close to the 5 GiB floor.

- A full release was rejected because it would include unrelated changes and require substantial staging space.
- Editing the live application in place was rejected because it would weaken rollback and revision verification.

Chosen option. Stage the exact committed receiver in a new release with immutable files hard-linked and generated JSON detached.

Why this option. It preserves the prior runtime and persistent data while limiting disk usage.

Falsifiable check. Verify the live receiver hash, reject a synthetic crash event without forwarding, check API and public readiness, and retain the previous release.

Decision and scope are recorded in docs/specs/website/website-runtime-separation.md and docs/specs/website/analytics-privacy.md.

# Validation

- Release manifest SHA-256 f1bcc3311cfb6f2277a8a61368b71a40c2eb609aa9de23a0d717a5c4bd398eea.
- Receiver SHA-256 1a0772b3d6eee74afe287a554bf9cbd21efe59d70ab812b4cfb2e9bf4f65ec7e.
- Focused HTTP test passed. Live loopback crash event returned 202 with accepted 0 and rejected 1.
- PM2 mimita-api online, nginx active, PostgreSQL accepting connections. Homepage and readiness returned 200. Invalid sign-in returned 401.
- Free space after activation was 5377380352 bytes, above the 5 GiB floor.
- Full npm test failed on unrelated tests, including the existing username normalization assertion. The focused receiver test passed.
- Previous release ebcdf102ee0022e67db710f96a73d4919ad3ff9d remains available for rollback.
