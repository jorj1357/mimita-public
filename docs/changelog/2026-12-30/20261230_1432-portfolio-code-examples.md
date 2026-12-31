# Portfolio C++ code examples

## Decision record

The MiMITA portfolio described engineering work without showing source excerpts.
Full files would overwhelm the project overview. Rewritten examples could
misrepresent the implementation. Use expandable excerpts copied from a pinned
revision, with problem, decision, scope and source links. This keeps the page
scannable and the examples inspectable.

The check is that each excerpt matches the cited revision and line range.
See the [portfolio specification](../../specs/website/portfolio-and-local-development.md).

## Verification

- Verified all three excerpts against their pinned Git source lines.
- Vite production build passed with a chunk-size warning.
- The full website test suite had failures in database and payment tests outside
  this change. Browser and deployment verification were not performed.
