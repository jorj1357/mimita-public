# Texture picker previews and reusable sorting

- Session: session-a445cd3e1b76
- Owner: texture-picker
- Status: partial, runtime proof pending

## Decision record

## Change: Texture picker and collection sorting

- Problem and observed evidence: issue-0b71e1797c64 reports text-only texture
  selection and requests reusable sorting. The old picker sorted labels
  separately and reconstructed high-quality filenames.
- Options considered:
  1. Keep separate sorting per picker. Rejected because ordering logic and
     record association would remain duplicated.
  2. Use a projection-based stable sort over complete records. Chosen.
- Why this option: preserves texture paths and supports other collection types.
- Falsifiable check: switching name order reverses the visible list and each
  clicked tile applies the matching texture. Equal keys retain input order.
- Rollback: revert the picker changes and remove the unused sort helper after
  checking for other consumers.

## Specification alignment

See docs/specs/architecture/collection-sorting.md, R-COLLECTION-SORT-01 and
R-MAP-EDITOR-TEXTURE-01. The decision is recorded there.

## Implementation

- src/utils/sort-by.h provides sortBy with a key projection and direction.
- src/mapeditor/map-editor.cpp renders square texture tiles, preserves actual
  paths, and provides a name-order toggle using sortBy.
- The existing server browser remains unchanged pending compatibility review.

## Validation

- Source inspection and git diff --check passed for the picker.
- Integration request build-request-d4725261efed remains proposed. Shared
  build-request-cf26068adf19 is stalled in linking; see issue-239be4ddd57f.
- Runtime visual and application proof remain pending.

## Pre-existing changes

The shared map-editor.cpp contains unrelated changes from other agents.
Preserve those changes during any rollback.
