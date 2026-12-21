# Platform device lab proposal

## Changes

Added a proposed Devices view and platform release workflow to
`docs/specs/cross-platform/cross-platform-support-program.md`.
No launcher, engine, cloud resources or signing configuration changed.

## Decision record

- Problem: A desktop build cannot establish behavior on other operating systems
  or physical devices. The existing platform matrix already records evidence.
- A separate device database was considered and rejected because it would
  duplicate the matrix. Manual testing alone was rejected because it makes
  repeated runs harder to compare.
- Proposed using the dev-loop dashboard with platform runners and the existing
  matrix. This keeps evidence tied to artifacts and preserves build authority.
- Falsifier: a displayed pass lacks a matching artifact, device and run journal.
- Decision location: device testing and release dashboard proposal in the
  cross-platform support program.

## Verification

Reviewed current platform inventory and vendor documentation. Documentation
diff checked. Device integration and runtime validation remain unimplemented.
