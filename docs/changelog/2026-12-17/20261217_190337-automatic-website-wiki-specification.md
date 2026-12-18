# Automatic website wiki specification

## Task

- Session: website-wiki-spec
- Date: 2026-12-17
- Status: Documentation complete

## Changes

Updated `docs/specs/website/website.md` with wiki routes, public command
metadata generation, visibility filtering, release validation and acceptance
criteria. No website or game implementation changed.

## Decision record

- Problem: Manually maintained command pages can drift from game registrations.
  Existing command registrations contain descriptions and usage strings.
- Options considered
  1. Maintain every command page manually. Rejected because updates can drift.
  2. Generate public reference pages from versioned metadata. Chosen.
- Why: One validated manifest can drive both search and article pages.
- Falsifiable check: Changing a public command and regenerating updates its
  page and index, while private commands remain absent.
- Rollback: Remove the wiki section from the website specification.
- Specification decision: `docs/specs/website/website.md`, MiMITA Wiki.

## Verification

Reviewed the added section and ran `git diff --check` on the specification.
Implementation, build and deployment remain future work.
