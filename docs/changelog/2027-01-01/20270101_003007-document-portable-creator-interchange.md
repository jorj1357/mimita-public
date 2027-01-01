# Document portable creator interchange

## Task
- Session and owner `creator-interchange-20270101` / `creator-interchange`
- User context `ctx-2c7a48e8c732`
- Scope documentation only. No converter implementation or runtime proof.

## Decision record
- Problem. The existing export rule covers video and project packages but does
  not clearly require independently editable files and converters across editors.
- Options. Application-only storage was rejected because it prevents independent
  reuse. Rendered outputs alone were rejected because they lose editable source.
  Documented files with converters were chosen.
- Rationale. Users can move their work between tools and retain their source.
- Falsifiable check. Open a converted project in an independent reader and
  compare supported editable fields and assets. Undeclared loss fails the check.
- Reverse by removing only the added rule paragraphs and decision entry.

## Changed files
- `docs/specs/creator-tools/creative-platform-architecture.md` lines 378–407
  and 854–863. Previously no cross-editor portability requirement in
  `R-CREATIVE-EXPORT-01`. Added file layout, converter, loss reporting and
  independent verification requirements, and the decision log entry.
- This changelog is new.

## Review and evidence
- `docs/skills/documentation-checker-v1.md` and
  `docs/skills/spec-behavior-review-v1.md` applied. The existing export owner
  remains in place. The rule is draft and implementation is unverified.
- Documentation diff checked with `git diff --check`.
- No build or runtime run was needed for this documentation change.
- Human acceptance and actual cross-platform conversion remain unverified.
