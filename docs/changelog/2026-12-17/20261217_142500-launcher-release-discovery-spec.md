# Launcher release and discovery specification

## Task

- Session: release-design
- Date: 2026-12-17
- Status: Documentation complete

## Changes

Expanded `docs/specs/distribution/distribution.md` with the single-download
flow, GitHub release metadata, staged updates, release notes and help links.
No launcher, game or website code changed.

## Decision record

- Problem: The existing launcher has update and version-folder code, while
  the requested onboarding and in-game release notes need a shared contract.
- Options considered
  1. Create another installer and updater. Rejected because it duplicates
     the existing launcher responsibility.
  2. Extend the existing launcher and release metadata. Chosen because it
     preserves one update owner and supports rollback.
- Falsifiable check: A failed update leaves the prior version launchable,
  and a successful update shows the matching unread notes and help links.
- Rollback: Remove the added section from the distribution specification.
- Specification decision: `docs/specs/distribution/distribution.md`,
  Single download, release updates and discovery.

## Verification

Reviewed launcher source references and ran git diff --check. Runtime,
signature verification, website links and installer behavior remain unproven.
