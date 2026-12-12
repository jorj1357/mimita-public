# RocketGPU Recording Acquisition Investigation

# Task

- Task ID: work-3fe007e5e20a
- Session ID: work-3fe007e5e20a
- Owner: rocketgpu-recording-inspect
- Focus: Obtain and inspect actual RocketGPU full-state recording data
- Summary: Compared shell, GitHub connector, and browser download routes; identified a focused v3+v5 data set and its release checksums; actual binary transfer remains blocked.
- Status: Partial acquisition investigation; no recording file or tick values obtained
- Date, time, timezone: 2026-12-10 UTC
- Branch: codex/creative-studio
- Base commit: repository status cannot be enumerated because `external/libjuice` submodule metadata access is denied
- Final commit: not committed

# Requested behavior

- Obtain and decode actual RocketGPU recording data, identify rear-wheel-first and front-wheel-first landings, and measure contact/settling. Diagnose shell `gh`/API/release/network failure. Defer dev-loop and MiMITA scenario fixes until reference measurements exist.

# Decision record

## Change: Record the acquisition result and exact minimum candidate assets

- Problem and observed evidence (run/issue link): shell `getaddrinfo` failed for GitHub, release/CDN hosts, and unrelated external domains. `gh` failed connecting to api.github.com; `curl` could not resolve github.com. GitHub connected read API successfully returned public release metadata and text files, but explicitly does not transfer binary files. In-app browser showed the official v3 page and 838 MB asset, but no local file path was returned within its download timeout. Firefox app access timed out at the approval handoff.
- Options considered:
  1. Treat this as a `gh`-only failure or keep retrying GitHub API - rejected because independent shell DNS tests fail across unrelated domains while connected GitHub API text reads succeed.
  2. Require all simulators to be built before decoding - rejected because the official `.npz` recordings can be inspected with Python and they contain truth/API data independently of simulator execution.
  3. Stage v3 plus v5 first, then add v4 only if needed - chosen because v3 contains trajectory/full-state files and v5 is a 54,786,048-byte update for nine API contact datasets, compared with the 827,474,944-byte v4 add-on.
- Why this option: It provides a focused first data batch while retaining game wheel-contact flags and paired trajectories. It avoids pulling all v4 data before knowing whether the nine candidate recordings contain both landing orders.
- Falsifiable check (event or metric that proves it worked): When transferred, verify archive SHA-256 against official asset digests, verify extracted `data/*.npz` hashes against `data.sha256`, decode candidate `.npz` files, and emit per-tick contact/state rows. Do not report a landing measurement until these checks and actual values exist.
- Rollback: Remove the audit addendum and this changelog; no source/runtime behavior changed.

# Specification alignment

- Current specification paths: `docs/specs/vehicles/rocketsim-parity.md`; `docs/specs/vehicles/rocket-league-recovery-plan.md`.
- Exact requirements: use identical recorded initial state/inputs, compare tick-by-tick, avoid reference-state correction during continuous prediction, and separate reference evidence from MiMITA proof.
- Why the change follows the specification: no implementation or comparison claim was made without recording data.
- Conflicts or decisions: Data transfer is blocked by this shell's DNS/network isolation and binary connector limitation; requested physics experiment is pending the actual assets.

# Exact implementation changes

## File: `docs/audits/2026-12-04-to-10-scientific-development-process-audit.md`

- Lines/functions/headings: Added “Follow-up: official recording acquisition route”.
- Old content or behavior: Previous audit noted data/runtime absence without identifying the independent shell DNS failure or smaller release chain.
- New content or behavior: Records tested routes, exact failure layer evidence, official v3/v4/v5 asset sizes and hashes, and a v3+v5 candidate subset with remaining limitations.
- Reason: Preserve what this acquisition attempt established without claiming any decoded values.
- Why unrelated behavior is preserved: Documentation only.

# Changed files and reverse steps

| File | Before | After | Why | Reverse |
|---|---|---|---|---|
| `docs/audits/2026-12-04-to-10-scientific-development-process-audit.md` | Earlier audit findings only | Acquisition route addendum | Record concrete download diagnosis and asset choice | Remove addendum |
| `docs/changelog/2026-12-10/rocketgpu-recording-acquisition.md` | absent | This session record | Required work record | Remove file |

# Contract / ABI changes

- Contract: none
- Version bump: none
- Compatibility: unchanged
- Reverse: not applicable

# State / schema changes

- Domain: none
- Old schema: unchanged
- New schema: unchanged
- Migration: none
- Reverse: not applicable

# Diagnostics

- Owner/category: Shell DNS, GitHub connected read API, browser download
- Input: GitHub releases API, GitHub contents API, official v3 release page and asset link; direct `gh`, `curl`, and Python DNS requests
- Decision: Shell DNS is unavailable in this environment; GitHub read connector can fetch text metadata but rejects binary payloads; browser route did not yield a path
- Output: Exact API asset sizes and SHA-256 digests; manifest and hash-list text; no archive bytes
- Failure or rejection reason: `getaddrinfo` error 11001 for all tested public domains, browser download timeout, Firefox app approval timeout
- Rate limiting: no high-volume retries; one request per tested route

# Validation

- Build: not requested; documentation-only change
- Runtime: no recording was decoded; no physics claims or MiMITA scenario results added
- Changelog validation: pending
- Human acceptance: not performed

# Evidence

- Official release metadata via connected GitHub API for tags v3, v4, and v5.
- Official manifest and `data.sha256` file via connected GitHub API.
- Shell output in `.dev/scientific-development-audit/` for prior acquisition diagnosis; this session's tool outputs establish external-domain DNS failure and v5 release data.
